#include "shared_media.h"

#include "base/epoch_time.h"
#include "base/json_view.h"
#include "base/url_policy.h"
#include "platform/language.h"
#include "zalo_session.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <optional>
#include <utility>

namespace Zalos::Core::Network {

using Models::SharedItem;
using Models::SharedKind;

namespace {

constexpr int kStoredReach = 300;

bool inSharedList(const SharedItem& item, SharedKind list) {
    return item.kind == list || (list == SharedKind::Media && item.isVideo());
}

std::optional<SharedKind> cloudKindOf(const QString& name) {
    if (name == QLatin1String("media")) return SharedKind::Media;
    if (name == QLatin1String("video")) return SharedKind::Video;
    if (name == QLatin1String("file")) return SharedKind::File;
    if (name == QLatin1String("link")) return SharedKind::Link;
    if (name == QLatin1String("voice")) return SharedKind::Voice;
    if (name == QLatin1String("map")) return SharedKind::Map;
    if (name == QLatin1String("bank")) return SharedKind::Bank;
    return std::nullopt;
}

SharedKind sharedListOf(const QString& messageType) {
    if (messageType == QLatin1String("image") || messageType == QLatin1String("video")) return SharedKind::Media;
    if (messageType == QLatin1String("file")) return SharedKind::File;
    if (messageType == QLatin1String("voice")) return SharedKind::Voice;
    if (messageType == QLatin1String("location")) return SharedKind::Map;
    if (messageType == QLatin1String("bankcard")) return SharedKind::Bank;
    return SharedKind::Link;
}

QString firstLinkIn(const QString& text) {
    static const QRegularExpression pattern(QStringLiteral(R"(https?://[^\s<>"']+)"));
    if (!text.contains(QLatin1String("http"))) return {};
    QString link = pattern.match(text).captured(0);
    while (!link.isEmpty() && QStringLiteral(".,;:!?)]}").contains(link.back())) link.chop(1);
    return link;
}

std::optional<SharedItem> sharedItemFrom(const Models::MessageItem& m, SharedKind list) {
    if (m.isRecalled) return std::nullopt;
    const QString msgType = m.messageType();
    const bool plainLink = list == SharedKind::Link && m.type() != Models::MessageType::Link;
    if (!plainLink && sharedListOf(msgType) != list) return std::nullopt;
    SharedItem item;
    item.kind = list;
    item.id = m.id;
    item.ts = m.ts;
    item.title = m.text;
    item.url = m.href();
    switch (list) {
    case SharedKind::Media:
    case SharedKind::Video:
        if (m.mediaUrl().isEmpty()) return std::nullopt;
        item.thumb = m.mediaUrl();
        if (item.url.isEmpty()) item.url = m.mediaUrl();
        if (m.type() == Models::MessageType::Video) {
            item.kind = SharedKind::Video;
            item.fileSize = m.fileSize();
        }
        break;
    case SharedKind::File:
        if (item.url.isEmpty()) item.url = m.mediaUrl();
        item.fileSize = m.fileSize();
        break;
    case SharedKind::Voice:
        if (item.url.isEmpty()) return std::nullopt;
        item.fileSize = m.fileSize();
        break;
    case SharedKind::Link:
        if (plainLink) {
            item.url = firstLinkIn(m.text);
            if (item.url.isEmpty()) return std::nullopt;
            item.title = item.url;
        } else {
            if (item.title.isEmpty()) item.title = item.url;
            item.thumb = m.mediaUrl();
        }
        break;
    case SharedKind::Map:
        item.thumb = m.mediaUrl();
        break;
    case SharedKind::Bank:
        item.url.clear();
        item.binBank = m.extra().value(QStringLiteral("binBank")).toInt();
        break;
    }
    return item;
}

constexpr std::chrono::seconds kServerListFresh{60};

void sortNewestFirst(QVector<SharedItem>& items) {
    std::stable_sort(items.begin(), items.end(), [](const SharedItem& a, const SharedItem& b) { return a.ts > b.ts; });
}

}

SharedMedia::SharedMedia(Hooks hooks, QObject* parent) : SessionService(hooks, parent), m_hooks(std::move(hooks)) {}

void SharedMedia::reset() {
    dropPendingReplies();
    clear();
}

void SharedMedia::fetch(const QString& convId) {
    ZaloSession* active = session();
    if (!active || convId.isEmpty() || !m_freshUntil.value(convId).hasExpired()) return;
    m_freshUntil.insert(convId, QDeadlineTimer(kServerListFresh));
    const bool isSendToMe = (convId == m_hooks.cloudId());
    active->fetchMediaStorePreview(convId, isSendToMe, 50,
        whileCurrent([this, convId](bool ok, const QJsonValue& data, const QString&, int) {
            if (!ok) {
                m_freshUntil.remove(convId);
                return;
            }
            QJsonArray arr;
            if (data.isArray()) arr = data.toArray();
            else if (data.isObject()) {
                const QJsonObject obj = data.toObject();
                arr = obj.contains("items") ? obj.value("items").toArray() : obj.value("data").toArray();
            }
            QVector<SharedItem> rows;
            rows.reserve(arr.size());
            for (const QJsonValue& v : arr) {
                const QJsonObject item = v.toObject();
                const QString rawType = item.value("type").toString();
                const QString msgId = idOf(item.value("global_msg_id").isUndefined() ? item.value("msgId") : item.value("global_msg_id"));
                const QString ownerId = idOf(item.value("owner_id").isUndefined() ? item.value("fromUid") : item.value("owner_id"));
                qint64 ts = item.value("created_time").toVariant().toLongLong();
                if (ts <= 0) ts = item.value("sendDttm").toVariant().toLongLong();
                ts = epochMs(ts);
                const QString srcUrl = UrlPolicy::sanitizeRemoteReference(
                    item.value("src_url").toString(item.value("href").toString(item.value("url").toString())));
                const QString thumb = UrlPolicy::sanitizeRemoteReference(
                    item.value("thumb_url").toString(item.value("thumb").toString(item.value("previewThumb").toString())));
                const QString title = item.value("file_name").toString(item.value("title").toString());
                const qint64 fileSize = item.value("file_size").toVariant().toLongLong();
                SharedItem row;
                row.id = msgId;
                row.ts = ts;
                row.url = srcUrl;
                if (rawType == QLatin1String("media") || rawType == QLatin1String("image")) {
                    if (srcUrl.isEmpty() && thumb.isEmpty()) continue;
                    const int subType = item.value("sub_type").toInt(item.value("subType").toInt(1));
                    row.kind = subType == 2 ? SharedKind::Video : SharedKind::Media;
                    if (srcUrl.isEmpty()) row.url = thumb;
                    row.thumb = thumb.isEmpty() ? srcUrl : thumb;
                } else if (rawType == QLatin1String("file")) {
                    if (srcUrl.isEmpty() && title.isEmpty()) continue;
                    row.kind = SharedKind::File;
                    row.title = title.isEmpty() ? Platform::L("Tệp đính kèm", "Attachment") : title;
                    row.fileSize = fileSize;
                } else if (rawType == QLatin1String("link")) {
                    if (srcUrl.isEmpty()) continue;
                    row.kind = SharedKind::Link;
                    row.title = title.isEmpty() ? srcUrl : title;
                    row.thumb = thumb;
                } else {
                    continue;
                }
                row.senderName = m_hooks.personName(ownerId);
                rows.append(std::move(row));
            }
            m_serverItems.insert(convId, std::move(rows));
            emit updated(convId);
        }));
}

QVector<SharedItem> SharedMedia::openThreadItems(SharedKind kind, int limit) const {
    QVector<SharedItem> out;
    const QVector<Models::MessageItem>& thread = m_hooks.messages()->threadOf(m_hooks.currentThread());
    for (auto it = thread.crbegin(); it != thread.crend() && out.size() < limit; ++it) {
        std::optional<SharedItem> item = sharedItemFrom(*it, kind);
        if (!item) continue;
        if (kind == SharedKind::Media) item->title.clear();
        item->senderName = it->senderName;
        if (item->senderName.isEmpty() && !it->isMine && !it->senderId.isEmpty() && it->senderId != QLatin1String("system"))
            item->senderName = m_hooks.personName(it->senderId);
        out.append(std::move(*item));
    }
    return out;
}

QVector<SharedItem> SharedMedia::items(const QString& convId, SharedKind kind, int limit) const {
    QVector<SharedItem> out;
    if (!convId.isEmpty() && convId == m_hooks.currentThread()) out = openThreadItems(kind, limit);
    const QVector<SharedItem> server = m_serverItems.value(convId);
    if (std::none_of(server.cbegin(), server.cend(), [kind](const SharedItem& item) { return inSharedList(item, kind); })) return out;

    QSet<QString> seenIds;
    QSet<QString> seenUrls;
    for (const SharedItem& item : std::as_const(out)) {
        if (!item.id.isEmpty()) seenIds.insert(item.id);
        if (!item.url.isEmpty()) seenUrls.insert(item.url);
    }
    for (const SharedItem& item : server) {
        if (out.size() >= limit) break;
        if (!inSharedList(item, kind)) continue;
        if ((!item.id.isEmpty() && seenIds.contains(item.id)) || (!item.url.isEmpty() && seenUrls.contains(item.url))) continue;
        if (!item.id.isEmpty()) seenIds.insert(item.id);
        if (!item.url.isEmpty()) seenUrls.insert(item.url);
        out.append(item);
    }
    sortNewestFirst(out);
    return out;
}

QString SharedMedia::fallbackTitle(SharedKind kind) const {
    switch (kind) {
    case SharedKind::Media: return t("Hình ảnh", "Photo");
    case SharedKind::Video: return QStringLiteral("Video");
    case SharedKind::File: return t("Tập tin", "File");
    case SharedKind::Voice: return t("Tin nhắn thoại", "Voice message");
    case SharedKind::Map: return t("Vị trí được chia sẻ", "Shared location");
    case SharedKind::Bank: return t("Thông tin chuyển khoản", "Bank transfer details");
    case SharedKind::Link: break;
    }
    return t("Liên kết", "Link");
}

QVector<SharedItem> SharedMedia::storedItems(const QString& convId, std::optional<SharedKind> wanted, int limit) const {
    QVector<SharedItem> out;
    const QVector<Models::MessageItem> stored = m_hooks.storedMessages(convId, kStoredReach);
    for (auto it = stored.crbegin(); it != stored.crend() && out.size() < limit; ++it) {
        std::optional<SharedItem> item = sharedItemFrom(*it, sharedListOf(it->messageType()));
        if (!item || (wanted && item->kind != *wanted)) continue;
        item->senderName = m_hooks.senderName(*it);
        item->timeText = it->timeStr;
        out.append(std::move(*item));
    }
    return out;
}

QVector<SharedItem> SharedMedia::cloudItems(const QString& kind) const {
    const QString cloudId = m_hooks.cloudId();
    if (cloudId.isEmpty() || !session()) return {};
    const std::optional<SharedKind> wanted = cloudKindOf(kind);

    QVector<SharedItem> out;
    if (m_hooks.currentThread() == cloudId) {
        if (wanted == SharedKind::Media || wanted == SharedKind::Video) {
            out = openThreadItems(SharedKind::Media, 200);
            out.removeIf([&wanted](const SharedItem& item) { return item.kind != *wanted; });
        } else if (wanted) {
            out = openThreadItems(*wanted, 100);
        } else {
            for (const SharedKind part : {SharedKind::Media, SharedKind::File, SharedKind::Link, SharedKind::Voice,
                                          SharedKind::Map, SharedKind::Bank})
                out.append(openThreadItems(part, 50));
        }
    } else {
        out = storedItems(cloudId, wanted, kStoredReach);
    }
    for (SharedItem& item : out) {
        if (item.title.isEmpty()) item.title = fallbackTitle(item.kind);
    }
    if (!wanted) sortNewestFirst(out);
    return out;
}

QVariantMap SharedMedia::cloudSummary() const {
    int media = 0;
    int files = 0;
    int links = 0;
    int maps = 0;
    int banks = 0;
    qreal fileBytes = 0;
    const QVector<SharedItem> items = cloudItems();
    for (const SharedItem& item : items) {
        switch (item.kind) {
        case SharedKind::Media:
        case SharedKind::Video: ++media; break;
        case SharedKind::File:
            ++files;
            fileBytes += qreal(item.fileSize);
            break;
        case SharedKind::Link: ++links; break;
        case SharedKind::Map: ++maps; break;
        case SharedKind::Bank: ++banks; break;
        case SharedKind::Voice: break;
        }
    }
    return {{QStringLiteral("mediaCount"), media}, {QStringLiteral("fileCount"), files},
            {QStringLiteral("linkCount"), links}, {QStringLiteral("mapCount"), maps},
            {QStringLiteral("bankCount"), banks}, {QStringLiteral("fileBytes"), fileBytes}};
}

}
