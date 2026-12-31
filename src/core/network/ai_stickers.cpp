#include "ai_stickers.h"

#include "base/json_view.h"
#include "base/url_policy.h"
#include "message_parse_helpers.h"

namespace Zalos::Core::Network::AiStickers {

namespace {

constexpr int kPhotoStickerType = 1;
constexpr int kNoBorderLayout = 3;
constexpr qint64 kEpochSecondsFloor = 1'000'000'000LL;
constexpr qint64 kEpochMsFloor = 1'000'000'000'000LL;

QVariantMap stickerMap(qint64 id, const QString& url, int width, int height) {
    if (id <= 0 || width <= 0 || height <= 0 || !UrlPolicy::isWebUrl(url)) return {};
    return {{QStringLiteral("aiId"), id},
            {QStringLiteral("url"), url},
            {QStringLiteral("width"), width},
            {QStringLiteral("height"), height}};
}

}

QVariantList fromList(const QJsonArray& stickers) {
    QVariantList out;
    for (const QJsonValue& value : stickers) {
        const QJsonObject o = value.toObject();
        const QVariantMap sticker = stickerMap(jsonInt64(o.value(QLatin1String("id"))), o.value(QLatin1String("url")).toString(),
                                               jsonInt32(o.value(QLatin1String("width"))), jsonInt32(o.value(QLatin1String("height"))));
        if (!sticker.isEmpty()) out.append(sticker);
    }
    return out;
}

qint64 expiryOf(const QJsonValue& expiredTime, qint64 now) {
    const qint64 value = jsonInt64(expiredTime);
    if (value <= 0) return now;
    if (value >= kEpochMsFloor) return value;
    if (value >= kEpochSecondsFloor) return value * 1000;
    return now + value;
}

QVariantMap fromPhoto(const QJsonObject& content, const QJsonObject& params, const QJsonObject& properties) {
    if (jsonInt32(params.value(QLatin1String("pStickerType"))) != kPhotoStickerType) return {};
    const QJsonValue contentId = params.value(QLatin1String("contentId"));
    const QJsonObject webp = Detail::parseNestedJsonObject(params.value(QLatin1String("webp")));
    const bool described = !contentId.isUndefined() && !contentId.isNull() && !webp.isEmpty();
    if (jsonInt32(properties.value(QLatin1String("type"))) != kNoBorderLayout && !described) return {};

    QString url;
    for (const QString& candidate : {Detail::pickString(content, {"href", "oriUrl", "hdUrl", "normalUrl"}),
                                     webp.value(QLatin1String("url")).toString(), Detail::pickString(content, {"thumb", "thumbUrl"})}) {
        url = UrlPolicy::sanitizeRemoteReference(candidate);
        if (UrlPolicy::isWebUrl(url)) break;
        url.clear();
    }
    if (url.isEmpty()) return {};
    const auto side = [&](const char* key) {
        const int own = jsonInt32(params.value(QLatin1String(key)));
        return own > 0 ? own : jsonInt32(webp.value(QLatin1String(key)));
    };
    const QVariantMap full = stickerMap(jsonInt64(contentId), url, side("width"), side("height"));
    return full.isEmpty() ? QVariantMap{{QStringLiteral("url"), url}} : full;
}

QVariantMap fromRaw(const QJsonObject& raw) {
    const QJsonObject content = Detail::parseNestedJsonObject(raw.value(QLatin1String("content")));
    if (content.isEmpty()) return {};
    return fromPhoto(content, Detail::parseNestedJsonObject(content.value(QLatin1String("params"))),
                     Detail::parseNestedJsonObject(raw.value(QLatin1String("propertyExt"))));
}

bool isAiSticker(const QVariantMap& sticker) {
    return sticker.value(QStringLiteral("aiId")).toLongLong() > 0;
}

QJsonObject sendParams(const QVariantMap& sticker) {
    const QString url = sticker.value(QStringLiteral("url")).toString();
    const int width = sticker.value(QStringLiteral("width")).toInt();
    const int height = sticker.value(QStringLiteral("height")).toInt();
    const QJsonObject source{{"sSrcStr", QString()}, {"sSrcType", -1}};
    return {
        {"title", QString()},
        {"oriUrl", url},
        {"thumbUrl", url},
        {"hdUrl", url},
        {"width", width},
        {"height", height},
        {"properties", compactJson(QJsonObject{{"subType", 0}, {"color", -1}, {"size", -1}, {"type", kNoBorderLayout}, {"ext", compactJson(source)}})},
        {"contentId", sticker.value(QStringLiteral("aiId")).toLongLong()},
        {"thumb_height", height},
        {"thumb_width", width},
        {"webp", compactJson(QJsonObject{{"width", width}, {"height", height}, {"url", url}})},
        {"jcp", compactJson(QJsonObject{{"pStickerType", kPhotoStickerType}})},
    };
}

}
