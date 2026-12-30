#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <functional>
#include <optional>

namespace Zalos::Core::Platform {

class SystemPowerMonitor : public QObject {
    Q_OBJECT

public:
    explicit SystemPowerMonitor(QObject* parent = nullptr);
    ~SystemPowerMonitor() override = default;

    void start();
    void querySessionLocked(std::function<void(bool locked)> done);

    void setSessionLockedForTesting(std::optional<bool> locked) { m_lockedForTesting = locked; }

signals:
    void prepareForSleep(bool goingToSleep);
    void networkManagerPropertiesChanged(const QString& interface, const QVariantMap& changed,
                                         const QStringList& invalidated);

private:
    std::optional<bool> m_lockedForTesting;
};

}
