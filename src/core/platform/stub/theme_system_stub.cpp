#include "platform/theme_manager.h"
#include "platform/theme_manager_p.h"
#include "base/app_settings.h"

#include <QColor>
#include <QGuiApplication>
#include <QPalette>
#include <QStyleHints>

#include <cmath>

namespace Zalos::Core::Platform {

namespace ThemeDetail {

bool isKdeSession() {
    return false;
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

void ThemeManager::applySystemAccentColor(const QColor& detectedAccent) {
    QColor next = detectedAccent;
    if (!next.isValid()) {
        QColor highlight = m_systemPalette.color(QPalette::Highlight);
        if (highlight.isValid() && highlight != Qt::black && highlight != Qt::white) {
            next = highlight;
        }
    }
    if (!next.isValid() || next == m_systemAccentColor) return;
    m_systemAccentColor = next;
    emit systemAccentColorChanged(m_systemAccentColor);
    if (m_themeMode == 2) {
        notifyThemeColorsChanged();
    }
}

bool ThemeManager::portalColorSchemeFromVariant(const QVariant& raw, bool* known) {
    if (known) *known = false;
    if (raw.typeId() == QMetaType::QString) {
        const QString s = raw.toString().trimmed();
        if (s.isEmpty()) return false;
        if (s.contains(QLatin1String("dark"), Qt::CaseInsensitive)) {
            if (known) *known = true;
            return true;
        }
        if (s.compare(QLatin1String("default"), Qt::CaseInsensitive) == 0
            || s.contains(QLatin1String("light"), Qt::CaseInsensitive)) {
            if (known) *known = true;
            return false;
        }
        return false;
    }
    bool ok = false;
    const uint value = raw.toUInt(&ok);
    if (!ok) return false;
    if (value == 1) {
        if (known) *known = true;
        return true;
    }
    if (value == 2) {
        if (known) *known = true;
        return false;
    }
    return false;
}

QColor ThemeManager::portalAccentFromVariant(const QVariant& raw) {
    auto colorFromRgb = [](double r, double g, double b) -> QColor {
        if (!std::isfinite(r) || !std::isfinite(g) || !std::isfinite(b)) return QColor();
        if (r < 0.0 || r > 1.0 || g < 0.0 || g > 1.0 || b < 0.0 || b > 1.0) return QColor();
        return QColor::fromRgbF(r, g, b);
    };
    if (raw.typeId() == QMetaType::QVariantList) {
        const QVariantList list = raw.toList();
        if (list.size() < 3) return QColor();
        bool okR = false, okG = false, okB = false;
        const double r = list.at(0).toDouble(&okR);
        const double g = list.at(1).toDouble(&okG);
        const double b = list.at(2).toDouble(&okB);
        if (!okR || !okG || !okB) return QColor();
        return colorFromRgb(r, g, b);
    }
    return QColor();
}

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

void ThemeManager::detectSystemFont() {
    applyDetectedFont(pickUiFont({}));
}

void ThemeManager::onPortalSettingChanged(const QString&, const QString&) {}

}
