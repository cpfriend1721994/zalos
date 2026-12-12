#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

namespace Zalos::Core::Network {

inline QString jsonShapeForLog(const QJsonValue& value, int depth = 0) {
    if (depth > 3) return QStringLiteral("...");
    if (value.isObject()) {
        QStringList parts;
        const QJsonObject object = value.toObject();
        for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
            parts << it.key() + QStringLiteral(":") + jsonShapeForLog(it.value(), depth + 1);
        }
        return QStringLiteral("{") + parts.join(QStringLiteral(",")) + QStringLiteral("}");
    }
    if (value.isArray()) return QStringLiteral("array[%1]").arg(value.toArray().size());
    if (value.isString()) return QStringLiteral("str(%1)").arg(value.toString().size());
    if (value.isDouble()) return QString::number(value.toDouble());
    if (value.isBool()) return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    return QStringLiteral("null");
}

inline QString jsonShapeForLog(const QByteArray& json) {
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (doc.isNull()) return QStringLiteral("unparsed(%1 bytes)").arg(json.size());
    return doc.isArray() ? jsonShapeForLog(QJsonValue(doc.array())) : jsonShapeForLog(QJsonValue(doc.object()));
}

}
