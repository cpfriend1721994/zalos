#include "core/platform/system_power_monitor.h"

namespace Zalos::Core::Platform {

SystemPowerMonitor::SystemPowerMonitor(QObject* parent) : QObject(parent) {}

void SystemPowerMonitor::start() {}

void SystemPowerMonitor::querySessionLocked(std::function<void(bool locked)> done) {
    done(m_lockedForTesting.value_or(false));
}

}
