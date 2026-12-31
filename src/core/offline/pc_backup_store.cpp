#include "pc_backup.h"
#include "offline_store.h"
#include "media_archive.h"
#include "core/base/json_view.h"
#include "core/base/url_policy.h"
#include "core/base/media_caption.h"
#include "core/network/message_parser.h"
#include "core/db/sqlite_db.h"
#include "core/fs/file_utils.h"
#include <QDateTime>
#include <algorithm>
#include <limits>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonArray>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QUrl>
#include "yyjson.h"

namespace Db = Zalos::Core::Db;

namespace Zalos::Core::Offline::PcBackup {

using Zalos::Core::jsonObjectOf;
namespace {
constexpr int kPcUndoType = 20;
constexpr int kPcDeletedType = -27;
QString id(const QJsonValue& v) { return v.toVariant().toString(); }
bool fail(QString* error, const QString& message) { if (error) *error = message; return false; }
bool yyHasId(yyjson_val* obj, const char* field) {
    yyjson_val* v = yyjson_obj_get(obj, field);
    if (!v) return false;
    if (yyjson_is_str(v)) return yyjson_get_len(v) > 0;
    return yyjson_is_num(v);
}
bool validMessageYy(yyjson_val* row) {
    yyjson_val* type = yyjson_obj_get(row, "originMsgType");
    return yyHasId(row, "msgId") && yyHasId(row, "fromUid") && yyHasId(row, "toUid")
        && yyjson_obj_get(row, "message") != nullptr
        && (!type || yyjson_is_null(type) || yyjson_is_str(type));
}
QJsonValue yyToJsonValue(yyjson_val* v, int depth = 0) {
    if (!v || depth >= 64) return QJsonValue::Null;
    switch (yyjson_get_type(v)) {
    case YYJSON_TYPE_NULL:
        return QJsonValue::Null;
    case YYJSON_TYPE_BOOL:
        return yyjson_get_bool(v);
    case YYJSON_TYPE_NUM:
        if (yyjson_is_sint(v)) return QJsonValue(qint64(yyjson_get_sint(v)));
        if (yyjson_is_uint(v)) {
            const uint64_t u = yyjson_get_uint(v);
            if (u <= uint64_t(std::numeric_limits<qint64>::max())) return QJsonValue(qint64(u));
            return QJsonValue(double(u));
        }
        return QJsonValue(yyjson_get_real(v));
    case YYJSON_TYPE_STR:
        return QString::fromUtf8(yyjson_get_str(v), qsizetype(yyjson_get_len(v)));
    case YYJSON_TYPE_ARR: {
        QJsonArray arr;
        yyjson_arr_iter it = yyjson_arr_iter_with(v);
        while (yyjson_val* item = yyjson_arr_iter_next(&it)) {
            arr.append(yyToJsonValue(item, depth + 1));
        }
        return arr;
    }
    case YYJSON_TYPE_OBJ: {
        QJsonObject obj;
        yyjson_obj_iter it = yyjson_obj_iter_with(v);
        while (yyjson_val* key = yyjson_obj_iter_next(&it)) {
            obj.insert(QString::fromUtf8(yyjson_get_str(key), qsizetype(yyjson_get_len(key))),
                       yyToJsonValue(yyjson_obj_iter_get_val(key), depth + 1));
        }
        return obj;
    }
    default:
        return QJsonValue::Null;
    }
}
QJsonObject yyToJsonObject(yyjson_val* obj) {
    QJsonObject out;
    if (!yyjson_is_obj(obj)) return out;
    yyjson_obj_iter it = yyjson_obj_iter_with(obj);
    while (yyjson_val* key = yyjson_obj_iter_next(&it)) {
        out.insert(QString::fromUtf8(yyjson_get_str(key), qsizetype(yyjson_get_len(key))),
                   yyToJsonValue(yyjson_obj_iter_get_val(key), 1));
    }
    return out;
}
QString yyString(yyjson_val* v) {
    if (!v || !yyjson_is_str(v)) return {};
    return QString::fromUtf8(yyjson_get_str(v), qsizetype(yyjson_get_len(v)));
}
QString yyId(yyjson_val* obj, const char* field) {
    yyjson_val* v = yyjson_obj_get(obj, field);
    if (!v) return {};
    if (yyjson_is_str(v)) return QString::fromUtf8(yyjson_get_str(v), qsizetype(yyjson_get_len(v)));
    if (yyjson_is_sint(v)) return QString::number(yyjson_get_sint(v));
    if (yyjson_is_uint(v)) return QString::number(yyjson_get_uint(v));
    if (yyjson_is_real(v)) return QString::number(yyjson_get_real(v), 'g', 15);
    return {};
}
bool yyBool(yyjson_val* v) {
    if (!v) return false;
    if (yyjson_is_bool(v)) return yyjson_get_bool(v);
    if (yyjson_is_sint(v)) return yyjson_get_sint(v) != 0;
    if (yyjson_is_uint(v)) return yyjson_get_uint(v) != 0;
    if (yyjson_is_real(v)) return yyjson_get_real(v) != 0.0;
    if (yyjson_is_str(v)) {
        const QString s = yyString(v).toLower();
        return s == QLatin1String("true") || s == QLatin1String("1");
    }
    return false;
}
QString yyFirst(yyjson_val* obj, std::initializer_list<const char*> keys) {
    for (const char* key : keys) {
        const QString v = yyString(yyjson_obj_get(obj, key));
        if (!v.isEmpty()) return v;
    }
    return {};
}
bool yyLines(const QString& path, const Cancel& cancel, const std::function<bool(yyjson_val*)>& visit) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    int count = 0;
    while (!file.atEnd()) {
        if (cancel.load() || ++count > 5000000) return false;
        const auto line = file.readLine((16 << 20) + 1);
        if (line.size() > (16 << 20)) return false;
        if (line.trimmed().isEmpty()) continue;
        yyjson_doc* doc = yyjson_read(line.constData(), size_t(line.size()), 0);
        const auto guard = qScopeGuard([&] { yyjson_doc_free(doc); });
        yyjson_val* root = doc ? yyjson_doc_get_root(doc) : nullptr;
        if (!yyjson_is_obj(root) || !visit(root)) return false;
    }
    return !cancel.load();
}
Models::MessageItem stored(const QJsonObject& wire, bool group, const Network::MessageContext& context, QString* preview) {
    QString thread;
    Models::MessageItem item = Network::MessageParser(context, wire, group).run(&thread, preview);
    const int pcType = wire.value("_zaloPcRecord").toObject().value("msgType").toInt();
    if (!item.isRecalled && (pcType == kPcUndoType || pcType == kPcDeletedType)) {
        const bool deleted = pcType == kPcDeletedType;
        Network::Detail::applyRecalled(&item, Network::recalledText(deleted, context.english()),
                                       deleted ? QStringLiteral("delete") : QStringLiteral("undo"), true);
        *preview = item.text;
    }
    if (item.isRecalled) item.setFileSize(0);
    item.sanitizeRemoteReferences();
    if (item.type() == Models::MessageType::Image || item.type() == Models::MessageType::Video)
        item.text = sanitizeMediaCaption(item.text, {item.mediaUrl(), item.href()});
    return item;
}
bool writeLine(QFile& file, const QJsonObject& row) {
    const auto data = QJsonDocument(row).toJson(QJsonDocument::Compact) + '\n';
    return file.write(data) == data.size();
}
void collectUrlsFromYy(yyjson_val* val, QSet<QString>& urls, int depth = 0) {
    if (depth > 8 || !val) return;
    if (yyjson_is_obj(val)) {
        yyjson_obj_iter it = yyjson_obj_iter_with(val);
        while (yyjson_val* key = yyjson_obj_iter_next(&it)) {
            collectUrlsFromYy(yyjson_obj_iter_get_val(key), urls, depth + 1);
        }
    } else if (yyjson_is_arr(val)) {
        yyjson_arr_iter it = yyjson_arr_iter_with(val);
        while (yyjson_val* item = yyjson_arr_iter_next(&it)) {
            collectUrlsFromYy(item, urls, depth + 1);
        }
    } else if (yyjson_is_str(val)) {
        const QString text = yyString(val);
        const QUrl url(text);
        if (url.scheme() == QLatin1String("https") || url.scheme() == QLatin1String("http")) {
            urls.insert(text);
        } else if (text.startsWith(QLatin1Char('{'))) {
            const QByteArray utf8 = text.toUtf8();
            if (yyjson_doc* doc = yyjson_read(utf8.constData(), size_t(utf8.size()), 0)) {
                const auto guard = qScopeGuard([&] { yyjson_doc_free(doc); });
                if (yyjson_is_obj(yyjson_doc_get_root(doc))) {
                    collectUrlsFromYy(yyjson_doc_get_root(doc), urls, depth + 1);
                }
            }
        }
    }
}
void collectUrls(const QJsonValue& value, QSet<QString>& urls, int depth = 0) {
    if (depth > 8) return;
    if (value.isObject()) {
        const auto obj = value.toObject();
        for (auto it = obj.begin(); it != obj.end(); ++it) collectUrls(it.value(), urls, depth + 1);
    } else if (value.isArray()) {
        for (const auto& item : value.toArray()) collectUrls(item, urls, depth + 1);
    } else if (value.isString()) {
        const auto text = value.toString();
        const QUrl url(text);
        if (url.scheme() == "https" || url.scheme() == "http") urls.insert(text);
        else if (text.startsWith('{')) {
            const QByteArray utf8 = text.toUtf8();
            if (yyjson_doc* doc = yyjson_read(utf8.constData(), size_t(utf8.size()), 0)) {
                const auto guard = qScopeGuard([&] { yyjson_doc_free(doc); });
                if (yyjson_is_obj(yyjson_doc_get_root(doc))) {
                    collectUrlsFromYy(yyjson_doc_get_root(doc), urls, depth + 1);
                }
            }
        }
    }
}
}

bool stageImport(const QString& directory, const QString& uid, const Cancel& cancel, QString* error, bool english) {
    ZaloOfflineStore staging(QDir(directory).filePath("offline.db"));
    if (!staging.isDatabaseOpen())
        return fail(error, QStringLiteral("Cannot create import database."));
    staging.bindOwner(uid);
    if (staging.ownerUid() != uid) return fail(error, QStringLiteral("Cannot bind import account."));
    staging.setMetaValue(QStringLiteral("parse_version"), QString::number(Network::kMessageParseVersion));
    QHash<QString, Models::ConversationItem> conversations;
    if (!yyLines(extractedPath(directory, databasePath({}, uid, "zconversation")), cancel, [&](yyjson_val* row) {
        Models::ConversationItem c;
        c.id = yyId(row, "userId");
        if (c.id.isEmpty()) return false;
        c.isGroup = yyBool(yyjson_obj_get(row, "isGroup")) || c.id.startsWith('g');
        if (c.isGroup && c.id.startsWith('g')) c.id.remove(0, 1);
        if (c.id.isEmpty()) return false;
        c.name = yyFirst(row, {"name", "dName", "displayName"});
        if (c.name.isEmpty()) c.name = c.id;
        c.isPinned = yyBool(yyjson_obj_get(row, "pinned"));
        conversations.insert((c.isGroup ? "g" : "") + c.id, c);
        if (conversations.size() > 200000) return false;
        return true;
    })) return fail(error, QStringLiteral("Cannot read Zalo PC conversations."));

    Db::Database media = Db::Database::open(QDir(directory).filePath("media_index.db"), Db::OpenMode::ReadWriteCreate);
    if (!media.isOpen()) return fail(error, QStringLiteral("Cannot create imported media index."));
    Db::Query create(media);
    if (!create.exec(QStringLiteral("CREATE TABLE media_items (url_hash TEXT PRIMARY KEY, url TEXT, msg_id TEXT, cli_msg_id TEXT, conv_id TEXT, kind TEXT, local_path TEXT, file_name TEXT, msg_ts INTEGER)")))
        return fail(error, create.lastErrorText());
    if (!media.transaction()) return fail(error, QStringLiteral("Cannot begin media staging."));
    Db::Query insert(media);
    Db::Query known(media);
    if (!insert.prepare(QStringLiteral("INSERT OR IGNORE INTO media_items VALUES (?,?,?,?,?,?,?,?,?)"))
        || !known.prepare(QStringLiteral("SELECT 1 FROM media_items WHERE url_hash = ? LIMIT 1")))
        return fail(error, QStringLiteral("Cannot prepare media staging."));
    if (!staging.beginBatch()) return fail(error, QStringLiteral("Cannot begin import batch."));
    const Network::MessageContext context(uid, english);
    qint64 stagedMediaBytes = 0;
    int stagedMediaCount = 0;
    const bool imported = yyLines(extractedPath(directory, databasePath({}, uid, "zmessage")), cancel, [&](yyjson_val* yyRow) {
        if (!validMessageYy(yyRow)) return false;
        const QJsonObject source = yyToJsonObject(yyRow);
        auto wire = toWire(source);
        const auto row = wire.value("_zaloPcRecord").toObject();
        const QString recipient = id(row.value("toUid"));
        const bool group = row.value("isGroup").toVariant().toBool() || recipient.startsWith('g')
            || conversations.contains("g" + recipient);
        QString conv = group ? recipient : (id(row.value("fromUid")) == uid || id(row.value("fromUid")) == "0" ? recipient : id(row.value("fromUid")));
        if (group && conv.startsWith('g')) conv.remove(0, 1);
        if (conv.isEmpty()) return false;
        wire["idTo"] = group ? conv : recipient;
        QString parsedPreview;
        auto item = stored(wire, group, context, &parsedPreview);
        if (item.id.isEmpty()) return false;
        auto save = [&] { return staging.saveMessage(conv, item, wire, group); };
        const QString convKey = (group ? "g" : "") + conv;
        auto& c = conversations[convKey];
        if (conversations.size() > 200000) return false;
        if (c.id.isEmpty()) { c.id = conv; c.isGroup = group; c.name = group ? conv : item.senderName; }
        if (c.name.isEmpty()) c.name = conv;
        if (item.ts >= c.lastTs) {
            static const QRegularExpression breaks(QStringLiteral("[\\r\\n\\x{2028}\\x{2029}]+"));
            c.lastTs = item.ts;
            QString preview = QString(item.text).replace(breaks, QStringLiteral(" "));
            if (preview.isEmpty()) preview = parsedPreview;
            c.lastMessage = preview;
            c.timestampStr = item.timeStr;
        }
        const QString kind = item.type() == Models::MessageType::Image ? "photos"
            : item.type() == Models::MessageType::Video ? "videos"
            : item.type() == Models::MessageType::File ? "files"
            : item.type() == Models::MessageType::Voice ? "voice" : "";
        if (kind.isEmpty()) return save();
        const auto body = jsonObjectOf(row.value("message"));
        QStringList urls{body.value("oriUrl").toString(), body.value("hdUrl").toString(), body.value("normalUrl").toString()};
        if (kind == "videos") {
            urls << body.value("href").toString();
        } else {
            urls << item.href() << item.mediaUrl() << body.value("thumbUrl").toString();
        }
        QSet<QString> archived;
        for (const auto& ref : urls) {
            const auto url = UrlPolicy::sanitizeRemoteReference(ref);
            if (!UrlPolicy::isWebUrl(url)) continue;
            QString archiveFile;
            const auto expected = resourcePath(row, url, kind, uid);
            const QString downloads = uid + "/ZaloDownloads/";
            const QString legacyThread = group ? conv + "_group" : conv;
            QStringList candidates{expected};
            if (kind == "files" && !expected.isEmpty()) {
                QString noise = expected;
                noise.replace("/file/", "/fileNoise/");
                candidates << noise;
            }
            if (kind == "photos" && !expected.isEmpty()) {
                const QString base = id(row.value("cliMsgId")) + '_' + (id(row.value("fromUid")) == "0" ? uid : id(row.value("fromUid"))) + '_' + id(row.value("toUid"));
                const QString suffix = QFileInfo(expected).fileName().mid(base.size() + 1);
                candidates << downloads + "picture/" + legacyThread + "/z" + item.id + '_' + suffix
                           << downloads + "picture/" + legacyThread + '/' + item.id;
            } else if (kind == "voice" || kind == "videos") {
                candidates << downloads + (kind == "voice" ? "voice/" : "video/") + (group ? "group/" : "") + item.id;
            } else if (kind == "files") {
                const QString checksum = jsonObjectOf(body.value("params")).value("checksum").toString();
                if (!checksum.isEmpty()) for (const auto& folder : {"file/", "fileNoise/"})
                    candidates << downloads + folder + (group ? "group/" : "") + checksum;
            }
            for (const auto& candidate : candidates) {
                const auto path = extractedPath(directory, candidate);
                if (!path.isEmpty() && QFileInfo(path).isFile()) {
                    archiveFile = path;
                    break;
                }
            }
            const QString name = QUrl(url).fileName();
            if (archiveFile.isEmpty()) continue;
            QString fileName = name;
            if (kind == "files") {
                const QString title = QFileInfo(body.value("title").toString().trimmed()).fileName();
                if (!title.isEmpty() && title != "." && title != "..") fileName = title;
            }
            const QString hash = MediaArchive::urlHashOf(url);
            const QString rel = kind + '/' + hash;
            const QString dst = QDir(directory).filePath("media/" + rel);
            QDir().mkpath(QFileInfo(dst).absolutePath());
            if (!QFileInfo::exists(dst)) {
                const auto size = QFileInfo(archiveFile).size();
                if (++stagedMediaCount > maxBackupEntries || size > maxBackupBytes - stagedMediaBytes
                    || !Fs::FileUtils::linkOrCopy(archiveFile, dst)) return false;
                stagedMediaBytes += size;
            }
            if (QFileInfo(dst).size() <= 0) continue;
            const QVariantList values{hash, url, item.id, item.cliMsgId, conv, kind, rel, fileName, item.ts};
            insert.finish();
            for (const QVariant& value : values) insert.addBindValue(value);
            if (!insert.exec()) return false;
            archived.insert(url);
        }
        if (kind != "photos" || archived.isEmpty()) return save();
        auto has = [&](const QString& value) {
            const QString url = UrlPolicy::sanitizeRemoteReference(value);
            if (url.isEmpty()) return false;
            if (archived.contains(url)) return true;
            known.addBindValue(MediaArchive::urlHashOf(url));
            const bool found = known.exec() && known.next();
            known.finish();
            return found;
        };
        QString full;
        for (const auto& key : {"oriUrl", "hdUrl", "normalUrl"}) {
            if (has(body.value(key).toString())) {
                full = UrlPolicy::sanitizeRemoteReference(body.value(key).toString());
                break;
            }
        }
        if (full.isEmpty()) full = *archived.cbegin();
        const QString thumb = body.value("thumbUrl").toString();
        const QString preview = has(thumb) ? UrlPolicy::sanitizeRemoteReference(thumb) : full;
        const bool replaceHref = !has(item.href());
        const bool replacePreview = !has(item.mediaUrl());
        if (!replaceHref && !replacePreview) return save();
        const auto contentValue = wire.value("content");
        QJsonObject contentObject = jsonObjectOf(contentValue);
        if (replaceHref) {
            item.setHref(full);
            if (contentObject.contains("href")) contentObject["href"] = full;
        }
        if (replacePreview) {
            item.setMediaUrl(preview);
            if (contentObject.contains("thumb")) contentObject["thumb"] = preview;
        }
        if (contentValue.isString()) wire["content"] = QString::fromUtf8(QJsonDocument(contentObject).toJson(QJsonDocument::Compact));
        else if (contentValue.isObject()) wire["content"] = contentObject;
        return save();
    });
    insert.finish();
    known.finish();
    bool convsSaved = imported;
    if (convsSaved) {
        for (const auto& c : conversations) {
            if (!staging.saveConversation(c)) {
                convsSaved = false;
                break;
            }
        }
    }
    if (!staging.endBatch() || !imported || !media.commit())
        return fail(error, cancel.load() ? QStringLiteral("Cancelled.") : QStringLiteral("Cannot convert Zalo PC messages."));
    if (!convsSaved) return fail(error, QStringLiteral("Cannot stage conversation."));
    return true;
}

bool stageExport(const QString& snapshot, const QString& mediaIndex, const QString& mediaRoot,
                 const QString& directory, const QString& uid, const Cancel& cancel, QString* error,
                 ExportCounts* counts, const Progress& progress) {
    ExportCounts local;
    ExportCounts& tally = counts ? *counts : local;
    tally = {};
    auto segment = [](const QString& value) {
        return !value.isEmpty() && value != "." && value != ".." && !value.contains('/')
            && !value.contains('\\') && !value.contains(':') && !value.contains(QChar(0));
    };
    if (!segment(uid)) return fail(error, QStringLiteral("Invalid export account."));
    Db::Database source = Db::Database::open(snapshot, Db::OpenMode::ReadOnly);
    if (!source.isOpen()) return fail(error, QStringLiteral("Cannot open export snapshot."));
    const auto messagePath = databasePath(directory, uid, "zmessage");
    QDir().mkpath(QFileInfo(messagePath).absolutePath());
    QFile messages(messagePath), conversations(databasePath(directory, uid, "zconversation"));
    if (!messages.open(QIODevice::WriteOnly) || !conversations.open(QIODevice::WriteOnly)) return fail(error, QStringLiteral("Cannot create PC databases."));
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString visible = QStringLiteral(" FROM messages WHERE is_recalled = 0 AND (expire_on = 0 OR expire_on > ?)");
    qint64 totalMessages = 0;
    {
        Db::Query count(source);
        count.prepare(QStringLiteral("SELECT COUNT(*)") + visible);
        count.addBindValue(now);
        if (count.exec() && count.next()) totalMessages = count.int64At(0);
    }
    Db::Database media;
    QSet<QByteArray> archivedUrls;
    qint64 totalMedia = 0;
    if (!mediaIndex.isEmpty()) {
        media = Db::Database::open(mediaIndex, Db::OpenMode::ReadOnly);
        if (!media.isOpen()) return fail(error, QStringLiteral("Cannot open media export index."));
        Db::Query urls(media);
        if (!urls.exec(QStringLiteral("SELECT url FROM media_items"))) return fail(error, urls.lastErrorText());
        while (urls.next()) {
            archivedUrls.insert(MediaArchive::lookupKey(urls.textAt(0)));
            ++totalMedia;
        }
    }
    const qreal messageShare = totalMedia > 0 ? 0.7 : 1.0;
    auto report = [&](qreal value) {
        if (progress) progress(qBound(0.0, value, 1.0));
    };
    Db::Query q(source);
    q.prepare(QStringLiteral("SELECT id, conv_id, sender_id, text, ts, cli_msg_id, is_group, raw, message_type, is_mine")
              + visible + QStringLiteral(" ORDER BY ts, id"));
    q.addBindValue(now);
    if (!q.exec())
        return fail(error, q.lastErrorText());
    QHash<QString, QJsonObject> convs;
    struct ResourceReference {
        QString msgId;
        QString cliMsgId;
        QString fromUid;
        QString toUid;
        QString originMsgType;
        QString url;
        QString kind;
    };
    QMultiHash<QByteArray, ResourceReference> resources;
    qint64 readMessages = 0;
    while (q.next()) {
        if (cancel.load()) return fail(error, QStringLiteral("Cancelled."));
        if (++readMessages % 2048 == 0 && totalMessages > 0)
            report(messageShare * qreal(readMessages) / qreal(totalMessages));
        auto wire = ZaloOfflineStore::decodeRaw(q.value(7));
        const QString conv = q.textAt(1);
        const bool group = q.int64At(6) != 0;
        if (wire.isEmpty()) {
            if (q.textAt(8) == "system" && q.textAt(2) == "system"
                && q.textAt(0).startsWith("sys-")) {
                ++tally.localNotices;
                continue;
            }
            if (q.textAt(8) != "text") {
                ++tally.unsupportedMessages;
                continue;
            }
            wire = {{"content", q.textAt(3)}, {"msgType", "webchat"}};
        }
        wire["msgId"] = q.textAt(0); wire["cliMsgId"] = q.textAt(5);
        wire["uidFrom"] = q.int64At(9) != 0 ? uid : q.textAt(2);
        wire["idTo"] = group ? "g" + conv : (q.int64At(9) != 0 ? conv : uid);
        wire["ts"] = q.int64At(4);
        const auto pc = toPc(wire, uid, group);
        if (pc.isEmpty()) {
            ++tally.unsupportedMessages;
            continue;
        }
        const auto type = wire.value("msgType").toString();
        const QString kind = type == "chat.photo" || type == "chat.gif" || type == "chat.doodle" ? "photos"
            : type == "chat.video.msg" ? "videos" : type == "chat.voice" ? "voice" : type == "share.file" ? "files" : "";
        if (!kind.isEmpty() && !archivedUrls.isEmpty()) {
            QSet<QString> urls;
            collectUrls(pc.value("message"), urls);
            const QString msgId = id(pc.value(QLatin1String("msgId")));
            const QString cliMsgId = id(pc.value(QLatin1String("cliMsgId")));
            const QString fromUid = id(pc.value(QLatin1String("fromUid")));
            const QString toUid = id(pc.value(QLatin1String("toUid")));
            const QString originMsgType = pc.value(QLatin1String("originMsgType")).toString();
            for (const auto& url : urls) {
                const QByteArray key = MediaArchive::lookupKey(url);
                if (archivedUrls.contains(key)) {
                    resources.insert(key, {msgId, cliMsgId, fromUid, toUid, originMsgType, url, kind});
                }
            }
        }
        if (!writeLine(messages, pc)) return fail(error, QStringLiteral("Cannot write PC message."));
        const QString key = (group ? "g" : "") + conv;
        auto& c = convs[key];
        if (c.isEmpty()) c = {{"userId", key}, {"isGroup", group ? 1 : 0}, {"firstSmsLocalId", q.textAt(5)}, {"numMsg", 0}};
        c["preLastSmsLocalId"] = c.value("lastSmsLocalId");
        c["lastSmsLocalId"] = q.textAt(5); c["numMsg"] = c.value("numMsg").toInt() + 1;
    }
    for (const auto& c : convs) if (!writeLine(conversations, c)) return fail(error, QStringLiteral("Cannot write PC conversation."));
    if (!messages.flush() || !conversations.flush()) return fail(error, QStringLiteral("Cannot flush PC databases."));
    messages.close(); conversations.close();
    archivedUrls.clear();
    report(messageShare);
    if (!mediaIndex.isEmpty()) {
        Db::Query mq(media);
        if (!mq.exec(QStringLiteral("SELECT url, conv_id, local_path, file_name, kind, msg_id FROM media_items"))) return fail(error, mq.lastErrorText());
        QSet<QString> destinations;
        QHash<QString, bool> omitted;
        auto omit = [&](const QString& key, bool present) {
            if (!destinations.contains(key)) omitted[key] = omitted.value(key) || present;
        };
        qint64 stagedMediaBytes = 0;
        qint64 readMedia = 0;
        const QString root = QFileInfo(mediaRoot).canonicalFilePath() + QLatin1Char('/');
        while (mq.next()) {
            if (cancel.load()) return fail(error, QStringLiteral("Cancelled."));
            if (++readMedia % 256 == 0)
                report(messageShare + (1.0 - messageShare) * qreal(readMedia) / qreal(totalMedia));
            const auto references = resources.values(MediaArchive::lookupKey(mq.textAt(0)));
            if (references.isEmpty()) continue;
            const QString src = QDir(mediaRoot).filePath(mq.textAt(2));
            const QFileInfo srcInfo(src);
            const bool present = srcInfo.canonicalFilePath().startsWith(root) && srcInfo.isFile();
            const bool available = present && segment(mq.textAt(1));
            const QString kind = mq.textAt(4);
            for (const auto& ref : references) {
                if (cancel.load()) return fail(error, QStringLiteral("Cancelled."));
                const QString reference = ref.msgId + '\n' + ref.url;
                if (ref.kind != kind) {
                    if (!present && ref.kind == QLatin1String("videos") && kind == QLatin1String("photos"))
                        omit(reference + QStringLiteral("\nthumbnail"), false);
                    continue;
                }
                QJsonObject refRow;
                refRow.insert(QLatin1String("msgId"), ref.msgId);
                refRow.insert(QLatin1String("cliMsgId"), ref.cliMsgId);
                refRow.insert(QLatin1String("fromUid"), ref.fromUid);
                refRow.insert(QLatin1String("toUid"), ref.toUid);
                if (!ref.originMsgType.isEmpty()) refRow.insert(QLatin1String("originMsgType"), ref.originMsgType);
                const QString relative = resourcePath(refRow, ref.url, ref.kind, uid);
                if (relative.isEmpty()) {
                    omit(reference, present);
                    continue;
                }
                if (destinations.contains(relative)) continue;
                if (!available) {
                    omit(relative, present);
                    continue;
                }
                const QString dst = QDir(directory).filePath(relative);
                destinations.insert(relative);
                omitted.remove(relative);
                QDir().mkpath(QFileInfo(dst).absolutePath());
                const auto size = srcInfo.size();
                if (destinations.size() > maxBackupEntries || size > maxBackupBytes - stagedMediaBytes
                    || !Fs::FileUtils::linkOrCopy(src, dst))
                    return fail(error, QStringLiteral("Cannot stage media export."));
                stagedMediaBytes += size;
            }
        }
        const auto held = int(std::count(omitted.cbegin(), omitted.cend(), true));
        tally.missingMedia = int(omitted.size()) - held;
        tally.unsupportedMedia = held;
    }
    report(1.0);
    return !cancel.load();
}
}
