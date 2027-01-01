#include "platform/theme_manager.h"
#include "platform/theme_manager_p.h"
#include "platform/theme_system_p.h"
#include "base/app_settings.h"

#include <QColor>
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
#include <QAccessibilityHints>
#endif
#include <QGuiApplication>
#include <QPalette>
#include <QStyleHints>

namespace Zalos::Core::Platform {

namespace ThemeDetail {

bool isKdeSession() {
    return false;
}

QVariant plainPortalValue(const QVariant& raw) {
    return raw;
}

}

using ThemeDetail::pickUiFont;

const QByteArray& ThemeManager::kdeGlobals() {
    m_kdeGlobalsLoaded = true;
    return m_kdeGlobals;
}

void ThemeManager::initSystemThemeDetection() {
    detectGnomeOrPortalTheme();
    detectSystemAccentColor();
    if (auto* hints = QGuiApplication::styleHints()) {
        connect(hints, &QStyleHints::colorSchemeChanged, this, [this](Qt::ColorScheme) {
            detectGnomeOrPortalTheme();
            detectSystemAccentColor();
        });
    }
}

void ThemeManager::watchKdeGlobals() {}

void ThemeManager::detectSystemAccentColor() {
    QColor accent;
    if (qGuiApp) {
        const QColor hl = QGuiApplication::palette().color(QPalette::Highlight);
        if (hl.isValid() && hl != Qt::black && hl != Qt::white) {
            accent = hl;
        }
    }
    if (accent.isValid()) {
        AppSettings::setValue("appearance/cachedAccentColor", accent.name());
        applySystemAccentColor(accent);
    } else if (!m_systemAccentColor.isValid()) {
        applySystemAccentColor(QColor());
    }
}

void ThemeManager::detectKdeTheme() {}

bool ThemeManager::fallbackLocalDarkMode() {
    return false;
}

void ThemeManager::detectGnomeOrPortalTheme() {
    if (!qGuiApp) return;
    if (auto* hints = QGuiApplication::styleHints()) {
        const Qt::ColorScheme scheme = hints->colorScheme();
        if (scheme == Qt::ColorScheme::Dark) {
            applyPortalDarkMode(true);
            return;
        }
        if (scheme == Qt::ColorScheme::Light) {
            applyPortalDarkMode(false);
            return;
        }
    }
    m_systemPalette = QGuiApplication::palette();
    applyPortalDarkMode(paletteIsDark(m_systemPalette));
}

void ThemeManager::watchGtkConfigs() {}

void ThemeManager::detectWindowButtonLayout() {}

void ThemeManager::detectReducedMotion() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
    applyReducedMotion(QGuiApplication::styleHints()->accessibility()->motionPreference() == Qt::MotionPreference::ReducedMotion);
#endif
}

void ThemeManager::detectSystemFont() {
    applyDetectedFont(pickUiFont({}));
}

void ThemeManager::onPortalSettingChanged(const QString&, const QString&) {}

}
