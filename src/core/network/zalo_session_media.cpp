#include "zalo_session.h"

#include "ai_stickers.h"

#include <QDateTime>
#include <QJsonObject>

namespace Zalos::Core::Network {

void ZaloSession::fetchGifs(const QString& keyword, int offset, Callback cb) {
    if (keyword.trimmed().isEmpty()) {
        apiGet("sticker", "/api/message/giphy/trending", {{"offset", offset}, {"limit", 24}}, cb);
    } else {
        apiGet("sticker", "/api/message/giphy/search", {{"keyword", keyword.trimmed()}, {"offset", offset}, {"limit", 24}}, cb);
    }
}

void ZaloSession::fetchGiphyCategories(Callback cb) {
    apiGet("sticker", "/api/message/giphy/cates", {{"offset", 0}, {"limit", 30}}, cb);
}

void ZaloSession::sendSticker(const QString& threadId, bool isGroup, qint64 stickerId, qint64 cateId, int type,
                              Callback cb, const QString& cliMsgId, qint64 ttl) {
    const qint64 clientId = cliMsgId.isEmpty() ? QDateTime::currentMSecsSinceEpoch() : cliMsgId.toLongLong();
    QJsonObject params{
        {"stickerId", stickerId},
        {"cateId", cateId},
        {"type", type},
        {"clientId", clientId},
        {"imei", m_imei},
        {"zsource", 101},
        {"ttl", ttl},
    };
    params[isGroup ? "grid" : "toid"] = threadId;
    if (isGroup) apiPost("group", "/api/group/sticker", params, cb, {{"nretry", "0"}});
    else apiPost("chat", "/api/message/sticker", params, cb, {{"nretry", "0"}});
}

void ZaloSession::sendAiSticker(const QString& threadId, bool isGroup, const QVariantMap& sticker, Callback cb,
                                const QString& cliMsgId, qint64 ttl) {
    QJsonObject params = AiStickers::sendParams(sticker);
    params["clientId"] = cliMsgId.isEmpty() ? QDateTime::currentMSecsSinceEpoch() : cliMsgId.toLongLong();
    params["zsource"] = -1;
    params["ttl"] = ttl;
    if (isGroup) {
        params["grid"] = threadId;
        params["visibility"] = 0;
    } else {
        params["toId"] = threadId;
    }
    apiPost("file", isGroup ? "/api/group/photo_url" : "/api/message/photo_url", params, cb, {{"nretry", "0"}});
}

void ZaloSession::parseLink(const QString& link, Callback cb) {
    apiGet("file", "/api/message/parselink", {{"link", link}, {"version", 1}, {"imei", m_imei}}, cb);
}

void ZaloSession::scanUrl(const QString& url, Callback cb) {
    apiPost("file", "/api/message/scanurl", QJsonObject{{"url", url}}, cb);
}

void ZaloSession::fetchMediaStorePreview(const QString& threadId, bool isSendToMe, int limit, Callback cb) {
    QJsonObject params{{"limit", qBound(1, limit, 100)}};
    if (!isSendToMe) {
        params["group_id"] = threadId;
        params["imei"] = m_imei;
    }
    apiPost(isSendToMe ? QStringLiteral("media_store_send2me") : QStringLiteral("media_store"),
            isSendToMe ? QStringLiteral("/api/media/oneone/preview?") : QStringLiteral("/api/mediastore/preview?"),
            params, cb, {{"__params_in_query", "1"}});
}

}
