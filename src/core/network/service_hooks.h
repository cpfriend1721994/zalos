#pragma once

#include <QString>

#include <functional>

namespace Zalos::Core::Network {

class ZaloSession;

struct ServiceHooks {
    std::function<ZaloSession*()> session;
    std::function<void(const QString&)> notice;
    std::function<QString(const QString&, int)> friendlyError;
    std::function<QString(const QString&, const QString&)> tr;
};

}
