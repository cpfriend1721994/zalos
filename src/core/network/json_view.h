#pragma once

#include <QJsonValue>
#include <QLatin1StringView>

namespace Zalos::Core::Network {

inline bool jsonStringIs(const QJsonValue& value, QLatin1StringView text) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    return value.toStringView() == QAnyStringView(text);
#else
    return value.toString() == text;
#endif
}

}
