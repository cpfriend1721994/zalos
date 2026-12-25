#include "shared_media.h"

#include "epoch_time.h"
#include "json_view.h"
#include "url_policy.h"
#include "zalo_session.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <utility>

namespace Zalos::Core::Network {

using Detail::idOf;

SharedMedia::SharedMedia(Hooks hooks, QObject* parent) : SessionService(hooks, parent), m_hooks(std::move(hooks)) {}

void SharedMedia::reset() {
    dropPendingReplies();
    clear();
}

void SharedMedia::fetch(const QString& convId) {
    ZaloSession* active = session();
    if (!active || convId.isEmpty()) return;
    const bool isSendToMe = (convId == m_hooks.cloudId());
    active->fetchMediaStorePreview(convId, isSendToMe, 50,
        whileCurrent([this, convId](bool ok, const QJsonValue& data, const QString&, int) {
            if (!ok) return;
            QJsonArray arr;
            if (data.isArray()) arr = data.toArray();
            else if (data.isObject()) {
                const QJsonObject obj = data.toObject();
                arr = obj.contains("items") ? obj.value("items").toArray() : obj.value("data").toArray();
            }
            QVariantList mediaList;
            QVariantList fileList;
            QVariantList linkList;
            for (const QJsonValue& v : arr) {
                const QJsonObject item = v.toObject();
                const QString rawType = item.value("type").toString();
                const QString msgId = idOf(item.value("global_msg_id").isUndefined() ? item.value("msgId") : item.value("global_msg_id"));
                const QString ownerId = idOf(item.value("owner_id").isUndefined() ? item.value("fromUid") : item.value("owner_id"));
                qint64 ts = item.value("created_time").toVariant().toLongLong();
                if (ts <= 0) ts = item.value("sendDttm").toVariant().toLongLong();
                ts = epochMs(ts);
                const QString sender = m_hooks.personName(ownerId);
                const QString srcUrl = UrlPolicy::sanitizeRemoteReference(
                    item.value("src_url").toString(item.value("href").toString(item.value("url").toString())));
                const QString thumb = UrlPolicy::sanitizeRemoteReference(
                    item.value("thumb_url").toString(item.value("thumb").toString(item.value("previewThumb").toString())));
                const QString title = item.value("file_name").toString(item.value("title").toString());
                const qint64 fileSize = item.value("file_size").toVariant().toLongLong();
                QVariantMap entry{{"msgId", msgId}, {"senderName", sender}, {"ts", ts}};
                if (rawType == QLatin1String("media") || rawType == QLatin1String("image")) {
                    const int subType = item.value("sub_type").toInt(item.value("subType").toInt(1));
                    const QString mediaUrl = srcUrl.isEmpty() ? thumb : srcUrl;
                    if (mediaUrl.isEmpty() && thumb.isEmpty()) continue;
                    entry["thumb"] = thumb.isEmpty() ? mediaUrl : thumb;
                    entry["url"] = mediaUrl;
                    entry["isVideo"] = (subType == 2);
                    mediaList.append(entry);
                } else if (rawType == QLatin1String("file")) {
                    if (srcUrl.isEmpty() && title.isEmpty()) continue;
                    entry["title"] = title.isEmpty() ? QStringLiteral("Tệp đính kèm") : title;
                    entry["url"] = srcUrl;
                    entry["fileSize"] = fileSize;
                    fileList.append(entry);
                } else if (rawType == QLatin1String("link")) {
                    if (srcUrl.isEmpty()) continue;
                    entry["title"] = title.isEmpty() ? srcUrl : title;
                    entry["url"] = srcUrl;
                    if (!thumb.isEmpty()) entry["thumb"] = thumb;
                    linkList.append(entry);
                }
            }
            QHash<QString, QVariantList> store;
            store.insert(QStringLiteral("media"), mediaList);
            store.insert(QStringLiteral("file"), fileList);
            store.insert(QStringLiteral("link"), linkList);
            m_serverItems.insert(convId, store);
            emit updated(convId);
        }));
}

QVariantList SharedMedia::items(const QString& convId, const QString& kind, int limit) const {
    QVariantList out = (!convId.isEmpty() && convId == m_hooks.currentThread())
                           ? m_hooks.messages()->sharedItems(kind, limit)
                           : QVariantList{};
    const QVariantList server = m_serverItems.value(convId).value(kind);
    if (server.isEmpty()) return out;

    QSet<QString> seenIds;
    QSet<QString> seenUrls;
    for (const QVariant& v : std::as_const(out)) {
        const QVariantMap m = v.toMap();
        const QString mid = m.value("msgId").toString();
        const QString u = m.value("url").toString();
        if (!mid.isEmpty()) seenIds.insert(mid);
        if (!u.isEmpty()) seenUrls.insert(u);
    }
    for (const QVariant& v : server) {
        if (out.size() >= limit) break;
        const QVariantMap m = v.toMap();
        const QString mid = m.value("msgId").toString();
        const QString u = m.value("url").toString();
        if ((!mid.isEmpty() && seenIds.contains(mid)) || (!u.isEmpty() && seenUrls.contains(u))) continue;
        if (!mid.isEmpty()) seenIds.insert(mid);
        if (!u.isEmpty()) seenUrls.insert(u);
        out.append(m);
    }
    QVector<std::pair<qint64, QVariant>> stamped;
    stamped.reserve(out.size());
    for (const QVariant& v : std::as_const(out)) stamped.emplaceBack(v.toMap().value("ts").toLongLong(), v);
    std::stable_sort(stamped.begin(), stamped.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    out.clear();
    for (const auto& entry : std::as_const(stamped)) out.append(entry.second);
    if (out.size() > limit) out.resize(limit);
    return out;
}

QVariantList SharedMedia::cloudItems(const QString& kind) const {
    QVariantList items = cloudItemsUnkeyed(kind);
    for (auto& item : items) {
        QVariantMap m = item.toMap();
        const qint64 ts = m.value(QStringLiteral("ts")).toLongLong();
        m[QStringLiteral("dayKey")] = ts >= 946684800000LL
            ? QDateTime::fromMSecsSinceEpoch(ts).toString(QStringLiteral("yyyy-MM-dd"))
            : QString();
        item = m;
    }
    return items;
}

QVariantList SharedMedia::cloudItemsUnkeyed(const QString& kind) const {
    const QString cloudId = m_hooks.cloudId();
    if (cloudId.isEmpty() || !session()) {
        return {};
    }

    auto tagList = [this](const QVariantList& list, const QString& type) {
        QVariantList out;
        out.reserve(list.size());
        for (const QVariant& item : list) {
            QVariantMap m = item.toMap();
            const bool isVideo = m.value(QStringLiteral("isVideo")).toBool();
            const QString itemType = type == QLatin1String("media") && isVideo ? QStringLiteral("video") : type;
            m[QStringLiteral("itemType")] = itemType;
            if (m.value(QStringLiteral("title")).toString().isEmpty()) {
                QString fallback = t("Liên kết", "Link");
                if (itemType == QLatin1String("media")) {
                    fallback = t("Hình ảnh", "Photo");
                } else if (itemType == QLatin1String("video")) {
                    fallback = QStringLiteral("Video");
                } else if (itemType == QLatin1String("file")) {
                    fallback = t("Tập tin", "File");
                } else if (itemType == QLatin1String("voice")) {
                    fallback = t("Tin nhắn thoại", "Voice message");
                } else if (itemType == QLatin1String("map")) {
                    fallback = t("Vị trí được chia sẻ", "Shared location");
                } else if (itemType == QLatin1String("bank")) {
                    fallback = t("Thông tin chuyển khoản", "Bank transfer details");
                }
                m[QStringLiteral("title")] = fallback;
            }
            out.append(m);
        }
        return out;
    };
    auto onlyType = [](const QVariantList& list, const QString& type) {
        QVariantList out;
        for (const QVariant& item : list) {
            if (item.toMap().value(QStringLiteral("itemType")).toString() == type) out.append(item);
        }
        return out;
    };

    if (m_hooks.currentThread() == cloudId) {
        const Models::MessageModel* messages = m_hooks.messages();
        if (kind == QLatin1String("media") || kind == QLatin1String("video"))
            return onlyType(tagList(messages->sharedItems(QStringLiteral("media"), 200), QStringLiteral("media")), kind);
        if (kind == QLatin1String("file") || kind == QLatin1String("link") || kind == QLatin1String("voice")
            || kind == QLatin1String("map") || kind == QLatin1String("bank"))
            return tagList(messages->sharedItems(kind, 100), kind);
        QVariantList all;
        for (const QString& part : {QStringLiteral("media"), QStringLiteral("file"), QStringLiteral("link"),
                                    QStringLiteral("voice"), QStringLiteral("map"), QStringLiteral("bank")}) {
            all.append(tagList(messages->sharedItems(part, 50), part));
        }
        std::sort(all.begin(), all.end(), [](const QVariant& a, const QVariant& b) {
            return a.toMap().value("ts").toLongLong() > b.toMap().value("ts").toLongLong();
        });
        return all;
    }

    const auto msgs = m_hooks.storedMessages(cloudId, 300);
    static const QRegularExpression urlRegex(QStringLiteral(R"(https?://[^\s<>"']+)"));

    QVariantList mediaList;
    QVariantList videoList;
    QVariantList fileList;
    QVariantList voiceList;
    QVariantList linkList;
    QVariantList mapList;
    QVariantList bankList;

    for (int i = msgs.size() - 1; i >= 0; --i) {
        const auto& m = msgs.at(i);
        if (m.isRecalled) continue;
        QVariantMap e{
            {QStringLiteral("msgId"), m.id},
            {QStringLiteral("senderName"), m_hooks.senderName(m)},
            {QStringLiteral("ts"), m.ts},
            {QStringLiteral("timeStr"), m.timeStr}
        };

        if (m.messageType == QLatin1String("image") || m.messageType == QLatin1String("video")) {
            if (m.mediaUrl.isEmpty()) continue;
            const bool isVid = (m.messageType == QLatin1String("video"));
            e[QStringLiteral("itemType")] = isVid ? QStringLiteral("video") : QStringLiteral("media");
            e[QStringLiteral("thumb")] = m.mediaUrl;
            e[QStringLiteral("url")] = m.href.isEmpty() ? m.mediaUrl : m.href;
            e[QStringLiteral("isVideo")] = isVid;
            e[QStringLiteral("title")] = m.text.isEmpty() ? (isVid ? QStringLiteral("Video") : t("Hình ảnh", "Photo")) : m.text;
            if (isVid) {
                e[QStringLiteral("fileSize")] = m.fileSize;
                videoList.append(e);
            } else {
                mediaList.append(e);
            }
        } else if (m.messageType == QLatin1String("file")) {
            e[QStringLiteral("itemType")] = QStringLiteral("file");
            e[QStringLiteral("title")] = m.text.isEmpty() ? t("Tập tin", "File") : m.text;
            e[QStringLiteral("url")] = m.href.isEmpty() ? m.mediaUrl : m.href;
            e[QStringLiteral("fileSize")] = m.fileSize;
            fileList.append(e);
        } else if (m.messageType == QLatin1String("voice")) {
            if (m.href.isEmpty()) continue;
            e[QStringLiteral("itemType")] = QStringLiteral("voice");
            e[QStringLiteral("title")] = m.text.isEmpty() ? t("Tin nhắn thoại", "Voice message") : m.text;
            e[QStringLiteral("url")] = m.href;
            e[QStringLiteral("fileSize")] = m.fileSize;
            voiceList.append(e);
        } else if (m.messageType == QLatin1String("link")) {
            e[QStringLiteral("itemType")] = QStringLiteral("link");
            e[QStringLiteral("url")] = m.href;
            e[QStringLiteral("title")] = m.text.isEmpty() ? m.href : m.text;
            e[QStringLiteral("thumb")] = m.mediaUrl;
            linkList.append(e);
        } else if (m.messageType == QLatin1String("location")) {
            e[QStringLiteral("itemType")] = QStringLiteral("map");
            e[QStringLiteral("url")] = m.href;
            e[QStringLiteral("title")] = m.text.isEmpty() ? t("Vị trí được chia sẻ", "Shared location") : m.text;
            e[QStringLiteral("thumb")] = m.mediaUrl;
            mapList.append(e);
        } else if (m.messageType == QLatin1String("bankcard")) {
            e[QStringLiteral("itemType")] = QStringLiteral("bank");
            e[QStringLiteral("title")] = m.text.isEmpty() ? t("Thông tin chuyển khoản", "Bank transfer details") : m.text;
            e[QStringLiteral("binBank")] = m.extra.value(QStringLiteral("binBank")).toInt();
            bankList.append(e);
        } else {
            const auto match = urlRegex.match(m.text);
            if (match.hasMatch()) {
                QString link = match.captured(0);
                while (!link.isEmpty() && QStringLiteral(".,;:!?)]}").contains(link.back())) link.chop(1);
                e[QStringLiteral("itemType")] = QStringLiteral("link");
                e[QStringLiteral("url")] = link;
                e[QStringLiteral("title")] = link;
                linkList.append(e);
            }
        }
    }

    if (kind == QLatin1String("media")) return mediaList;
    if (kind == QLatin1String("video")) return videoList;
    if (kind == QLatin1String("file")) return fileList;
    if (kind == QLatin1String("link")) return linkList;
    if (kind == QLatin1String("voice")) return voiceList;
    if (kind == QLatin1String("map")) return mapList;
    if (kind == QLatin1String("bank")) return bankList;

    QVariantList all = mediaList;
    all.append(videoList);
    all.append(fileList);
    all.append(linkList);
    all.append(voiceList);
    all.append(mapList);
    all.append(bankList);
    std::sort(all.begin(), all.end(), [](const QVariant& a, const QVariant& b) {
        return a.toMap().value("ts").toLongLong() > b.toMap().value("ts").toLongLong();
    });
    return all;
}

QVariantMap SharedMedia::cloudSummary() const {
    int media = 0;
    int files = 0;
    int links = 0;
    int maps = 0;
    int banks = 0;
    qreal fileBytes = 0;
    const QVariantList items = cloudItemsUnkeyed(QStringLiteral("all"));
    for (const QVariant& item : items) {
        const QVariantMap map = item.toMap();
        const QString type = map.value(QStringLiteral("itemType")).toString();
        if (type == QLatin1String("media") || type == QLatin1String("video")) {
            ++media;
        } else if (type == QLatin1String("file")) {
            ++files;
            fileBytes += map.value(QStringLiteral("fileSize")).toDouble();
        } else if (type == QLatin1String("link")) {
            ++links;
        } else if (type == QLatin1String("map")) {
            ++maps;
        } else if (type == QLatin1String("bank")) {
            ++banks;
        }
    }
    return {{QStringLiteral("mediaCount"), media}, {QStringLiteral("fileCount"), files},
            {QStringLiteral("linkCount"), links}, {QStringLiteral("mapCount"), maps},
            {QStringLiteral("bankCount"), banks}, {QStringLiteral("fileBytes"), fileBytes}};
}

}
