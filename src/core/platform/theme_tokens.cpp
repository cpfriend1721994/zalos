#include "theme_tokens.h"

namespace Zalos::Core::Platform {

ThemeTokens::ThemeTokens(QObject* parent) : QObject(parent), m_theme(ThemeManager::s_instance) {
    if (!m_theme) return;
    connect(m_theme, &ThemeManager::themeColorsChanged, this, &ThemeTokens::colorsChanged);
    connect(m_theme, &ThemeManager::uiScaleChanged, this, &ThemeTokens::scaleChanged);
    connect(m_theme, &ThemeManager::systemFontFamilyChanged, this, &ThemeTokens::fontFamilyChanged);
    connect(m_theme, &ThemeManager::reducedMotionChanged, this, &ThemeTokens::motionChanged);
}

QString ThemeTokens::fontFamily() const {
    if (!m_theme) return {};
    const QString system = m_theme->systemFontFamily();
    return system.isEmpty() ? m_theme->appFontFamily() : system;
}

QString ThemeTokens::linkStyle() const {
    const QString color = m_theme ? m_theme->uiLinkColorHex() : QString();
    return QStringLiteral("<style>a{color:%1;text-decoration:none}</style>").arg(color);
}

}
