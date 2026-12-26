#pragma once

#include <QMetaType>
#include <QString>
#include <QVariantMap>

#include <cmath>

namespace Zalos::Core::Views {

inline bool truthy(const QVariant& value) {
    if (!value.isValid() || value.isNull()) return false;
    switch (value.typeId()) {
    case QMetaType::Bool:
        return value.toBool();
    case QMetaType::QString:
        return !value.toString().isEmpty();
    case QMetaType::Int:
    case QMetaType::UInt:
    case QMetaType::LongLong:
    case QMetaType::ULongLong:
    case QMetaType::Double:
    case QMetaType::Float: {
        const double number = value.toDouble();
        return number != 0.0 && !std::isnan(number);
    }
    default:
        return true;
    }
}

inline QString textOf(const QVariantMap& map, const QString& key) {
    const QVariant value = map.value(key);
    return truthy(value) ? value.toString() : QString();
}

inline bool flagOf(const QVariantMap& map, const QString& key) {
    return truthy(map.value(key));
}

inline double numberOf(const QVariantMap& map, const QString& key) {
    const QVariant value = map.value(key);
    return truthy(value) ? value.toDouble() : 0.0;
}

}
