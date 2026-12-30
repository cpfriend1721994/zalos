#include "core/platform/system_power_monitor.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>

#include <utility>

namespace Zalos::Core::Platform {

SystemPowerMonitor::SystemPowerMonitor(QObject* parent) : QObject(parent) {}

void SystemPowerMonitor::querySessionLocked(std::function<void(bool locked)> done) {
    if (m_lockedForTesting) {
        done(*m_lockedForTesting);
        return;
    }
    const QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        done(false);
        return;
    }
    constexpr int kReplyTimeoutMs = 3000;
    QDBusMessage msg = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.login1"),
                                                      QStringLiteral("/org/freedesktop/login1/session/auto"),
                                                      QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
    msg << QStringLiteral("org.freedesktop.login1.Session") << QStringLiteral("LockedHint");
    auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg, kReplyTimeoutMs), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [done = std::move(done)](QDBusPendingCallWatcher* call) {
        call->deleteLater();
        const QDBusPendingReply<QDBusVariant> reply(*call);
        done(!reply.isError() && reply.value().variant().toBool());
    });
}

void SystemPowerMonitor::start() {
    QDBusConnection::systemBus().connect(QStringLiteral("org.freedesktop.login1"), QStringLiteral("/org/freedesktop/login1"),
                                         QStringLiteral("org.freedesktop.login1.Manager"), QStringLiteral("PrepareForSleep"),
                                         this, SIGNAL(prepareForSleep(bool)));
    QDBusConnection::systemBus().connect(QStringLiteral("org.freedesktop.NetworkManager"), QStringLiteral("/org/freedesktop/NetworkManager"),
                                         QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("PropertiesChanged"),
                                         this, SIGNAL(networkManagerPropertiesChanged(QString,QVariantMap,QStringList)));
}

}
