#include "render_settings.h"

#include "render_profile.h"
#include "vulkan_probe.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QProcess>
#include <QQuickWindow>
#include <QTimer>

namespace Zalos::Core::Platform {

bool RenderSettings::s_vulkanProbeDisabled = false;

RenderSettings::RenderSettings(QObject* parent)
    : QObject(parent),
      m_hardwareAcceleration(RenderGuard::hardwareAccelerationEnabled()),
      m_startupHardwareAcceleration(m_hardwareAcceleration),
      m_accelerationFailed(!m_hardwareAcceleration && !RenderGuard::lastFailure().isEmpty()),
      m_backendChoice(RenderGuard::backendChoice()),
      m_startupBackendChoice(m_backendChoice) {}

void RenderSettings::setHardwareAcceleration(bool value) {
    if (m_hardwareAcceleration == value) return;
    m_hardwareAcceleration = value;
    if (value) m_accelerationFailed = false;
    RenderGuard::setHardwareAccelerationEnabled(value);
    emit changed();
}

void RenderSettings::setBackendChoice(const QString& value) {
    const QString normalized = value == QLatin1String("vulkan") ? value : QStringLiteral("opengl");
    if (m_backendChoice == normalized) return;
    m_backendChoice = normalized;
    RenderGuard::setBackendChoice(normalized);
    emit changed();
}

QString RenderSettings::graphicsMode() const {
    return !m_hardwareAcceleration ? QStringLiteral("off") : m_backendChoice;
}

void RenderSettings::setGraphicsMode(const QString& value) {
    const QString normalized = (value == QLatin1String("opengl") || value == QLatin1String("vulkan"))
                                   ? value
                                   : QStringLiteral("off");
    if (normalized == graphicsMode()) return;
    if (normalized == QLatin1String("off")) {
        m_hardwareAcceleration = false;
        RenderGuard::setHardwareAccelerationEnabled(false);
    } else {
        m_hardwareAcceleration = true;
        m_accelerationFailed = false;
        m_backendChoice = normalized;
        RenderGuard::setHardwareAccelerationEnabled(true);
        RenderGuard::setBackendChoice(normalized);
    }
    emit changed();
}

bool RenderSettings::softwareRenderer() const {
    return QQuickWindow::graphicsApi() == QSGRendererInterface::Software
        || QQuickWindow::sceneGraphBackend().compare(QLatin1String("software"), Qt::CaseInsensitive) == 0
        || qEnvironmentVariable("QT_QUICK_BACKEND").compare(QLatin1String("software"), Qt::CaseInsensitive) == 0;
}

void RenderSettings::disableVulkanProbeForTesting() {
    s_vulkanProbeDisabled = true;
}

void RenderSettings::finishVulkanProbe(int issue) {
    using VulkanProbe::Issue;
    m_vulkanProbeRunning = false;
    const int support = issue == static_cast<int>(Issue::None) ? 1 : -1;
    if (support < 0 && issue != static_cast<int>(Issue::CheckFailed)) setBackendChoice(QStringLiteral("opengl"));
    if (m_vulkanSupport == support && m_vulkanIssue == issue) return;
    m_vulkanSupport = support;
    m_vulkanIssue = issue;
    emit vulkanSupportChanged();
}

void RenderSettings::probeVulkanSupport() {
    using VulkanProbe::Issue;
    if (m_vulkanProbeRunning || m_vulkanSupport > 0) return;
#if !QT_CONFIG(vulkan)
    finishVulkanProbe(static_cast<int>(Issue::NotBuilt));
#else
    if (s_vulkanProbeDisabled) {
        finishVulkanProbe(static_cast<int>(Issue::CheckFailed));
        return;
    }
    const QString platform = QGuiApplication::platformName();
    if (VulkanProbe::cachedVerdict(platform) > 0) {
        finishVulkanProbe(static_cast<int>(Issue::None));
        return;
    }
    m_vulkanProbeRunning = true;
    auto* proc = new QProcess(this);
    proc->setProcessChannelMode(QProcess::MergedChannels);
    auto* timer = new QTimer(proc);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, proc, [proc]() { proc->kill(); });
    connect(proc, &QProcess::finished, this, [this, proc, platform](int code, QProcess::ExitStatus status) {
        const Issue issue = status == QProcess::NormalExit ? VulkanProbe::issueFromExitCode(code) : Issue::CheckFailed;
        VulkanProbe::storeVerdict(platform, issue == Issue::None);
        finishVulkanProbe(static_cast<int>(issue));
        proc->deleteLater();
    });
    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        finishVulkanProbe(static_cast<int>(Issue::CheckFailed));
        proc->deleteLater();
    });
    timer->start(8000);
    proc->start(QCoreApplication::applicationFilePath(), {QStringLiteral("--probe-vulkan"), platform});
#endif
}

}
