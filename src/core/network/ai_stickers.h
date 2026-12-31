#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace Zalos::Core::Network::AiStickers {

QVariantList fromList(const QJsonArray& stickers);
qint64 expiryOf(const QJsonValue& expiredTime, qint64 now);

QVariantMap fromPhoto(const QJsonObject& content, const QJsonObject& params, const QJsonObject& properties);
QVariantMap fromRaw(const QJsonObject& raw);

bool isAiSticker(const QVariantMap& sticker);
QJsonObject sendParams(const QVariantMap& sticker);

}
