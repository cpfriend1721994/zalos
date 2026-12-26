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

Autostart::Autostart(Translate translate, QObject* parent) : QObject(parent), m_translate(std::move(translate)) {}

QString Autostart::filePath() {
    const QString snapData = qEnvironmentVariable("SNAP_USER_DATA");
    if (qEnvironmentVariableIsSet("SNAP") && !snapData.isEmpty()) return snapData + "/.config/autostart/zalos.desktop";
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/autostart/zalos.desktop";
}

bool Autostart::enabled() const {
    if (BackgroundPortal::inFlatpak()) return AppSettings::value("settings/flatpakAutostart", false).toBool();
    return QFile::exists(filePath());
}

void Autostart::requestFromPortal(bool value) {
    if (!m_portal) {
        m_portal = new BackgroundPortal(this);
        connect(m_portal, &BackgroundPortal::finished, this, [this](bool ok, bool autostart) {
            const bool wanted = AppSettings::value("settings/flatpakAutostartWanted", false).toBool();
            AppSettings::setValue("settings/flatpakAutostart", ok && autostart);
            if (wanted && !(ok && autostart)) {
                emit notice(ok ? m_translate("Hệ thống chưa cho phép Zalos khởi động cùng máy.", "The system didn't allow Zalos to start at login.")
                               : m_translate("Máy này chưa hỗ trợ cho Zalos khởi động cùng hệ thống.", "Starting Zalos at login isn't available on this computer."));
            }
            emit enabledChanged();
        });
    }
    AppSettings::setValue("settings/flatpakAutostartWanted", value);
    m_portal->requestAutostart(value, m_translate("Mở Zalos khi đăng nhập để nhận tin nhắn", "Open Zalos at login to receive messages"));
}

void Autostart::setEnabled(bool value) {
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
}

}
