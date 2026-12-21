#include "window_frame.h"

#include <QDir>
#include <QFileInfo>
#include <QLibraryInfo>
#include "app_settings.h"

namespace Zalos::Core::Platform::WindowFrame {

namespace {
const QString kCustomFrameKey = QStringLiteral("appearance/customWindowFrame");

bool hasAdwaitaDecorationPlugin() {
    const QString rel = QStringLiteral("/wayland-decoration-client/libadwaita.so");
    const QString envPlugins = qEnvironmentVariable("QT_PLUGIN_PATH");
    if (!envPlugins.isEmpty()) {
        for (const QString& dir : envPlugins.split(QDir::listSeparator(), Qt::SkipEmptyParts)) {
            if (QFileInfo::exists(dir + rel)) return true;
        }
    }
    const QString qtPlugins = QLibraryInfo::path(QLibraryInfo::PluginsPath);
    return !qtPlugins.isEmpty() && QFileInfo::exists(qtPlugins + rel);
}
}

bool isGtkDesktop(const QString& desktopEnv) {
    const QString desktop = desktopEnv.toLower();
    return desktop.contains(QLatin1String("gnome")) || desktop.contains(QLatin1String("ubuntu"))
           || desktop.contains(QLatin1String("unity")) || desktop.contains(QLatin1String("cinnamon"))
           || desktop.contains(QLatin1String("xfce")) || desktop.contains(QLatin1String("mate"))
           || desktop.contains(QLatin1String("budgie")) || desktop.contains(QLatin1String("pantheon"));
}

QByteArray platformFor(const QByteArray& userQpa, bool waylandSession, bool hasX11Display) {
    if (!userQpa.isEmpty()) return userQpa;
    if (waylandSession) return "wayland;xcb";
    if (hasX11Display) return "xcb";
    return {};
}

QByteArray waylandDecorationFor(const QByteArray& userDecoration, bool waylandSession, const QString& desktopEnv,
                                bool hasAdwaitaPlugin, bool customFrame) {
    if (!userDecoration.isEmpty()) return userDecoration;
    if (waylandSession && !customFrame && hasAdwaitaPlugin && isGtkDesktop(desktopEnv)) {
        return "adwaita";
    }
    return {};
}

void applyPlatform() {
    const bool wayland = !qgetenv("WAYLAND_DISPLAY").isEmpty() || qgetenv("XDG_SESSION_TYPE").toLower() == "wayland";
    const QByteArray qpa = platformFor(qgetenv("QT_QPA_PLATFORM"), wayland, !qgetenv("DISPLAY").isEmpty());
    if (!qpa.isEmpty()) qputenv("QT_QPA_PLATFORM", qpa);
    const QByteArray effectiveQpa = qpa.isEmpty() ? qgetenv("QT_QPA_PLATFORM") : qpa;
    const bool usingWayland = wayland && (effectiveQpa.isEmpty() || effectiveQpa.contains("wayland"));
    const QByteArray deco = waylandDecorationFor(qgetenv("QT_WAYLAND_DECORATION"), usingWayland,
                                                 qEnvironmentVariable("XDG_CURRENT_DESKTOP"),
                                                 hasAdwaitaDecorationPlugin(), customFrameEnabled());
    if (!deco.isEmpty() && qEnvironmentVariableIsEmpty("QT_WAYLAND_DECORATION")) {
        qputenv("QT_WAYLAND_DECORATION", deco);
    }
}

bool customFrameEnabled() {
    return Zalos::Core::Platform::AppSettings::readBool(kCustomFrameKey, false);
}

void setCustomFrameEnabled(bool on) {
    Zalos::Core::Platform::AppSettings::writeBool(kCustomFrameKey, on);
}

}
