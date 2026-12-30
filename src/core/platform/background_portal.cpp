#include "background_portal.h"

#include <QFile>

namespace Zalos::Core::Platform {

BackgroundPortal::BackgroundPortal(QObject* parent) : QObject(parent) {}

bool BackgroundPortal::inFlatpak() {
    if (s_flatpakOverride >= 0) return s_flatpakOverride != 0;
    return QFile::exists(QStringLiteral("/.flatpak-info"));
}

}
