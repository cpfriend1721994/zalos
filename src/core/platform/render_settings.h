#pragma once

#include <QtQml/qqmlregistration.h>

#include <QObject>
#include <QString>

namespace Zalos::Core::Platform {

class RenderSettings : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool hardwareAcceleration READ hardwareAcceleration WRITE setHardwareAcceleration NOTIFY changed FINAL)
    Q_PROPERTY(bool restartRequired READ restartRequired NOTIFY changed FINAL)
    Q_PROPERTY(bool accelerationFailed READ accelerationFailed NOTIFY changed FINAL)
    Q_PROPERTY(QString backendChoice READ backendChoice WRITE setBackendChoice NOTIFY changed FINAL)
    Q_PROPERTY(QString graphicsMode READ graphicsMode WRITE setGraphicsMode NOTIFY changed FINAL)
    Q_PROPERTY(int vulkanSupport READ vulkanSupport NOTIFY vulkanSupportChanged FINAL)
    Q_PROPERTY(int vulkanIssue READ vulkanIssue NOTIFY vulkanSupportChanged FINAL)
    Q_PROPERTY(bool softwareRenderer READ softwareRenderer CONSTANT FINAL)

public:
    explicit RenderSettings(QObject* parent = nullptr);

    bool hardwareAcceleration() const { return m_hardwareAcceleration; }
    void setHardwareAcceleration(bool value);
    bool restartRequired() const {
        return graphicsMode() != startupGraphicsMode();
    }
    bool accelerationFailed() const { return m_accelerationFailed; }
    QString backendChoice() const { return m_backendChoice; }
    void setBackendChoice(const QString& value);
    QString graphicsMode() const;
    void setGraphicsMode(const QString& value);
    int vulkanSupport() const { return m_vulkanSupport; }
    int vulkanIssue() const { return m_vulkanIssue; }
    bool softwareRenderer() const;
    Q_INVOKABLE void probeVulkanSupport();

    static void disableVulkanProbeForTesting();
    void finishVulkanProbeForTesting(int issue) { finishVulkanProbe(issue); }

signals:
    void changed();
    void vulkanSupportChanged();

private:
    QString startupGraphicsMode() const { return !m_startupHardwareAcceleration ? QStringLiteral("off") : m_startupBackendChoice; }
    void finishVulkanProbe(int issue);

    bool m_hardwareAcceleration{false};
    bool m_startupHardwareAcceleration{false};
    bool m_accelerationFailed{false};
    QString m_backendChoice;
    QString m_startupBackendChoice;
    int m_vulkanSupport{0};
    int m_vulkanIssue{0};
    bool m_vulkanProbeRunning{false};
    static bool s_vulkanProbeDisabled;
};

}
