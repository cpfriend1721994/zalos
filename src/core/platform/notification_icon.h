#pragma once

#include <QString>

#include <functional>

class QObject;

namespace Zalos::Core::Platform {

class NotificationIcon {
public:
    static QString resolve(const QString& avatarUrl, const QString& cacheDir);
    static void resolveAsync(const QString& avatarUrl, QObject* context, const std::function<void(const QString&)>& done);
};

}
