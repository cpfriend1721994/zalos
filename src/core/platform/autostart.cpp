#include "autostart.h"

#include "base/app_settings.h"
#include "background_portal.h"
#include "desktop_entry.h"
#include "fs/file_utils.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

#include <utility>

namespace Zalos::Core::Platform {

namespace {
const QString kBackgroundAskedKey = QStringLiteral("settings/flatpakBackgroundAsked");
}

Autostart::Autostart(Translate translate, QObject* parent) : QObject(parent), m_translate(std::move(translate)) {}

QString Autostart::filePath() {
    const QString snapData = qEnvironmentVariable("SNAP_USER_DATA");
    if (qEnvironmentVariableIsSet("SNAP") && !snapData.isEmpty()) return snapData + "/.config/autostart/zalos.desktop";
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/autostart/zalos.desktop";
}

bool Autostart::enabled() const {
#ifdef ZALOS_PLATFORM_LINUX
    if (BackgroundPortal::inFlatpak()) return AppSettings::value("settings/flatpakAutostart", false).toBool();
    return QFile::exists(filePath());
#else
    return false;
#endif
}

void Autostart::askPortal(Ask ask, bool autostart, const QString& reason) {
    if (m_portal) {
        m_portal->disconnect(this);
        m_portal->cancel();
        m_portal->deleteLater();
    }
    auto* portal = new BackgroundPortal(this);
    m_portal = portal;
    connect(portal, &BackgroundPortal::finished, this, [this, portal, ask](BackgroundPortal::Result result, bool started) {
        portal->deleteLater();
        m_portal = nullptr;
        if (result != BackgroundPortal::Result::Failed) AppSettings::setValue(kBackgroundAskedKey, true);
        if (ask != Ask::Autostart) return;
        const bool wanted = AppSettings::value("settings/flatpakAutostartWanted", false).toBool();
        AppSettings::setValue("settings/flatpakAutostart", started);
        if (wanted && !started) {
            emit notice(result == BackgroundPortal::Result::Failed
                            ? m_translate("Máy này chưa hỗ trợ cho Zalos khởi động cùng hệ thống.", "Starting Zalos at login isn't available on this computer.")
                            : m_translate("Hệ thống chưa cho phép Zalos khởi động cùng máy.", "The system didn't allow Zalos to start at login."));
        }
        emit enabledChanged();
    });
    if (m_portalSender) m_portalSender(portal, autostart, reason);
    else portal->send(autostart, reason);
}

void Autostart::requestFromPortal(bool value) {
    AppSettings::setValue("settings/flatpakAutostartWanted", value);
    askPortal(Ask::Autostart, value, m_translate("Mở Zalos khi đăng nhập để nhận tin nhắn", "Open Zalos at login to receive messages"));
}

void Autostart::noteHiddenToTray() {
    if (m_backgroundTried || m_portal || !BackgroundPortal::inFlatpak()) return;
    const bool autostart = enabled();
    if (autostart || AppSettings::value(kBackgroundAskedKey, false).toBool()) return;
    m_backgroundTried = true;
    askPortal(Ask::Background, autostart,
              m_translate("Giữ Zalos chạy ngầm để nhận tin nhắn và cuộc gọi",
                          "Keep Zalos running in the background to receive messages and calls"));
}

void Autostart::setEnabled(bool value) {
#ifdef ZALOS_PLATFORM_LINUX
    if (BackgroundPortal::inFlatpak()) {
        requestFromPortal(value);
        return;
    }
    const QString path = filePath();
    if (value == QFile::exists(path)) return;
    if (!value) {
        QFile::remove(path);
    } else {
        const QString exe = qEnvironmentVariableIsSet("SNAP")
                                ? qEnvironmentVariable("SNAP_NAME", QStringLiteral("zalos"))
                                : (Fs::FileUtils::trustedAppImagePath().isEmpty() ? QCoreApplication::applicationFilePath() : Fs::FileUtils::trustedAppImagePath());
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            emit notice(m_translate("Không tạo được mục khởi động cùng hệ thống.", "Couldn't create the autostart entry."));
            return;
        }
        file.write(QStringLiteral("[Desktop Entry]\nType=Application\nName=Zalos\nComment=Zalo cho Linux\n"
                                  "Exec=%1 --autostart\nIcon=zalos\nTerminal=false\nStartupNotify=false\n"
                                  "X-GNOME-Autostart-enabled=true\n").arg(desktopEntryExecQuote(exe)).toUtf8());
    }
    emit enabledChanged();
#else
    Q_UNUSED(value);
    emit notice(m_translate("Máy này chưa hỗ trợ cho Zalos khởi động cùng hệ thống.", "Starting Zalos at login isn't available on this computer."));
#endif
}

}
