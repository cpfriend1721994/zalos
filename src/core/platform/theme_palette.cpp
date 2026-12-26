#include "theme_manager.h"
#include "theme_manager_p.h"

#include <QGuiApplication>
#include <QPalette>
#include <algorithm>
#include <cmath>

namespace Zalos::Core::Platform {

namespace {

constexpr ZaloPalette kLightStandard{
    .accent = 0xFF0068FF, .accentHover = 0xFF0045AD, .accentTonal = 0xFFE5F1FF, .accentTonalText = 0xFF0045AD,
    .rail = 0xFF005AE0, .chat = 0xFFD6D9DE, .surface = 0xFFF8F9FB, .elevatedSurface = 0xFFFFFFFF, .card = 0xFFFFFFFF,
    .text = 0xFF081B3A, .secondaryText = 0xFF4A5569, .border = 0x1A000000, .bubbleMine = 0xFFF2F7FF,
    .bubbleTheir = 0xFFFFFFFF, .hover = 0x0F000000, .selected = 0xFFD6E8FF, .pinned = 0xFFE2E5E9,
    .inputFill = 0xFFE1E6EC, .inputFillHover = 0xFFD8DFE7, .controlFill = 0xFFF1F3F6, .controlFillHover = 0xFFE6E9EF,
    .controlBorder = 0x2E000000, .mediaPlaceholder = 0xFFC9CCD3, .divider = 0x18000000, .placeholder = 0xFF515E72,
    .icon = 0xFF5A6981, .link = 0xFF005AE0, .focusRing = 0xFF0068FF, .railHover = 0x26000000, .railSelected = 0x40000000,
    .timestamp = 0x80000000, .uiAccent = 0xFF0068FF, .activeness = 0xFF0068FF, .uiLink = 0xFF0068FF,
    .reactionSurface = 0xFFFFFFFF, .inactiveSubtle = 0xFF7D8690, .inactiveDisabled = 0xFFDBDBDB, .activeDisabled = 0xFFADD1FF,
    .dropOverlay = 0xFFF0F7FF, .badge = 0xFFC31818, .success = 0xFF2B9A52, .errorBackground = 0xFFFBE4E4,
    .warningBackground = 0xFFFFF7E0
};

constexpr ZaloPalette kLightSoft{
    .accent = 0xFF0A64E8, .accentHover = 0xFF0047B0, .accentTonal = 0xFFE1EAF7, .accentTonalText = 0xFF0B4AA6,
    .rail = 0xFF1E5CC0, .chat = 0xFFE8E1D5, .surface = 0xFFFFFDF9, .elevatedSurface = 0xFFFDFCF9, .card = 0xFFF7F3EC,
    .text = 0xFF2A2621, .secondaryText = 0xFF665E53, .border = 0x1A3A2A10, .bubbleMine = 0xFFEAF2FE,
    .bubbleTheir = 0xFFFBF9F5, .hover = 0x0F3A2A10, .selected = 0xFFDDE8F6, .pinned = 0xFFEDE8DF,
    .inputFill = 0xFFE5DDD0, .inputFillHover = 0xFFDCD3C4, .controlFill = 0xFFECE5DA, .controlFillHover = 0xFFE1D9CC,
    .controlBorder = 0x2E3A2A10, .mediaPlaceholder = 0xFFDFD7C8, .divider = 0x183A2A10, .placeholder = 0xFF5E564C,
    .icon = 0xFF6A6257, .link = 0xFF0B4AA6, .focusRing = 0xFF0A64E8, .railHover = 0x26000000, .railSelected = 0x40000000,
    .timestamp = 0x80000000, .uiAccent = 0xFF0A64E8, .activeness = 0xFF0A64E8, .uiLink = 0xFF0A5AD0,
    .reactionSurface = 0xFFFBF9F5, .inactiveSubtle = 0xFF827A6E, .inactiveDisabled = 0xFFDCD5C9, .activeDisabled = 0xFFB2CBEF,
    .dropOverlay = 0xFFEEF2F8, .badge = 0xFFB8261C, .success = 0xFF3A9E5A, .errorBackground = 0xFFF7E2DA,
    .warningBackground = 0xFFFAF0D8
};

constexpr ZaloPalette kLightHighContrast{
    .accent = 0xFF0050C8, .accentHover = 0xFF003A94, .accentTonal = 0xFFD6E6FF, .accentTonalText = 0xFF002A6B,
    .rail = 0xFF003C99, .chat = 0xFFD6D9DE, .surface = 0xFFF8F9FB, .elevatedSurface = 0xFFFFFFFF, .card = 0xFFFFFFFF,
    .text = 0xFF000000, .secondaryText = 0xFF202C39, .border = 0x73000000, .bubbleMine = 0xFFE8F1FF,
    .bubbleTheir = 0xFFFFFFFF, .hover = 0xFFE2E5EA, .selected = 0xFFD6E6FF, .pinned = 0xFFDDE0E4,
    .inputFill = 0xFFD6D9DE, .inputFillHover = 0xFFCACED4, .controlFill = 0xFFEEF0F3, .controlFillHover = 0xFFE2E5EA,
    .controlBorder = 0x99000000, .mediaPlaceholder = 0xFFC3C8D0, .divider = 0x59000000, .placeholder = 0xFF303B48,
    .icon = 0xFF1F2A37, .link = 0xFF002F97, .focusRing = 0xFF0050C8, .railHover = 0x40000000, .railSelected = 0x66000000,
    .timestamp = 0x80000000, .uiAccent = 0xFF0050C8, .activeness = 0xFF002AA2, .uiLink = 0xFF002F97,
    .reactionSurface = 0xFFFFFFFF, .inactiveSubtle = 0xFF444D59, .inactiveDisabled = 0xFFC2C7CE, .activeDisabled = 0xFF8FB2E8,
    .dropOverlay = 0xFFE0ECFF, .badge = 0xFFA80F0F, .success = 0xFF1E7A3D, .errorBackground = 0xFFF9D4D4,
    .warningBackground = 0xFFFCEDC2
};

constexpr ZaloPalette kLightAtmosphere{
    .accent = 0xFF0068FF, .accentHover = 0xFF0045AD, .accentTonal = 0xFFE5F1FF, .accentTonalText = 0xFF0045AD,
    .rail = 0xFF005AE0, .chat = 0xFFE0E6EE, .surface = 0xFFF8F9FB, .elevatedSurface = 0xFFFFFFFF, .card = 0xFFFFFFFF,
    .text = 0xFF081B3A, .secondaryText = 0xFF4F5D72, .border = 0x1A000000, .bubbleMine = 0xFFE5F1FF,
    .bubbleTheir = 0xFFFFFFFF, .hover = 0x0F000000, .selected = 0xFFD9E9FF, .pinned = 0xFFE3E6EA,
    .inputFill = 0xFFE1E6EE, .inputFillHover = 0xFFD5DCE7, .controlFill = 0xFFEAEEF4, .controlFillHover = 0xFFDFE5EE,
    .controlBorder = 0x2E000000, .mediaPlaceholder = 0xFFD2DAE5, .divider = 0x18000000, .placeholder = 0xFF4F5D72,
    .icon = 0xFF536278, .link = 0xFF005AE0, .focusRing = 0xFF0068FF, .railHover = 0x26000000, .railSelected = 0x40000000,
    .timestamp = 0x80000000, .uiAccent = 0xFF0068FF, .activeness = 0xFF0068FF, .uiLink = 0xFF0068FF,
    .reactionSurface = 0xFFFFFFFF, .inactiveSubtle = 0xFF737D8A, .inactiveDisabled = 0xFFDBDBDB, .activeDisabled = 0xFFADD1FF,
    .dropOverlay = 0xFFF0F7FF, .badge = 0xFFC31818, .success = 0xFF2B9A52, .errorBackground = 0xFFFBE4E4,
    .warningBackground = 0xFFFFF7E0
};

QColor tintLightBase(QRgb baseRgba, const QColor& accent, double ratio) {
    const QColor base = QColor::fromRgba(baseRgba);
    if (!accent.isValid()) return base;
    return QColor::fromRgbF(
        base.redF() * (1.0 - ratio) + accent.redF() * ratio,
        base.greenF() * (1.0 - ratio) + accent.greenF() * ratio,
        base.blueF() * (1.0 - ratio) + accent.blueF() * ratio,
        1.0);
}

constexpr ZaloPalette kDarkStandard{
    .accent = 0xFF005AE0, .accentHover = 0xFF3384FF, .accentTonal = 0xFF00378A, .accentTonalText = 0xFF8FBFFF,
    .rail = 0xFF111317, .chat = 0xFF0E1115, .surface = 0xFF1F252C, .elevatedSurface = 0xFF2C323C, .card = 0xFF272D36,
    .text = 0xFFDFE2E7, .secondaryText = 0xFF9FACBC, .border = 0x1AFFFFFF, .bubbleMine = 0xFF1F344D,
    .bubbleTheir = 0xFF272D36, .hover = 0x14FFFFFF, .selected = 0xFF1F344D, .pinned = 0xFF1A1F25,
    .inputFill = 0xFF0E1115, .inputFillHover = 0xFF1E232A, .controlFill = 0xFF1A1E24, .controlFillHover = 0xFF2C323C,
    .controlBorder = 0x1AFFFFFF, .mediaPlaceholder = 0xFF242931, .divider = 0x1AFFFFFF, .placeholder = 0xFF909DAD,
    .icon = 0xFF9FACBC, .link = 0xFF66A6FF, .focusRing = 0xFF3384FF, .railHover = 0x1AFFFFFF, .railSelected = 0x0DFFFFFF,
    .timestamp = 0x0DFFFFFF, .uiAccent = 0xFF0068FF, .activeness = 0xFF66A6FF, .uiLink = 0xFF66A6FF,
    .reactionSurface = 0xFF272D36, .inactiveSubtle = 0xFF6F7883, .inactiveDisabled = 0xFF333333, .activeDisabled = 0xFF00378A,
    .dropOverlay = 0xFF001029, .badge = 0xFFD63636, .success = 0xFF6ACD8B, .errorBackground = 0xFF3D1515,
    .warningBackground = 0xFF3A2F0A
};

constexpr ZaloPalette kDarkBlack{
    .accent = 0xFF005AE0, .accentHover = 0xFF3384FF, .accentTonal = 0xFF002C6E, .accentTonalText = 0xFF8FBFFF,
    .rail = 0xFF000000, .chat = 0xFF000000, .surface = 0xFF0E1014, .elevatedSurface = 0xFF1C2027, .card = 0xFF1A1E25,
    .text = 0xFFE4E6EB, .secondaryText = 0xFF9AA4B1, .border = 0x1FFFFFFF, .bubbleMine = 0xFF10294A,
    .bubbleTheir = 0xFF1A1E25, .hover = 0x14FFFFFF, .selected = 0xFF10294A, .pinned = 0xFF171A1F,
    .inputFill = 0xFF000000, .inputFillHover = 0xFF1C2027, .controlFill = 0xFF050607, .controlFillHover = 0xFF1C2027,
    .controlBorder = 0x1FFFFFFF, .mediaPlaceholder = 0xFF13161B, .divider = 0x1AFFFFFF, .placeholder = 0xFF8D97A5,
    .icon = 0xFF9AA4B1, .link = 0xFF66A6FF, .focusRing = 0xFF3384FF, .railHover = 0x1AFFFFFF, .railSelected = 0x0DFFFFFF,
    .timestamp = 0x14FFFFFF, .uiAccent = 0xFF0068FF, .activeness = 0xFF66A6FF, .uiLink = 0xFF66A6FF,
    .reactionSurface = 0xFF1A1E25, .inactiveSubtle = 0xFF6B7480, .inactiveDisabled = 0xFF2A2D31, .activeDisabled = 0xFF00306F,
    .dropOverlay = 0xFF000C20, .badge = 0xFFD63636, .success = 0xFF6ACD8B, .errorBackground = 0xFF2E0D0D,
    .warningBackground = 0xFF2B2306
};

constexpr ZaloPalette kDarkHighContrast{
    .accent = 0xFF0A5FE8, .accentHover = 0xFF3D85FF, .accentTonal = 0xFF0B3A80, .accentTonalText = 0xFFCFE2FF,
    .rail = 0xFF0A0B0D, .chat = 0xFF0A0C0F, .surface = 0xFF262A2F, .elevatedSurface = 0xFF3A4048, .card = 0xFF343940,
    .text = 0xFFFFFFFF, .secondaryText = 0xFFE2E9F2, .border = 0x59FFFFFF, .bubbleMine = 0xFF173A66,
    .bubbleTheir = 0xFF2D3339, .hover = 0x1AFFFFFF, .selected = 0xFF173A66, .pinned = 0xFF313439,
    .inputFill = 0xFF0A0C0F, .inputFillHover = 0xFF2D333B, .controlFill = 0xFF191C21, .controlFillHover = 0xFF2D333B,
    .controlBorder = 0x80FFFFFF, .mediaPlaceholder = 0xFF2A2F35, .divider = 0x40FFFFFF, .placeholder = 0xFFD9E3EF,
    .icon = 0xFFE3E9F1, .link = 0xFFBCE8FF, .focusRing = 0xFF3D85FF, .railHover = 0x26FFFFFF, .railSelected = 0x1AFFFFFF,
    .timestamp = 0x1AFFFFFF, .uiAccent = 0xFF2F7BFF, .activeness = 0xFFBCE8FF, .uiLink = 0xFFBCE8FF,
    .reactionSurface = 0xFF2D3339, .inactiveSubtle = 0xFFBAC6D3, .inactiveDisabled = 0xFF3D434A, .activeDisabled = 0xFF0B3A80,
    .dropOverlay = 0xFF04193D, .badge = 0xFFC92A2A, .success = 0xFF7DDB9C, .errorBackground = 0xFF4A1717,
    .warningBackground = 0xFF47390C
};

constexpr ZaloPalette kDarkMidnight{
    .accent = 0xFF2A6FE8, .accentHover = 0xFF5294FF, .accentTonal = 0xFF18365A, .accentTonalText = 0xFF9AC5FF,
    .rail = 0xFF0B121B, .chat = 0xFF0B1420, .surface = 0xFF1B2736, .elevatedSurface = 0xFF263340, .card = 0xFF233244,
    .text = 0xFFF5F7FA, .secondaryText = 0xFFA0AFC1, .border = 0x1AFFFFFF, .bubbleMine = 0xFF21405E,
    .bubbleTheir = 0xFF233244, .hover = 0x14FFFFFF, .selected = 0xFF21405E, .pinned = 0xFF172230,
    .inputFill = 0xFF0B1420, .inputFillHover = 0xFF131D2B, .controlFill = 0xFF161F29, .controlFillHover = 0xFF283644,
    .controlBorder = 0x1FFFFFFF, .mediaPlaceholder = 0xFF202B36, .divider = 0x1AFFFFFF, .placeholder = 0xFF8FA1B4,
    .icon = 0xFFA0AFC1, .link = 0xFF6BB1FF, .focusRing = 0xFF5294FF, .railHover = 0x1AFFFFFF, .railSelected = 0x14FFFFFF,
    .timestamp = 0x14FFFFFF, .uiAccent = 0xFF2F7BFF, .activeness = 0xFF6BB1FF, .uiLink = 0xFF6BB1FF,
    .reactionSurface = 0xFF233244, .inactiveSubtle = 0xFF6C7D90, .inactiveDisabled = 0xFF2A3644, .activeDisabled = 0xFF18365A,
    .dropOverlay = 0xFF0B1C33, .badge = 0xFFD63636, .success = 0xFF6ACD8B, .errorBackground = 0xFF3D1820,
    .warningBackground = 0xFF3A2F12
};

}

namespace ThemeDetail {

QColor accentPresetBaseColor(const QString& preset) {
    if (preset == QLatin1String("sky")) return QColor(QStringLiteral("#0284C7"));
    if (preset == QLatin1String("indigo")) return QColor(QStringLiteral("#4F46E5"));
    if (preset == QLatin1String("teal")) return QColor(QStringLiteral("#0D9488"));
    if (preset == QLatin1String("emerald")) return QColor(QStringLiteral("#059669"));
    if (preset == QLatin1String("amber")) return QColor(QStringLiteral("#D97706"));
    if (preset == QLatin1String("orange")) return QColor(QStringLiteral("#EA580C"));
    if (preset == QLatin1String("rose")) return QColor(QStringLiteral("#E11D48"));
    if (preset == QLatin1String("pink")) return QColor(QStringLiteral("#DB2777"));
    if (preset == QLatin1String("violet")) return QColor(QStringLiteral("#7C3AED"));
    if (preset == QLatin1String("brown")) return QColor(QStringLiteral("#8B5E3C"));
    if (preset == QLatin1String("gray")) return QColor(QStringLiteral("#6B7280"));
    return QColor(QStringLiteral("#0068FF"));
}

const ZaloPalette* paletteFor(int mode, int variant) {
    static constexpr const ZaloPalette* light[] = {&kLightStandard, &kLightSoft, &kLightHighContrast, &kLightAtmosphere};
    static constexpr const ZaloPalette* dark[] = {&kDarkStandard, &kDarkBlack, &kDarkHighContrast, &kDarkMidnight};
    if (mode == ThemeManager::ZaloLight) return light[ThemeManager::normalizeLightVariant(variant)];
    if (mode == ThemeManager::ZaloDark) return dark[ThemeManager::normalizeDarkVariant(variant)];
    return nullptr;
}

}

using ThemeDetail::accentPresetBaseColor;
using ThemeDetail::paletteFor;

namespace {

double srgbToLinear(double c) {
    return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

double linearToSrgb(double c) {
    c = std::clamp(c, 0.0, 1.0);
    return c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1.0 / 2.4) - 0.055;
}

double relativeLuminance(const QColor& c) {
    return 0.2126 * srgbToLinear(c.redF()) + 0.7152 * srgbToLinear(c.greenF()) + 0.0722 * srgbToLinear(c.blueF());
}

QColor compositeOver(const QColor& fg, const QColor& bg) {
    if (fg.alpha() >= 255) return fg;
    const double a = fg.alphaF();
    return QColor::fromRgbF(
        fg.redF() * a + bg.redF() * (1.0 - a),
        fg.greenF() * a + bg.greenF() * (1.0 - a),
        fg.blueF() * a + bg.blueF() * (1.0 - a),
        1.0);
}

struct OklabColor {
    double L{0.0};
    double a{0.0};
    double b{0.0};
};

OklabColor rgbToOklab(const QColor& c) {
    const double r = srgbToLinear(c.redF());
    const double g = srgbToLinear(c.greenF());
    const double b = srgbToLinear(c.blueF());
    const double l = 0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b;
    const double m = 0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b;
    const double s = 0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b;
    const double l_ = std::cbrt(std::max(0.0, l));
    const double m_ = std::cbrt(std::max(0.0, m));
    const double s_ = std::cbrt(std::max(0.0, s));
    return {
        0.2104542553 * l_ + 0.7936177850 * m_ - 0.0040720468 * s_,
        1.9779984951 * l_ - 2.4285922050 * m_ + 0.4505937099 * s_,
        0.0259040371 * l_ + 0.7827717662 * m_ - 0.8086757660 * s_
    };
}

bool oklabToLinearRgb(double L, double a, double b, double* outR, double* outG, double* outB) {
    const double l_ = L + 0.3963377774 * a + 0.2158037573 * b;
    const double m_ = L - 0.1055613458 * a - 0.0638541728 * b;
    const double s_ = L - 0.0894841775 * a - 1.2914855480 * b;
    const double l = l_ * l_ * l_;
    const double m = m_ * m_ * m_;
    const double s = s_ * s_ * s_;
    *outR = 4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s;
    *outG = -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s;
    *outB = -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s;
    return *outR >= -1e-6 && *outR <= 1.0 + 1e-6
           && *outG >= -1e-6 && *outG <= 1.0 + 1.0e-6
           && *outB >= -1e-6 && *outB <= 1.0 + 1e-6;
}

}

void ThemeManager::syncColorMemo() const {
    if (m_colorMemo.themeMode == m_themeMode && m_colorMemo.lightVariant == m_lightVariant
        && m_colorMemo.darkVariant == m_darkVariant && m_colorMemo.dark == m_isDarkMode && m_colorMemo.gtk == m_isGtkEnv
        && m_colorMemo.explicitPalette == m_hasExplicitSystemPalette && m_colorMemo.systemAccent == m_systemAccentColor
        && m_colorMemo.customAccent == m_customAccent && m_colorMemo.accentPreset == m_accentPreset
        && m_colorMemo.systemPalette.isCopyOf(m_systemPalette)) {
        return;
    }
    m_colorMemo = {m_themeMode, m_lightVariant, m_darkVariant, m_isDarkMode, m_isGtkEnv, m_hasExplicitSystemPalette,
                   m_systemAccentColor, m_customAccent, m_accentPreset, m_systemPalette, {}};
}

QColor ThemeManager::memoColor(ColorToken token, QColor (ThemeManager::*compute)() const) const {
    syncColorMemo();
    QColor& slot = m_colorMemo.colors[size_t(token)];
    if (!slot.isValid()) slot = (this->*compute)();
    return slot;
}

QColor ThemeManager::railBackgroundColor() const {
    return memoColor(ColorToken::RailBackground, &ThemeManager::computeRailBackgroundColor);
}

QColor ThemeManager::railForegroundColor() const {
    return memoColor(ColorToken::RailForeground, &ThemeManager::computeRailForegroundColor);
}

QColor ThemeManager::chatBackgroundColor() const {
    return memoColor(ColorToken::ChatBackground, &ThemeManager::computeChatBackgroundColor);
}

QColor ThemeManager::surfaceColor() const {
    return memoColor(ColorToken::Surface, &ThemeManager::computeSurfaceColor);
}

QColor ThemeManager::cardBackgroundColor() const {
    return memoColor(ColorToken::CardBackground, &ThemeManager::computeCardBackgroundColor);
}

QColor ThemeManager::textColor() const {
    return memoColor(ColorToken::Text, &ThemeManager::computeTextColor);
}

QColor ThemeManager::secondaryTextColor() const {
    return memoColor(ColorToken::SecondaryText, &ThemeManager::computeSecondaryTextColor);
}

QColor ThemeManager::chatBubbleTheir() const {
    return memoColor(ColorToken::ChatBubbleTheir, &ThemeManager::computeChatBubbleTheir);
}

QColor ThemeManager::inputFillColor() const {
    return memoColor(ColorToken::InputFill, &ThemeManager::computeInputFillColor);
}

QColor ThemeManager::placeholderColor() const {
    return memoColor(ColorToken::Placeholder, &ThemeManager::computePlaceholderColor);
}

QColor ThemeManager::accentColor() const {
    return memoColor(ColorToken::Accent, &ThemeManager::computeAccentColor);
}

QColor ThemeManager::buttonTextColor() const {
    return memoColor(ColorToken::ButtonText, &ThemeManager::computeButtonTextColor);
}

QColor ThemeManager::selectionTextColor() const {
    return memoColor(ColorToken::SelectionText, &ThemeManager::computeSelectionTextColor);
}

QColor ThemeManager::disabledButtonTextColor() const {
    return memoColor(ColorToken::DisabledButtonText, &ThemeManager::computeDisabledButtonTextColor);
}

QColor ThemeManager::secondaryButtonTextColor() const {
    return memoColor(ColorToken::SecondaryButtonText, &ThemeManager::computeSecondaryButtonTextColor);
}

QColor ThemeManager::tonalButtonTextColor() const {
    return memoColor(ColorToken::TonalButtonText, &ThemeManager::computeTonalButtonTextColor);
}

QColor ThemeManager::accentTonalTextColor() const {
    return memoColor(ColorToken::AccentTonalText, &ThemeManager::computeAccentTonalTextColor);
}

const ZaloPalette* ThemeManager::zaloPalette() const {
    return paletteFor(m_themeMode, m_themeMode == ZaloDark ? m_darkVariant : m_lightVariant);
}

QColor ThemeManager::previewColor(int mode, int variant, const QString& role) const {
    const ZaloPalette* p = paletteFor(mode, variant);
    if (!p) return {};
    const bool atmosphere = mode == ZaloLight && normalizeLightVariant(variant) == LightAtmosphere;
    const bool ownAccent = m_accentPreset != QLatin1String("blue");
    const QColor acc = ownAccent ? presetColorOn(QColor::fromRgba(p->surface), mode == ZaloDark) : QColor::fromRgba(p->accent);
    if (role == QLatin1String("surface")) {
        return atmosphere ? tintLightBase(p->surface, acc, 0.045) : QColor::fromRgba(p->surface);
    }
    if (role == QLatin1String("rail")) {
        if (mode == ZaloLight && ownAccent) return liftLightness(acc, -0.05);
        return QColor::fromRgba(p->rail);
    }
    if (role == QLatin1String("chat")) {
        return atmosphere ? tintLightBase(p->chat, acc, 0.09) : QColor::fromRgba(p->chat);
    }
    if (role == QLatin1String("bubbleMine")) {
        if (ownAccent) {
            const QColor chatBg = QColor::fromRgba(p->chat);
            const int alpha = mode == ZaloDark ? 75 : 42;
            return QColor::fromRgbF(
                acc.redF() * (alpha / 255.0) + chatBg.redF() * (1.0 - alpha / 255.0),
                acc.greenF() * (alpha / 255.0) + chatBg.greenF() * (1.0 - alpha / 255.0),
                acc.blueF() * (alpha / 255.0) + chatBg.blueF() * (1.0 - alpha / 255.0),
                1.0);
        }
        return QColor::fromRgba(p->bubbleMine);
    }
    return {};
}

QVariantMap ThemeManager::computeSystemPreview() const {
    auto* self = const_cast<ThemeManager*>(this);
    const int mode = m_themeMode;
    const bool dark = m_isDarkMode;
    self->m_themeMode = SystemTheme;
    self->m_isDarkMode = m_systemIsDark;
    const QVariantMap out{
        {QStringLiteral("dark"), m_systemIsDark},
        {QStringLiteral("surface"), surfaceColor()},
        {QStringLiteral("rail"), railBackgroundColor()},
        {QStringLiteral("chat"), chatBackgroundColor()},
        {QStringLiteral("bubbleMine"), chatBubbleMine()},
    };
    self->m_themeMode = mode;
    self->m_isDarkMode = dark;
    return out;
}

QColor ThemeManager::systemPreviewColor(const QString& role) const {
    const QVariant v = systemPreview().value(role);
    return v.canConvert<QColor>() ? v.value<QColor>() : QColor();
}

QColor ThemeManager::systemPreviewSurfaceColor() const {
    return systemPreviewColor(QStringLiteral("surface"));
}

QColor ThemeManager::systemPreviewRailColor() const {
    return systemPreviewColor(QStringLiteral("rail"));
}

QColor ThemeManager::systemPreviewChatColor() const {
    return systemPreviewColor(QStringLiteral("chat"));
}

QColor ThemeManager::systemPreviewBubbleMineColor() const {
    return systemPreviewColor(QStringLiteral("bubbleMine"));
}

bool ThemeManager::systemPreviewDark() const {
    return systemPreview().value(QStringLiteral("dark")).toBool();
}

QString ThemeManager::uiLinkColorHex() const {
    return uiLinkColor().name(QColor::HexRgb);
}

QVariantMap ThemeManager::systemPreview() const {
    if (m_systemPreview.isEmpty()) m_systemPreview = computeSystemPreview();
    return m_systemPreview;
}

void ThemeManager::refreshSystemPreview() {
    QVariantMap next = computeSystemPreview();
    if (next == m_systemPreview) return;
    m_systemPreview = std::move(next);
    emit systemPreviewChanged();
}

void ThemeManager::refreshThemeTokens() {
    m_dangerHoverColor = badgeColor().darker(110);
    if (m_isDarkMode) {
        const QColor rail = railBackgroundColor();
        const auto tint = [&rail](const QColor& base, float alpha) {
            QColor c = base;
            c.setAlphaF(alpha);
            return compositeOver(c, rail);
        };
        QColor base = accentColor();
        for (int i = 0; i < 12 && contrastRatio(tint(base, 0.40f), rail) < 1.8; ++i) base = liftLightness(base, 0.04);
        m_railButtonHoverColor = tint(base, 0.14f);
        m_railButtonPressedColor = tint(base, 0.22f);
        m_railActiveButtonColor = tint(base, 0.40f);
        m_railActiveHoverColor = tint(base, 0.46f);
    } else {
        m_railButtonHoverColor = railSurfaceTint();
        m_railButtonPressedColor = railSurfaceActiveTint();
        m_railActiveButtonColor = QColor(255, 255, 255, 0xF2);
        m_railActiveHoverColor = QColor(255, 255, 255);
    }
    QColor warning(0xF5, 0x9E, 0x0B);
    warning.setAlphaF(0.2f);
    m_warningTintColor = warning;
    const bool highContrast = (m_themeMode == ZaloLight && m_lightVariant == LightHighContrast)
                              || (m_themeMode == ZaloDark && m_darkVariant == DarkHighContrast);
    const QColor fill = surfaceColor();
    const auto opaque = [&fill](const QColor& c) { return c.alpha() < 255 ? compositeOver(c, fill) : c; };
    m_popupBorderColor = mixUntilContrast(fill, textColor(),
        {fill, opaque(elevatedSurfaceColor()), opaque(chatBackgroundColor()), opaque(chatChromeColor()), opaque(chatBubbleTheir()),
         opaque(chatBubbleMine()), opaque(inputFillColor()), opaque(selectedColor())},
        highContrast ? kPopupBorderContrastHigh : kPopupBorderContrast);
    const QColor rail = railBackgroundColor();
    m_railDividerColor = mixUntilContrast(rail, railForegroundColor(), {rail},
                                          highContrast ? kRailDividerContrastHigh : kRailDividerContrast);
}

QColor ThemeManager::mixUntilContrast(const QColor& base, const QColor& ink, std::initializer_list<QColor> regions,
                                      double target) {
    for (int step = 0; step <= 100; ++step) {
        const double t = step / 100.0;
        const QColor candidate = QColor::fromRgbF(base.redF() * (1.0 - t) + ink.redF() * t,
                                                  base.greenF() * (1.0 - t) + ink.greenF() * t,
                                                  base.blueF() * (1.0 - t) + ink.blueF() * t, 1.0);
        double worst = 21.0;
        for (const QColor& region : regions) worst = std::min(worst, contrastRatio(candidate, region));
        if (worst >= target) return candidate;
    }
    return QColor::fromRgbF(ink.redF(), ink.greenF(), ink.blueF(), 1.0);
}

void ThemeManager::refreshPreviewColors() {
    const QColor ls = previewColor(ZaloLight, m_lightVariant, QStringLiteral("surface"));
    const QColor lr = previewColor(ZaloLight, m_lightVariant, QStringLiteral("rail"));
    const QColor lc = previewColor(ZaloLight, m_lightVariant, QStringLiteral("chat"));
    const QColor lb = previewColor(ZaloLight, m_lightVariant, QStringLiteral("bubbleMine"));
    const QColor ds = previewColor(ZaloDark, m_darkVariant, QStringLiteral("surface"));
    const QColor dr = previewColor(ZaloDark, m_darkVariant, QStringLiteral("rail"));
    const QColor dc = previewColor(ZaloDark, m_darkVariant, QStringLiteral("chat"));
    const QColor db = previewColor(ZaloDark, m_darkVariant, QStringLiteral("bubbleMine"));
    const bool changed = ls != m_lightPreviewSurfaceColor
                      || lr != m_lightPreviewRailColor
                      || lc != m_lightPreviewChatColor
                      || lb != m_lightPreviewBubbleMineColor
                      || ds != m_darkPreviewSurfaceColor
                      || dr != m_darkPreviewRailColor
                      || dc != m_darkPreviewChatColor
                      || db != m_darkPreviewBubbleMineColor;
    if (!changed) return;
    m_lightPreviewSurfaceColor = ls;
    m_lightPreviewRailColor = lr;
    m_lightPreviewChatColor = lc;
    m_lightPreviewBubbleMineColor = lb;
    m_darkPreviewSurfaceColor = ds;
    m_darkPreviewRailColor = dr;
    m_darkPreviewChatColor = dc;
    m_darkPreviewBubbleMineColor = db;
    emit previewColorsChanged();
}

bool ThemeManager::hasSystemButtonColor() const {
    return m_themeMode == SystemTheme
           && m_systemPalette.color(QPalette::Button).isValid()
           && paletteIsDark(m_systemPalette) == m_isDarkMode
           && !m_isGtkEnv;
}

QColor ThemeManager::buttonFillColor() const {
    return hasSystemButtonColor() ? m_systemPalette.color(QPalette::Button) : accentColor();
}

QColor ThemeManager::buttonHoverColor() const {
    return hasSystemButtonColor() ? buttonFillColor().darker(110) : accentHoverColor();
}

QColor ThemeManager::computeButtonTextColor() const {
    const QColor fill = buttonFillColor();
    const QColor white(QStringLiteral("#FFFFFF"));
    const QColor dark(QStringLiteral("#111827"));
    return contrastRatio(white, fill) >= contrastRatio(dark, fill) ? white : dark;
}

QColor ThemeManager::computeSelectionTextColor() const {
    const QColor bg = accentColor();
    const QColor white(QStringLiteral("#FFFFFF"));
    const QColor dark(QStringLiteral("#111827"));
    return contrastRatio(white, bg) >= contrastRatio(dark, bg) ? white : dark;
}

QColor ThemeManager::disabledButtonFillColor() const {
    if (!hasSystemButtonColor()) return controlFillColor();
    QColor fill = m_systemPalette.color(QPalette::Disabled, QPalette::Button);
    if (!fill.isValid()) fill = m_systemPalette.color(QPalette::Button);
    const bool fillDark = fill.isValid() && (0.299 * fill.red() + 0.587 * fill.green() + 0.114 * fill.blue() < 128.0);
    if (!fill.isValid() || fillDark != m_isDarkMode) return controlFillColor();
    return fill;
}

QColor ThemeManager::computeDisabledButtonTextColor() const {
    const QColor fill = disabledButtonFillColor();
    QColor text = secondaryTextColor();
    if (hasSystemButtonColor()) {
        QColor sysText = m_systemPalette.color(QPalette::Disabled, QPalette::ButtonText);
        if (!sysText.isValid()) sysText = m_systemPalette.color(QPalette::ButtonText);
        const bool textDark = sysText.isValid() && (0.299 * sysText.red() + 0.587 * sysText.green() + 0.114 * sysText.blue() < 128.0);
        if (sysText.isValid() && textDark == !m_isDarkMode) text = sysText;
    }
    return ensureContrast(text, fill, 3.0, m_isDarkMode);
}

QColor ThemeManager::secondaryButtonFillColor() const {
    if (hasSystemButtonColor()) return m_systemPalette.color(QPalette::Button);
    return controlFillColor();
}

QColor ThemeManager::secondaryButtonHoverColor() const {
    if (!hasSystemButtonColor()) return controlFillHoverColor();
    const QColor base = m_systemPalette.color(QPalette::Button);
    return base.lightnessF() > 0.5 ? base.darker(106) : base.lighter(120);
}

QColor ThemeManager::secondaryButtonBorderColor() const {
    return controlBorderColor();
}

QColor ThemeManager::computeSecondaryButtonTextColor() const {
    const QColor fill = secondaryButtonFillColor();
    const QColor candidate = hasSystemButtonColor() ? m_systemPalette.color(QPalette::ButtonText) : textColor();
    return ensureContrast(candidate.isValid() ? candidate : textColor(), fill, 4.5, m_isDarkMode);
}

QColor ThemeManager::tonalButtonFillColor() const {
    if (!hasSystemButtonColor()) return accentTonalColor();
    QColor fill = m_systemPalette.color(QPalette::Highlight);
    fill.setAlpha(48);
    return fill;
}

QColor ThemeManager::tonalButtonHoverColor() const {
    if (!hasSystemButtonColor()) return accentTonalColor().darker(106);
    QColor fill = m_systemPalette.color(QPalette::Highlight);
    fill.setAlpha(80);
    return fill;
}

QColor ThemeManager::presetColorOn(const QColor& surface, bool dark) const {
    if (m_accentPreset != QLatin1String("custom")) return accentPresetBaseColor(m_accentPreset);
    return ensureContrast(m_customAccent, surface, 3.0, dark);
}

QColor ThemeManager::presetBaseColor() const {
    const ZaloPalette* p = zaloPalette();
    const QColor bg = p ? QColor::fromRgba(p->surface) : (m_isDarkMode ? QColor("#1E2228") : QColor("#FFFFFF"));
    return presetColorOn(bg, m_isDarkMode);
}

bool ThemeManager::customAccentAdjusted() const {
    return m_accentPreset == QLatin1String("custom") && presetBaseColor().rgb() != m_customAccent.rgb();
}

void ThemeManager::refreshAccentAdjusted() {
    const bool adjusted = customAccentAdjusted();
    if (adjusted == m_accentAdjusted) return;
    m_accentAdjusted = adjusted;
    emit customAccentAdjustedChanged();
}

QColor ThemeManager::computeAccentColor() const {
    if (hasCustomAccent()) return presetBaseColor();
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->accent);
    if (m_systemAccentColor.isValid()) return m_systemAccentColor;
    return m_isDarkMode ? QColor("#3384FF") : QColor("#0068FF");
}

double ThemeManager::contrastRatio(const QColor& fg, const QColor& bg) {
    if (!fg.isValid() || !bg.isValid()) return 1.0;
    const QColor effBg = bg.alpha() < 255 ? QColor(bg.red(), bg.green(), bg.blue(), 255) : bg;
    const QColor effFg = fg.alpha() < 255 ? compositeOver(fg, effBg) : fg;
    const double l1 = relativeLuminance(effFg);
    const double l2 = relativeLuminance(effBg);
    return (std::max(l1, l2) + 0.05) / (std::min(l1, l2) + 0.05);
}

double ThemeManager::oklabLightness(const QColor& color) {
    if (!color.isValid()) return 0.0;
    return rgbToOklab(color).L;
}

QColor ThemeManager::liftLightness(const QColor& color, double deltaL) {
    if (!color.isValid()) return color;
    const OklabColor lab = rgbToOklab(color);
    const double targetL = std::clamp(lab.L + deltaL, 0.0, 1.0);
    double r = 0.0, g = 0.0, b = 0.0;
    if (!oklabToLinearRgb(targetL, lab.a, lab.b, &r, &g, &b)) {
        double lo = 0.0;
        double hi = 1.0;
        for (int i = 0; i < 16; ++i) {
            const double mid = 0.5 * (lo + hi);
            double tr = 0.0, tg = 0.0, tb = 0.0;
            if (oklabToLinearRgb(targetL, lab.a * mid, lab.b * mid, &tr, &tg, &tb)) lo = mid;
            else hi = mid;
        }
        oklabToLinearRgb(targetL, lab.a * lo, lab.b * lo, &r, &g, &b);
    }
    return QColor::fromRgbF(linearToSrgb(r), linearToSrgb(g), linearToSrgb(b), color.alphaF());
}

QColor ThemeManager::ensureContrast(const QColor& fg, const QColor& bg, double minRatio, bool preferLighter) {
    if (!bg.isValid()) return fg;
    const QColor base = fg.isValid() ? compositeOver(fg, bg) : (preferLighter ? QColor("#FFFFFF") : QColor("#000000"));
    if (contrastRatio(base, bg) >= minRatio) return base;

    auto searchDirection = [&](bool lighter) -> QColor {
        const double curL = oklabLightness(base);
        const double maxSpan = lighter ? (1.0 - curL) : curL;
        if (maxSpan <= 1e-4) return {};
        const QColor limit = liftLightness(base, lighter ? maxSpan : -maxSpan);
        if (contrastRatio(limit, bg) < minRatio) return {};
        double lo = 0.0;
        double hi = maxSpan;
        QColor best = limit;
        for (int i = 0; i < 16; ++i) {
            const double mid = 0.5 * (lo + hi);
            const QColor cand = liftLightness(base, lighter ? mid : -mid);
            if (contrastRatio(cand, bg) >= minRatio) {
                best = cand;
                hi = mid;
            } else {
                lo = mid;
            }
        }
        return best;
    };

    const QColor primary = searchDirection(preferLighter);
    if (primary.isValid()) return primary;
    const QColor fallback = searchDirection(!preferLighter);
    if (fallback.isValid()) return fallback;
    return contrastRatio(QColor("#FFFFFF"), bg) >= contrastRatio(QColor("#000000"), bg)
        ? QColor("#FFFFFF") : QColor("#000000");
}

QColor ThemeManager::accentHoverColor() const {
    if (hasCustomAccent()) return liftLightness(accentColor(), m_isDarkMode ? 0.07 : -0.07);
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->accentHover);
    return liftLightness(accentColor(), m_isDarkMode ? 0.07 : -0.07);
}

QColor ThemeManager::accentTonalColor() const {
    if (hasCustomAccent()) {
        const QColor acc = accentColor();
        return compositeOver(QColor(acc.red(), acc.green(), acc.blue(), m_isDarkMode ? 64 : 36), cardBackgroundColor());
    }
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->accentTonal);
    QColor acc = accentColor();
    return m_isDarkMode ? QColor(acc.red(), acc.green(), acc.blue(), 60)
                        : QColor(acc.red(), acc.green(), acc.blue(), 35);
}

QColor ThemeManager::accentWashColor() const {
    if (!m_isDarkMode) return accentTonalColor();
    QColor c = accentColor();
    c.setAlphaF(0.16f);
    return c;
}

QColor ThemeManager::adwaitaAccentTextColor(const QColor& accent) const {
    if (!gnomeStyleActive() || !accent.isValid()) return accent;
    const double l = oklabLightness(accent);
    const double target = m_isDarkMode ? std::max(l, 0.85) : std::min(l, 0.5);
    return liftLightness(accent, target - l);
}

QColor ThemeManager::computeAccentTonalTextColor() const {
    if (hasCustomAccent()) {
        const QColor effectiveBg = compositeOver(accentTonalColor(), cardBackgroundColor());
        return ensureContrast(accentColor(), effectiveBg, 4.5, m_isDarkMode);
    }
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->accentTonalText);
    const QColor effectiveBg = compositeOver(accentTonalColor(), cardBackgroundColor());
    return ensureContrast(adwaitaAccentTextColor(accentColor()), effectiveBg, 4.5, m_isDarkMode);
}

QColor ThemeManager::computeTonalButtonTextColor() const {
    if (!hasSystemButtonColor()) {
        if (zaloPalette()) return accentTonalTextColor();
    }
    const QColor effectiveBg = compositeOver(tonalButtonFillColor(), cardBackgroundColor());
    const QColor candidate = hasSystemButtonColor() ? m_systemPalette.color(QPalette::Highlight) : accentColor();
    return ensureContrast(candidate.isValid() ? candidate : accentColor(), effectiveBg, 4.5, m_isDarkMode);
}

QColor ThemeManager::computeRailBackgroundColor() const {
    if (hasCustomAccent() && m_themeMode == ZaloLight) {
        return liftLightness(accentColor(), -0.05);
    }
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->rail);
    if (gnomeStyleActive()) return m_isDarkMode ? QColor("#2E2E32") : QColor("#EBEBED");
    if (m_isDarkMode) {
        const QColor surf = surfaceColor();
        return oklabLightness(surf) >= 0.21 ? liftLightness(surf, -0.055) : liftLightness(surf, -0.035);
    }
    return accentColor().darker(115);
}

bool ThemeManager::railIsLight() const {
    return relativeLuminance(railBackgroundColor()) > 0.45;
}

QColor ThemeManager::computeRailForegroundColor() const {
    return railIsLight() ? QColor(QStringLiteral("#1F2937")) : QColor(QStringLiteral("#FFFFFF"));
}

QColor ThemeManager::railIdleIconColor() const {
    QColor c = railForegroundColor();
    if (m_isDarkMode) c.setAlphaF(0.75f);
    return c;
}

QColor ThemeManager::railSurfaceTint() const {
    QColor c = railForegroundColor();
    c.setAlphaF(0.16f);
    return c;
}

QColor ThemeManager::railSurfaceActiveTint() const {
    QColor c = railForegroundColor();
    c.setAlphaF(0.28f);
    return c;
}

QColor ThemeManager::computeChatBackgroundColor() const {
    if (const ZaloPalette* p = zaloPalette()) {
        if (m_themeMode == ZaloLight && m_lightVariant == LightAtmosphere) {
            return tintLightBase(p->chat, accentColor(), 0.09);
        }
        return QColor::fromRgba(p->chat);
    }
    if (m_isDarkMode) {
        const QColor base = systemPaletteColor(QPalette::Base);
        if (base.isValid()) return base;
        const QColor win = systemPaletteColor(QPalette::Window);
        return win.isValid() ? win : QColor("#16191D");
    }
    const QColor surf = surfaceColor();
    QColor win = systemPaletteColor(QPalette::AlternateBase);
    if (!win.isValid() || oklabLightness(win) <= 0.5) win = systemPaletteColor(QPalette::Window);
    if (win.isValid() && oklabLightness(win) > 0.5 && oklabLightness(surf) - oklabLightness(win) >= 0.07) return win;
    return liftLightness(surf, -0.07);
}

QColor ThemeManager::backgroundColor() const {
    return surfaceColor();
}

QColor ThemeManager::computeSurfaceColor() const {
    if (const ZaloPalette* p = zaloPalette()) {
        if (m_themeMode == ZaloLight && m_lightVariant == LightAtmosphere) {
            return tintLightBase(p->surface, accentColor(), 0.045);
        }
        return QColor::fromRgba(p->surface);
    }
    QColor win = systemPaletteColor(QPalette::Window);
    if (!win.isValid()) return m_isDarkMode ? QColor("#22262B") : QColor("#FFFFFF");
    if (m_isDarkMode) {
        const QColor chat = chatBackgroundColor();
        if (oklabLightness(win) - oklabLightness(chat) < 0.065) {
            return liftLightness(chat, 0.068);
        }
    }
    return win;
}

QColor ThemeManager::chatChromeColor() const {
    const QColor surf = surfaceColor();
    const QColor chat = chatBackgroundColor();
    return QColor::fromRgbF((surf.redF() + chat.redF()) * 0.5, (surf.greenF() + chat.greenF()) * 0.5,
                            (surf.blueF() + chat.blueF()) * 0.5, 1.0);
}

QColor ThemeManager::elevatedSurfaceColor() const {
    if (const ZaloPalette* p = zaloPalette()) {
        if (m_themeMode == ZaloLight && m_lightVariant == LightAtmosphere) {
            return tintLightBase(p->elevatedSurface, accentColor(), 0.015);
        }
        return QColor::fromRgba(p->elevatedSurface);
    }
    if (m_isDarkMode) return liftLightness(cardBackgroundColor(), 0.04);
    return QColor(QStringLiteral("#FFFFFF"));
}

QColor ThemeManager::computeCardBackgroundColor() const {
    if (const ZaloPalette* p = zaloPalette()) {
        if (m_themeMode == ZaloLight && m_lightVariant == LightAtmosphere) {
            return tintLightBase(p->card, accentColor(), 0.015);
        }
        return QColor::fromRgba(p->card);
    }
    if (adwaitaStyleActive()) return adwaitaPalette(m_isDarkMode).color(QPalette::AlternateBase);
    const QColor surf = surfaceColor();
    const QColor alt = systemPaletteColor(QPalette::AlternateBase);
    const bool altMatchesMode = m_isDarkMode ? (oklabLightness(alt) < 0.5) : (oklabLightness(alt) > 0.5);
    if (alt.isValid() && altMatchesMode && std::abs(oklabLightness(alt) - oklabLightness(surf)) >= 0.03) return alt;
    return liftLightness(surf, -0.035);
}

QColor ThemeManager::computeTextColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->text);
    const QColor fg = systemPaletteColor(QPalette::WindowText);
    const QColor surf = surfaceColor();
    return ensureContrast(fg.isValid() ? fg : (m_isDarkMode ? QColor("#DFE2E7") : QColor("#081B3A")),
                          surf, 4.5, m_isDarkMode);
}

QColor ThemeManager::computeSecondaryTextColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->secondaryText);
    const QColor surf = surfaceColor();
    const QColor t = systemPaletteColor(QPalette::WindowText);
    const QColor c = t.isValid() ? QColor(t.red(), t.green(), t.blue(), 190)
                                 : (m_isDarkMode ? QColor("#9FACBC") : QColor("#5A6981"));
    return ensureContrast(c, surf, 4.5, m_isDarkMode);
}

QColor ThemeManager::borderColor() const {
    if (m_popupBorderColor.isValid()) return m_popupBorderColor;
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->border);
    return m_isDarkMode ? QColor(255, 255, 255, 28) : QColor(0, 0, 0, 28);
}

QColor ThemeManager::chatBubbleMine() const {
    if (hasCustomAccent()) {
        const QColor acc = accentColor();
        return compositeOver(QColor(acc.red(), acc.green(), acc.blue(), m_isDarkMode ? 75 : 42),
                             m_isDarkMode ? chatBackgroundColor() : surfaceColor());
    }
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->bubbleMine);
    QColor acc = accentColor();
    return m_isDarkMode ? QColor(acc.red(), acc.green(), acc.blue(), 75)
                        : QColor(acc.red(), acc.green(), acc.blue(), 40);
}

QColor ThemeManager::computeChatBubbleTheir() const {
    if (const ZaloPalette* p = zaloPalette()) {
        if (m_themeMode == ZaloLight && m_lightVariant == LightAtmosphere) {
            return tintLightBase(p->bubbleTheir, accentColor(), 0.015);
        }
        return QColor::fromRgba(p->bubbleTheir);
    }
    if (m_isDarkMode) {
        const QColor chat = chatBackgroundColor();
        const QColor win = systemPaletteColor(QPalette::Window);
        if (win.isValid() && oklabLightness(win) - oklabLightness(chat) >= 0.095) return win;
        return liftLightness(chat, 0.095);
    }
    const QColor base = systemPaletteColor(QPalette::Base);
    const QColor chat = chatBackgroundColor();
    if (base.isValid() && oklabLightness(base) - oklabLightness(chat) >= 0.04) return base;
    return QColor("#FFFFFF");
}

QColor ThemeManager::hoverColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->hover);
    return m_isDarkMode ? QColor(255, 255, 255, 18) : QColor(0, 0, 0, 15);
}

QColor ThemeManager::selectedColor() const {
    if (hasCustomAccent()) {
        const QColor acc = accentColor();
        return compositeOver(QColor(acc.red(), acc.green(), acc.blue(), m_isDarkMode ? 64 : 38), surfaceColor());
    }
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->selected);
    QColor acc = accentColor();
    return QColor(acc.red(), acc.green(), acc.blue(), m_isDarkMode ? 50 : 35);
}

QColor ThemeManager::pinnedColor() const {
    if (const ZaloPalette* p = zaloPalette()) {
        if (m_themeMode == ZaloLight && m_lightVariant == LightAtmosphere) {
            return tintLightBase(p->pinned, accentColor(), 0.06);
        }
        return QColor::fromRgba(p->pinned);
    }
    return compositeOver(m_isDarkMode ? QColor(0, 0, 0, 45) : QColor(0, 0, 0, 24), surfaceColor());
}

QColor ThemeManager::pinnedHoverColor() const {
    return liftLightness(pinnedColor(), m_isDarkMode ? 0.03 : -0.02);
}

QColor ThemeManager::titleBarColor() const {
    if (!m_isDarkMode) return liftLightness(chatBackgroundColor(), -0.035);
    if (m_themeMode == ZaloDark && m_darkVariant == DarkBlack) return liftLightness(chatBackgroundColor(), 0.07);
    return liftLightness(surfaceColor(), 0.035);
}

QColor ThemeManager::titleBarInactiveTextColor() const {
    return ensureContrast(secondaryTextColor(), titleBarColor(), 4.5, m_isDarkMode);
}

QColor ThemeManager::pinBarColor() const {
    if (m_isDarkMode) {
        const QColor base = pinnedColor();
        const auto shift = [](int channel) { return std::min(255, channel + 11); };
        return QColor(shift(base.red()), shift(base.green()), shift(base.blue()));
    }
    const bool highContrast = m_lightVariant == LightHighContrast;
    QColor chrome = chatChromeColor();
    if (highContrast) {
        const ZaloPalette* standard = paletteFor(ZaloLight, LightStandard);
        const QColor surface = QColor::fromRgba(standard->surface);
        const QColor chat = QColor::fromRgba(standard->chat);
        chrome = QColor::fromRgbF((surface.redF() + chat.redF()) * 0.5, (surface.greenF() + chat.greenF()) * 0.5,
                                  (surface.blueF() + chat.blueF()) * 0.5, 1.0);
    }
    const int offset = highContrast ? 11 : 7;
    const auto shift = [offset](int channel) { return std::max(0, channel - offset); };
    return QColor(shift(chrome.red()), shift(chrome.green()), shift(chrome.blue()));
}

QColor ThemeManager::computeInputFillColor() const {
    if (const ZaloPalette* p = zaloPalette()) {
        if (m_themeMode == ZaloLight && m_lightVariant == LightAtmosphere) {
            return tintLightBase(p->inputFill, accentColor(), 0.08);
        }
        return QColor::fromRgba(p->inputFill);
    }
    const QColor surf = surfaceColor();
    if (m_isDarkMode) {
        const QColor base = systemPaletteColor(QPalette::Base);
        if (base.isValid() && std::abs(oklabLightness(base) - oklabLightness(surf)) >= 0.045) return base;
        return oklabLightness(surf) >= 0.22 ? liftLightness(surf, -0.05) : liftLightness(surf, 0.055);
    }
    const QColor alt = systemPaletteColor(QPalette::AlternateBase);
    const bool altMatchesMode = m_isDarkMode ? (oklabLightness(alt) < 0.5) : (oklabLightness(alt) > 0.5);
    if (alt.isValid() && altMatchesMode && std::abs(oklabLightness(alt) - oklabLightness(surf)) >= 0.04) return alt;
    return liftLightness(surf, -0.055);
}

QColor ThemeManager::inputFillHoverColor() const {
    if (const ZaloPalette* p = zaloPalette()) {
        if (m_themeMode == ZaloLight && m_lightVariant == LightAtmosphere) {
            return tintLightBase(p->inputFillHover, accentColor(), 0.11);
        }
        return QColor::fromRgba(p->inputFillHover);
    }
    return cardBackgroundColor();
}

QColor ThemeManager::controlFillColor() const {
    if (const ZaloPalette* p = zaloPalette()) {
        if (m_themeMode == ZaloLight && m_lightVariant == LightAtmosphere) {
            return tintLightBase(p->controlFill, accentColor(), 0.07);
        }
        return QColor::fromRgba(p->controlFill);
    }
    return m_isDarkMode ? inputFillColor() : surfaceColor();
}

QColor ThemeManager::controlFillHoverColor() const {
    if (const ZaloPalette* p = zaloPalette()) {
        if (m_themeMode == ZaloLight && m_lightVariant == LightAtmosphere) {
            return tintLightBase(p->controlFillHover, accentColor(), 0.10);
        }
        return QColor::fromRgba(p->controlFillHover);
    }
    if (m_isDarkMode) return inputFillHoverColor();
    return liftLightness(surfaceColor(), -0.02);
}

QColor ThemeManager::controlBorderColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->controlBorder);
    if (m_isDarkMode) return borderColor();
    return QColor(0, 0, 0, 46);
}

QColor ThemeManager::mediaPlaceholderColor() const {
    if (const ZaloPalette* p = zaloPalette()) {
        if (m_themeMode == ZaloLight && m_lightVariant == LightAtmosphere) {
            return tintLightBase(p->mediaPlaceholder, accentColor(), 0.09);
        }
        return QColor::fromRgba(p->mediaPlaceholder);
    }
    if (m_isDarkMode) return cardBackgroundColor();
    return liftLightness(chatBackgroundColor(), -0.05);
}

QColor ThemeManager::dividerColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->divider);
    return m_isDarkMode ? QColor(255, 255, 255, 20) : QColor(0, 0, 0, 22);
}

QColor ThemeManager::computePlaceholderColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->placeholder);
    const QColor surf = surfaceColor();
    const QColor inBg = inputFillColor();
    const QColor raw = systemPaletteColor(QPalette::PlaceholderText);
    const QColor seed = (raw.isValid() && raw.alpha() >= 100) ? raw : (m_isDarkMode ? QColor("#8B98A8") : QColor("#5C697D"));
    QColor out = ensureContrast(seed, surf, 4.5, m_isDarkMode);
    if (contrastRatio(out, inBg) < 4.5) out = ensureContrast(out, inBg, 4.5, m_isDarkMode);
    if (contrastRatio(out, surf) < 4.5 || contrastRatio(out, inBg) < 4.5) {
        return m_isDarkMode ? QColor("#C6CFD9") : QColor("#495566");
    }
    return out;
}

QColor ThemeManager::iconColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->icon);
    return secondaryTextColor();
}

QColor ThemeManager::linkColor() const {
    if (hasCustomAccent()) {
        QColor out = ensureContrast(accentColor(), surfaceColor(), 4.5, m_isDarkMode);
        if (contrastRatio(out, cardBackgroundColor()) < 4.5) {
            out = ensureContrast(out, cardBackgroundColor(), 4.5, m_isDarkMode);
        }
        return out;
    }
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->link);
    const QColor l = systemPaletteColor(QPalette::Link);
    const QColor candidate = l.isValid() ? l : accentColor();
    QColor out = ensureContrast(candidate, surfaceColor(), 4.5, m_isDarkMode);
    if (contrastRatio(out, cardBackgroundColor()) < 4.5) {
        out = ensureContrast(out, cardBackgroundColor(), 4.5, m_isDarkMode);
    }
    return out;
}

QColor ThemeManager::focusRingColor() const {
    if (hasCustomAccent()) return ensureContrast(accentColor(), surfaceColor(), 3.0, m_isDarkMode);
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->focusRing);
    return ensureContrast(accentColor(), surfaceColor(), 3.0, m_isDarkMode);
}

QColor ThemeManager::badgeColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->badge);
    return QColor(m_isDarkMode ? "#D63636" : "#C31818");
}

QColor ThemeManager::successColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->success);
    return QColor(m_isDarkMode ? "#6ACD8B" : "#37B361");
}

QColor ThemeManager::errorBackgroundColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->errorBackground);
    return QColor(m_isDarkMode ? "#3D1515" : "#FBE4E4");
}

QColor ThemeManager::warningBackgroundColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->warningBackground);
    return QColor(m_isDarkMode ? "#3A2F0A" : "#FFF7E0");
}

QColor ThemeManager::infoBackgroundColor() const {
    return selectedColor();
}

QColor ThemeManager::railHoverColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->railHover);
    return m_isDarkMode ? QColor(255, 255, 255, 25) : QColor(0, 0, 0, 35);
}

QColor ThemeManager::timestampColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->timestamp);
    return m_isDarkMode ? QColor(255, 255, 255, 25) : QColor(0, 0, 0, 50);
}

QColor ThemeManager::uiAccentColor() const {
    if (hasCustomAccent()) return accentColor();
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->uiAccent);
    return accentColor();
}

QColor ThemeManager::activenessColor() const {
    if (hasCustomAccent()) return focusRingColor();
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->activeness);
    return accentColor();
}

QColor ThemeManager::uiLinkColor() const {
    if (hasCustomAccent()) return linkColor();
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->uiLink);
    const QColor l = systemPaletteColor(QPalette::Link);
    const QColor candidate = l.isValid() ? l : accentColor();
    QColor out = ensureContrast(candidate, surfaceColor(), 4.5, m_isDarkMode);
    if (contrastRatio(out, cardBackgroundColor()) < 4.5) {
        out = ensureContrast(out, cardBackgroundColor(), 4.5, m_isDarkMode);
    }
    return out;
}

QColor ThemeManager::reactionSurfaceColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->reactionSurface);
    QColor b = systemPaletteColor(QPalette::Base);
    return b.isValid() ? b : (m_isDarkMode ? QColor("#1D2025") : QColor("#FFFFFF"));
}

QColor ThemeManager::inactiveSubtleColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->inactiveSubtle);
    const QColor surf = surfaceColor();
    const QColor raw = systemPaletteColor(QPalette::PlaceholderText);
    const QColor seed = (raw.isValid() && raw.alpha() >= 100) ? raw : (m_isDarkMode ? QColor("#6F7883") : QColor("#8A929B"));
    return ensureContrast(seed, surf, 3.0, m_isDarkMode);
}

QColor ThemeManager::inactiveDisabledColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->inactiveDisabled);
    QColor t = systemPaletteColor(QPalette::WindowText);
    return t.isValid() ? QColor(t.red(), t.green(), t.blue(), 90)
                       : (m_isDarkMode ? QColor("#333333") : QColor("#DBDBDB"));
}

QColor ThemeManager::activeDisabledColor() const {
    if (hasCustomAccent()) {
        const QColor acc = accentColor();
        return QColor(acc.red(), acc.green(), acc.blue(), m_isDarkMode ? 130 : 150);
    }
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->activeDisabled);
    QColor acc = accentColor();
    return QColor(acc.red(), acc.green(), acc.blue(), m_isDarkMode ? 130 : 150);
}

QColor ThemeManager::dropOverlayColor() const {
    if (hasCustomAccent()) {
        const QColor acc = accentColor();
        return compositeOver(QColor(acc.red(), acc.green(), acc.blue(), m_isDarkMode ? 45 : 28), surfaceColor());
    }
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->dropOverlay);
    QColor acc = accentColor();
    return QColor(acc.red(), acc.green(), acc.blue(), m_isDarkMode ? 45 : 28);
}

}
