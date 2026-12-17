#pragma once

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLatin1StringView>
#include <QString>
#include <QVariant>

namespace Zalos::Core::Network {

inline bool jsonStringIs(const QJsonValue& value, QLatin1StringView text) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    return value.toStringView() == QAnyStringView(text);
#else
    return value.toString() == text;
#endif
}


inline QString compactJson(const QJsonObject& obj) {
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

inline QString compactJsonArray(const QJsonArray& arr) {
    return QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

inline QString jsonIdText(const QJsonValue& value) {
    if (value.isString()) return value.toString();
    if (!value.isDouble()) return {};
    const double number = value.toDouble();
    if (number >= -9.2e18 && number <= 9.2e18) return QString::number(value.toInteger(qint64(number)));
    return QString::number(number, 'f', 0);
}

inline QJsonObject jsonObjectOf(const QJsonValue& value) {
    return value.isString() ? QJsonDocument::fromJson(value.toString().toUtf8()).object() : value.toObject();
}

inline QJsonValue parseMaybeJsonString(const QJsonValue& value) {
    if (!value.isString()) return value;
    const QJsonDocument doc = QJsonDocument::fromJson(value.toString().toUtf8());
    if (doc.isObject()) return doc.object();
    if (doc.isArray()) return doc.array();
    return value;
}

namespace Detail {

inline QString idOf(const QJsonValue& v) {
    return v.isDouble() ? jsonIdText(v) : v.toVariant().toString();
}

}

}
