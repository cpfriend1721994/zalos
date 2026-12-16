#include "pc_backup.h"
#include "offline_store.h"
#include "media_archive.h"
#include "core/network/json_view.h"
#include "core/network/url_policy.h"
#include "core/network/media_caption.h"
#include "core/fs/file_utils.h"
#include <QDateTime>
#include <algorithm>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonArray>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSqlQuery>
#include <QSqlError>
#include <QUrl>
#include <QUuid>
#include "yyjson.h"

namespace Zalos::Core::Offline::PcBackup {

using Zalos::Core::Network::jsonObjectOf;
namespace {
QString id(const QJsonValue& v) { return v.toVariant().toString(); }
bool fail(QString* error, const QString& message) { if (error) *error = message; return false; }
bool hasId(const QJsonObject& row, const char* field) {
    const auto value = row.value(QLatin1String(field));
    return (value.isString() || value.isDouble()) && !value.toVariant().toString().isEmpty();
}
bool validMessage(const QJsonObject& row) {
    const auto type = row.value("originMsgType");
    return hasId(row, "msgId") && hasId(row, "fromUid") && hasId(row, "toUid") && row.contains("message")
        && (type.isUndefined() || type.isNull() || type.isString());
}
bool lines(const QString& path, const Cancel& cancel, const std::function<bool(const QJsonObject&)>& valid,
           const std::function<bool(const QJsonObject&)>& visit) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    int count = 0;
    while (!file.atEnd()) {
        if (cancel.load() || ++count > 5000000) return false;
        const auto line = file.readLine((16 << 20) + 1);
        if (line.size() > (16 << 20)) return false;
        if (line.trimmed().isEmpty()) continue;
        const auto doc = QJsonDocument::fromJson(line);
        if (!doc.isObject() || !valid(doc.object()) || !visit(doc.object())) return false;
    }
    return !cancel.load();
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
QString first(const QJsonObject& object, std::initializer_list<const char*> keys) {
    for (const char* key : keys) { const auto v = object.value(QLatin1String(key)).toString(); if (!v.isEmpty()) return v; }
    return {};
}
Models::MessageItem stored(const QJsonObject& wire, const QString& uid, bool english) {
    Models::MessageItem item;
    item.id = id(wire.value("msgId"));
    item.cliMsgId = id(wire.value("cliMsgId"));
    item.senderId = id(wire.value("uidFrom"));
    item.isMine = item.senderId == uid || item.senderId == "0";
    if (item.isMine) item.senderId = uid;
    item.senderName = wire.value("dName").toString();
    item.ts = wire.value("ts").toVariant().toLongLong();
    item.timeStr = QDateTime::fromMSecsSinceEpoch(item.ts).toString("HH:mm");
    item.status = item.isMine ? QStringLiteral("sent") : QString();
    const auto content = wire.value("content");
    const auto body = jsonObjectOf(content);
    const auto params = jsonObjectOf(body.value("params"));
    const auto type = wire.value("msgType").toString();
    item.text = content.isString() ? content.toString() : first(body, {"title", "description"});
    item.href = first(body, {"href", "oriUrl", "hdUrl", "normalUrl", "url"});
    item.mediaUrl = first(body, {"thumb", "thumbUrl", "normalUrl"});
    if (item.mediaUrl.isEmpty()) item.mediaUrl = item.href;
    if (item.href.isEmpty()) item.href = item.mediaUrl;
    if (type == "chat.photo" || type == "chat.gif" || type == "chat.doodle") item.messageType = "image";
    else if (type == "share.file") item.messageType = "file";
    else if (type == "chat.voice") { item.messageType = "voice"; if (item.href.isEmpty()) item.href = params.value("m4a").toString(); }
    else if (type == "chat.video.msg") item.messageType = "video";
    else if (type == "chat.sticker") item.messageType = "sticker";
    item.fileSize = params.value("fileSize").toVariant().toLongLong();
    const auto quote = wire.value("quote").toObject();
    item.quoteMsgId = first(quote, {"globalMsgId", "msgId", "cliMsgId"});
    item.quoteSender = quote.value("fromD").toString();
    item.quoteText = quote.value("msg").toString();
    item.expireOn = ZaloOfflineStore::expiryOf(wire, item.ts);
    Network::UrlPolicy::sanitizeRemoteReferences(&item.mediaUrl, &item.href, &item.extra);
    if (type == "chat.photo" || type == "chat.gif" || type == "chat.doodle" || type == "chat.video.msg"
        || item.messageType == "image" || item.messageType == "video") {
        const QString rawCaption = content.isString() ? content.toString() : first(body, {"title", "description", "caption"});
        item.text = Network::sanitizeMediaCaption(rawCaption, {item.mediaUrl, item.href});
    }
    const int pcType = wire.value("_zaloPcRecord").toObject().value("msgType").toInt();
    if (type == "chat.undo" || type == "chat.delete.everyone" || pcType == 20 || pcType == -27) {
        item.isRecalled = true;
        const bool deleted = type == "chat.delete.everyone" || pcType == -27;
        item.text = english ? QString::fromUtf8(deleted ? "Message deleted" : "Message recalled")
                            : QString::fromUtf8(deleted ? "Tin nhắn đã bị xóa" : "Tin nhắn đã thu hồi");
        item.messageType = QStringLiteral("text");
        item.mediaUrl.clear(); item.href.clear(); item.fileSize = 0;
    }
    return item;
}
struct Database {
    QString name = "pc_backup_" + QUuid::createUuid().toString(QUuid::Id128);
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", name);
    ~Database() { db.close(); db = {}; QSqlDatabase::removeDatabase(name); }
};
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

    Database media;
    media.db.setDatabaseName(QDir(directory).filePath("media_index.db"));
    if (!media.db.open()) return fail(error, QStringLiteral("Cannot create imported media index."));
    QSqlQuery create(media.db);
    if (!create.exec("CREATE TABLE media_items (url_hash TEXT PRIMARY KEY, url TEXT, msg_id TEXT, cli_msg_id TEXT, conv_id TEXT, kind TEXT, local_path TEXT, file_name TEXT, msg_ts INTEGER)"))
        return fail(error, create.lastError().text());
    if (!media.db.transaction()) return fail(error, QStringLiteral("Cannot begin media staging."));
    QSqlQuery insert(media.db);
    QSqlQuery known(media.db);
    if (!insert.prepare("INSERT OR IGNORE INTO media_items VALUES (?,?,?,?,?,?,?,?,?)")
        || !known.prepare("SELECT 1 FROM media_items WHERE url_hash = ? LIMIT 1"))
        return fail(error, QStringLiteral("Cannot prepare media staging."));
    if (!staging.beginBatch()) return fail(error, QStringLiteral("Cannot begin import batch."));
    qint64 stagedMediaBytes = 0;
    int stagedMediaCount = 0;
    const bool imported = lines(extractedPath(directory, databasePath({}, uid, "zmessage")), cancel, validMessage, [&](const QJsonObject& source) {
        auto wire = toWire(source);
        const auto row = wire.value("_zaloPcRecord").toObject();
        const QString recipient = id(row.value("toUid"));
        const bool group = row.value("isGroup").toVariant().toBool() || recipient.startsWith('g')
            || conversations.contains("g" + recipient);
        QString conv = group ? recipient : (id(row.value("fromUid")) == uid || id(row.value("fromUid")) == "0" ? recipient : id(row.value("fromUid")));
        if (group && conv.startsWith('g')) conv.remove(0, 1);
        if (conv.isEmpty()) return false;
        wire["idTo"] = group ? conv : recipient;
        auto item = stored(wire, uid, english);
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
            if (preview.isEmpty()) {
                if (item.messageType == QLatin1String("image")) preview = QStringLiteral("[Hình ảnh]");
                else if (item.messageType == QLatin1String("video")) preview = QStringLiteral("[Video]");
            }
            c.lastMessage = preview;
            c.timestampStr = item.timeStr;
        }
        const QString kind = item.messageType == "image" ? "photos" : item.messageType == "video" ? "videos"
            : item.messageType == "file" ? "files" : item.messageType == "voice" ? "voice" : "";
        if (kind.isEmpty()) return save();
        const auto body = jsonObjectOf(row.value("message"));
        QStringList urls{body.value("oriUrl").toString(), body.value("hdUrl").toString(), body.value("normalUrl").toString()};
        if (kind == "videos") {
            urls << body.value("href").toString();
        } else {
            urls << item.href << item.mediaUrl << body.value("thumbUrl").toString();
        }
        QSet<QString> archived;
        for (const auto& ref : urls) {
            const auto url = Network::UrlPolicy::sanitizeRemoteReference(ref);
            if (!Network::UrlPolicy::isWebUrl(url)) continue;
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
            for (int i = 0; i < values.size(); ++i) insert.bindValue(i, values.at(i));
            if (!insert.exec()) return false;
            archived.insert(url);
        }
        if (kind != "photos" || archived.isEmpty()) return save();
        auto has = [&](const QString& value) {
            const QString url = Network::UrlPolicy::sanitizeRemoteReference(value);
            if (url.isEmpty()) return false;
            if (archived.contains(url)) return true;
            known.bindValue(0, MediaArchive::urlHashOf(url));
            const bool found = known.exec() && known.next();
            known.finish();
            return found;
        };
        QString full;
        for (const auto& key : {"oriUrl", "hdUrl", "normalUrl"}) {
            if (has(body.value(key).toString())) {
                full = Network::UrlPolicy::sanitizeRemoteReference(body.value(key).toString());
                break;
            }
        }
        if (full.isEmpty()) full = *archived.cbegin();
        const QString thumb = body.value("thumbUrl").toString();
        const QString preview = has(thumb) ? Network::UrlPolicy::sanitizeRemoteReference(thumb) : full;
        const bool replaceHref = !has(item.href);
        const bool replacePreview = !has(item.mediaUrl);
        if (!replaceHref && !replacePreview) return save();
        const auto contentValue = wire.value("content");
        QJsonObject contentObject = jsonObjectOf(contentValue);
        if (replaceHref) {
            item.href = full;
            if (contentObject.contains("href")) contentObject["href"] = full;
        }
        if (replacePreview) {
            item.mediaUrl = preview;
            if (contentObject.contains("thumb")) contentObject["thumb"] = preview;
        }
        if (contentValue.isString()) wire["content"] = QString::fromUtf8(QJsonDocument(contentObject).toJson(QJsonDocument::Compact));
        else if (contentValue.isObject()) wire["content"] = contentObject;
        return save();
    });
    insert.finish();
    known.finish();
    if (!staging.endBatch() || !imported || !media.db.commit())
        return fail(error, cancel.load() ? QStringLiteral("Cancelled.") : QStringLiteral("Cannot convert Zalo PC messages."));
    for (const auto& c : conversations) if (!staging.saveConversation(c)) return fail(error, QStringLiteral("Cannot stage conversation."));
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
    Database source;
    source.db.setConnectOptions("QSQLITE_OPEN_READONLY");
    source.db.setDatabaseName(snapshot);
    if (!source.db.open()) return fail(error, QStringLiteral("Cannot open export snapshot."));
    const auto messagePath = databasePath(directory, uid, "zmessage");
    QDir().mkpath(QFileInfo(messagePath).absolutePath());
    QFile messages(messagePath), conversations(databasePath(directory, uid, "zconversation"));
    if (!messages.open(QIODevice::WriteOnly) || !conversations.open(QIODevice::WriteOnly)) return fail(error, QStringLiteral("Cannot create PC databases."));
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString visible = QStringLiteral(" FROM messages WHERE is_recalled = 0 AND (expire_on = 0 OR expire_on > ?)");
    qint64 totalMessages = 0;
    {
        QSqlQuery count(source.db);
        count.setForwardOnly(true);
        count.prepare(QStringLiteral("SELECT COUNT(*)") + visible);
        count.addBindValue(now);
        if (count.exec() && count.next()) totalMessages = count.value(0).toLongLong();
    }
    Database media;
    QSet<QByteArray> archivedUrls;
    qint64 totalMedia = 0;
    if (!mediaIndex.isEmpty()) {
        media.db.setConnectOptions("QSQLITE_OPEN_READONLY");
        media.db.setDatabaseName(mediaIndex);
        if (!media.db.open()) return fail(error, QStringLiteral("Cannot open media export index."));
        QSqlQuery urls(media.db);
        urls.setForwardOnly(true);
        if (!urls.exec("SELECT url FROM media_items")) return fail(error, urls.lastError().text());
        while (urls.next()) {
            archivedUrls.insert(MediaArchive::lookupKey(urls.value(0).toString()));
            ++totalMedia;
        }
    }
    const qreal messageShare = totalMedia > 0 ? 0.7 : 1.0;
    auto report = [&](qreal value) {
        if (progress) progress(qBound(0.0, value, 1.0));
    };
    QSqlQuery q(source.db);
    q.setForwardOnly(true);
    q.prepare(QStringLiteral("SELECT id, conv_id, sender_id, text, ts, cli_msg_id, is_group, raw, message_type, is_mine")
              + visible + QStringLiteral(" ORDER BY ts, id"));
    q.addBindValue(now);
    if (!q.exec())
        return fail(error, q.lastError().text());
    QHash<QString, QJsonObject> convs;
    struct ResourceReference { QJsonObject row; QString url; QString kind; };
    QMultiHash<QByteArray, ResourceReference> resources;
    qint64 readMessages = 0;
    while (q.next()) {
        if (cancel.load()) return fail(error, QStringLiteral("Cancelled."));
        if (++readMessages % 2048 == 0 && totalMessages > 0)
            report(messageShare * qreal(readMessages) / qreal(totalMessages));
        auto wire = ZaloOfflineStore::decodeRaw(q.value(7));
        const QString conv = q.value(1).toString();
        const bool group = q.value(6).toBool();
        if (wire.isEmpty()) {
            if (q.value(8).toString() == "system" && q.value(2).toString() == "system"
                && q.value(0).toString().startsWith("sys-")) {
                ++tally.localNotices;
                continue;
            }
            if (q.value(8).toString() != "text") {
                ++tally.unsupportedMessages;
                continue;
            }
            wire = {{"content", q.value(3).toString()}, {"msgType", "webchat"}};
        }
        wire["msgId"] = q.value(0).toString(); wire["cliMsgId"] = q.value(5).toString();
        wire["uidFrom"] = q.value(9).toBool() ? uid : q.value(2).toString();
        wire["idTo"] = group ? "g" + conv : (q.value(9).toBool() ? conv : uid);
        wire["ts"] = q.value(4).toLongLong();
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
            QJsonObject slim;
            for (const auto field : {"msgId", "cliMsgId", "fromUid", "toUid", "originMsgType"}) {
                if (const auto value = pc.value(QLatin1String(field)); !value.isUndefined()) slim.insert(QLatin1String(field), value);
            }
            for (const auto& url : urls) {
                const QByteArray key = MediaArchive::lookupKey(url);
                if (archivedUrls.contains(key)) resources.insert(key, {slim, url, kind});
            }
        }
        if (!writeLine(messages, pc)) return fail(error, QStringLiteral("Cannot write PC message."));
        const QString key = (group ? "g" : "") + conv;
        auto& c = convs[key];
        if (c.isEmpty()) c = {{"userId", key}, {"isGroup", group ? 1 : 0}, {"firstSmsLocalId", q.value(5).toString()}, {"numMsg", 0}};
        c["preLastSmsLocalId"] = c.value("lastSmsLocalId");
        c["lastSmsLocalId"] = q.value(5).toString(); c["numMsg"] = c.value("numMsg").toInt() + 1;
    }
    for (const auto& c : convs) if (!writeLine(conversations, c)) return fail(error, QStringLiteral("Cannot write PC conversation."));
    if (!messages.flush() || !conversations.flush()) return fail(error, QStringLiteral("Cannot flush PC databases."));
    messages.close(); conversations.close();
    archivedUrls.clear();
    report(messageShare);
    if (!mediaIndex.isEmpty()) {
        QSqlQuery mq(media.db);
        mq.setForwardOnly(true);
        if (!mq.exec("SELECT url, conv_id, local_path, file_name, kind, msg_id FROM media_items")) return fail(error, mq.lastError().text());
        QSet<QString> destinations;
        QHash<QString, bool> omitted;
        auto omit = [&](const QString& key, bool present) {
            if (!destinations.contains(key)) omitted[key] = omitted.value(key) || present;
        };
        qint64 stagedMediaBytes = 0;
        qint64 readMedia = 0;
        while (mq.next()) {
            if (cancel.load()) return fail(error, QStringLiteral("Cancelled."));
            if (++readMedia % 256 == 0)
                report(messageShare + (1.0 - messageShare) * qreal(readMedia) / qreal(totalMedia));
            const auto references = resources.values(MediaArchive::lookupKey(mq.value(0).toString()));
            if (references.isEmpty()) continue;
            const QString src = QDir(mediaRoot).filePath(mq.value(2).toString());
            const QString root = QFileInfo(mediaRoot).canonicalFilePath() + '/';
            const bool present = QFileInfo(src).canonicalFilePath().startsWith(root) && QFileInfo(src).isFile();
            const bool available = present && segment(mq.value(1).toString());
            const QString kind = mq.value(4).toString();
            for (const auto& ref : references) {
                if (cancel.load()) return fail(error, QStringLiteral("Cancelled."));
                const QString reference = ref.row.value("msgId").toString() + '\n' + ref.url;
                if (ref.kind != kind) {
                    if (!present && ref.kind == QLatin1String("videos") && kind == QLatin1String("photos"))
                        omit(reference + QStringLiteral("\nthumbnail"), false);
                    continue;
                }
                const QString relative = resourcePath(ref.row, ref.url, ref.kind, uid);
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
                const auto size = QFileInfo(src).size();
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
