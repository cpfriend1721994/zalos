#include "window_frame.h"

#include <QSettings>

namespace Zalos::Core::Platform::WindowFrame {

namespace {
const QString kCustomFrameKey = QStringLiteral("appearance/customWindowFrame");
}

QByteArray platformFor(const QByteArray& userQpa, bool waylandSession, bool hasX11Display) {
    if (!userQpa.isEmpty()) return userQpa;
    if (waylandSession) return "wayland;xcb";
    if (hasX11Display) return "xcb";
    return {};
}

void applyPlatform() {
    const bool wayland = !qgetenv("WAYLAND_DISPLAY").isEmpty() || qgetenv("XDG_SESSION_TYPE").toLower() == "wayland";
    const QByteArray qpa = platformFor(qgetenv("QT_QPA_PLATFORM"), wayland, !qgetenv("DISPLAY").isEmpty());
    if (!qpa.isEmpty()) qputenv("QT_QPA_PLATFORM", qpa);
}

bool customFrameEnabled() {
    return QSettings().value(kCustomFrameKey, false).toBool();
}

void setCustomFrameEnabled(bool on) {
    QSettings().setValue(kCustomFrameKey, on);
}

}
