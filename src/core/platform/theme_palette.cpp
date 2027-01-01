#include "theme_manager.h"
#include "theme_manager_p.h"
#include "theme_color_math.h"

#include <QGuiApplication>
#include <QPalette>
#include <algorithm>
#include <cmath>

namespace Zalos::Core::Platform {

using ThemeColorMath::compositeOver;
using ThemeColorMath::relativeLuminance;
using ThemeColorMath::tintLightBase;

namespace {

constexpr std::array<QRgb, 8> kLightSenderSeeds{
    0xFF1D4ED8, 0xFF0F766E, 0xFF15803D, 0xFFB45309, 0xFFBE185D, 0xFF6D28D9, 0xFF4338CA, 0xFF0369A1};
constexpr std::array<QRgb, 8> kDarkSenderSeeds{
    0xFF60A5FA, 0xFF2DD4BF, 0xFF4ADE80, 0xFFFBBF24, 0xFFF472B6, 0xFFA78BFA, 0xFF818CF8, 0xFF38BDF8};

constexpr ZaloPalette kLightStandard{
    .accent = 0xFF0068FF, .accentHover = 0xFF0045AD, .accentTonal = 0xFFE5F1FF, .accentTonalText = 0xFF0045AD,
    .rail = 0xFF005AE0, .chat = 0xFFE0E3E8, .surface = 0xFFF8F9FB, .elevatedSurface = 0xFFFFFFFF, .card = 0xFFFFFFFF,
    .text = 0xFF21252E, .secondaryText = 0xFF545B68, .border = 0x1A000000, .bubbleMine = 0xFFF2F7FF,
    .bubbleTheir = 0xFFFFFFFF, .hover = 0x0F000000, .selected = 0xFFE3EFFF, .pinned = 0xFFF0F2F5,
    .inputFill = 0xFFEBEEF2, .inputFillHover = 0xFFE3E7EC, .controlFill = 0xFFF1F3F6, .controlFillHover = 0xFFE6E9EF,
    .controlBorder = 0x2E000000, .mediaPlaceholder = 0xFFC9CCD3, .divider = 0x18000000, .placeholder = 0xFF5F6571,
    .icon = 0xFF818794, .link = 0xFF005AE0, .focusRing = 0xFF0068FF, .railHover = 0x26000000, .railSelected = 0x40000000,
    .timestamp = 0x80000000, .uiAccent = 0xFF0068FF, .activeness = 0xFF0068FF, .uiLink = 0xFF005AE0,
    .reactionSurface = 0xFFFFFFFF, .inactiveSubtle = 0xFF7D8690, .inactiveDisabled = 0xFFDBDBDB, .activeDisabled = 0xFFADD1FF,
    .dropOverlay = 0xFFF0F7FF, .badge = 0xFFC31818, .success = 0xFF2B9A52, .errorBackground = 0xFFFBE4E4,
    .warningBackground = 0xFFFFF7E0
};

constexpr ZaloPalette kLightSoft{
    .accent = 0xFF0A64E8, .accentHover = 0xFF0047B0, .accentTonal = 0xFFE1EAF7, .accentTonalText = 0xFF0B4AA6,
    .rail = 0xFF1E5CC0, .chat = 0xFFECE6DB, .surface = 0xFFFFFDF9, .elevatedSurface = 0xFFFDFCF9, .card = 0xFFF7F3EC,
    .text = 0xFF312C27, .secondaryText = 0xFF625A50, .border = 0x1A3A2A10, .bubbleMine = 0xFFEAF2FE,
    .bubbleTheir = 0xFFFBF9F5, .hover = 0x0F3A2A10, .selected = 0xFFE6EEF9, .pinned = 0xFFF5F1EA,
    .inputFill = 0xFFEFE9DF, .inputFillHover = 0xFFE8E0D4, .controlFill = 0xFFECE5DA, .controlFillHover = 0xFFE1D9CC,
    .controlBorder = 0x2E3A2A10, .mediaPlaceholder = 0xFFDFD7C8, .divider = 0x183A2A10, .placeholder = 0xFF6C655B,
    .icon = 0xFF8E867C, .link = 0xFF0B4AA6, .focusRing = 0xFF0A64E8, .railHover = 0x26000000, .railSelected = 0x40000000,
    .timestamp = 0x80000000, .uiAccent = 0xFF0A64E8, .activeness = 0xFF0A64E8, .uiLink = 0xFF0A5AD0,
    .reactionSurface = 0xFFFBF9F5, .inactiveSubtle = 0xFF827A6E, .inactiveDisabled = 0xFFDCD5C9, .activeDisabled = 0xFFB2CBEF,
    .dropOverlay = 0xFFEEF2F8, .badge = 0xFFB8261C, .success = 0xFF3A9E5A, .errorBackground = 0xFFF7E2DA,
    .warningBackground = 0xFFFAF0D8
};

constexpr ZaloPalette kLightHighContrast{
    .accent = 0xFF0050C8, .accentHover = 0xFF003A94, .accentTonal = 0xFFD6E6FF, .accentTonalText = 0xFF002A6B,
    .rail = 0xFF003C99, .chat = 0xFFD6D9DE, .surface = 0xFFF8F9FB, .elevatedSurface = 0xFFFFFFFF, .card = 0xFFFFFFFF,
    .text = 0xFF000000, .secondaryText = 0xFF1D2834, .border = 0x73000000, .bubbleMine = 0xFFE8F1FF,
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
    .rail = 0xFF005AE0, .chat = 0xFFDDE0E5, .surface = 0xFFF8F9FB, .elevatedSurface = 0xFFFFFFFF, .card = 0xFFFFFFFF,
    .text = 0xFF20252E, .secondaryText = 0xFF515865, .border = 0x1A000000, .bubbleMine = 0xFFECF4FF,
    .bubbleTheir = 0xFFFFFFFF, .hover = 0x0F000000, .selected = 0xFFE3EFFF, .pinned = 0xFFF0F2F5,
    .inputFill = 0xFFEBEEF2, .inputFillHover = 0xFFE3E7EC, .controlFill = 0xFFEAEEF4, .controlFillHover = 0xFFDFE5EE,
    .controlBorder = 0x2E000000, .mediaPlaceholder = 0xFFC0C6CE, .divider = 0x18000000, .placeholder = 0xFF565D69,
    .icon = 0xFF808893, .link = 0xFF005AE0, .focusRing = 0xFF0068FF, .railHover = 0x26000000, .railSelected = 0x40000000,
    .timestamp = 0x80000000, .uiAccent = 0xFF0068FF, .activeness = 0xFF0068FF, .uiLink = 0xFF0053D2,
    .reactionSurface = 0xFFFFFFFF, .inactiveSubtle = 0xFF737D8A, .inactiveDisabled = 0xFFDBDBDB, .activeDisabled = 0xFFADD1FF,
    .dropOverlay = 0xFFF0F7FF, .badge = 0xFFC31818, .success = 0xFF2B9A52, .errorBackground = 0xFFFBE4E4,
    .warningBackground = 0xFFFFF7E0
};

constexpr ZaloPalette kDarkStandard{
    .accent = 0xFF005AE0, .accentHover = 0xFF3384FF, .accentTonal = 0xFF00378A, .accentTonalText = 0xFF8FBFFF,
    .rail = 0xFF111317, .chat = 0xFF0E1115, .surface = 0xFF1F252C, .elevatedSurface = 0xFF2C323C, .card = 0xFF272D36,
    .text = 0xFFE8ECEF, .secondaryText = 0xFF9BA5B0, .border = 0x1AFFFFFF, .bubbleMine = 0xFF1F344D,
    .bubbleTheir = 0xFF272D36, .hover = 0x14FFFFFF, .selected = 0xFF1F344D, .pinned = 0xFF1A1F25,
    .inputFill = 0xFF0E1115, .inputFillHover = 0xFF1E232A, .controlFill = 0xFF1A1E24, .controlFillHover = 0xFF2C323C,
    .controlBorder = 0x1AFFFFFF, .mediaPlaceholder = 0xFF242931, .divider = 0x1AFFFFFF, .placeholder = 0xFF929CA7,
    .icon = 0xFF77818C, .link = 0xFF66A6FF, .focusRing = 0xFF3384FF, .railHover = 0x1AFFFFFF, .railSelected = 0x0DFFFFFF,
    .timestamp = 0x0DFFFFFF, .uiAccent = 0xFF0068FF, .activeness = 0xFF66A6FF, .uiLink = 0xFF66A6FF,
    .reactionSurface = 0xFF272D36, .inactiveSubtle = 0xFF6F7883, .inactiveDisabled = 0xFF333333, .activeDisabled = 0xFF00378A,
    .dropOverlay = 0xFF001029, .badge = 0xFFD63636, .success = 0xFF6ACD8B, .errorBackground = 0xFF3D1515,
    .warningBackground = 0xFF3A2F0A
};

constexpr ZaloPalette kDarkBlack{
    .accent = 0xFF005AE0, .accentHover = 0xFF3384FF, .accentTonal = 0xFF002C6E, .accentTonalText = 0xFF8FBFFF,
    .rail = 0xFF000000, .chat = 0xFF000000, .surface = 0xFF0E1014, .elevatedSurface = 0xFF1C2027, .card = 0xFF1A1E25,
    .text = 0xFFDEE1E4, .secondaryText = 0xFF969FA9, .border = 0x1FFFFFFF, .bubbleMine = 0xFF10294A,
    .bubbleTheir = 0xFF1A1E25, .hover = 0x14FFFFFF, .selected = 0xFF10294A, .pinned = 0xFF171A1F,
    .inputFill = 0xFF000000, .inputFillHover = 0xFF1C2027, .controlFill = 0xFF050607, .controlFillHover = 0xFF1C2027,
    .controlBorder = 0x1FFFFFFF, .mediaPlaceholder = 0xFF13161B, .divider = 0x1AFFFFFF, .placeholder = 0xFF88909B,
    .icon = 0xFF6E767F, .link = 0xFF66A6FF, .focusRing = 0xFF3384FF, .railHover = 0x1AFFFFFF, .railSelected = 0x0DFFFFFF,
    .timestamp = 0x14FFFFFF, .uiAccent = 0xFF0068FF, .activeness = 0xFF66A6FF, .uiLink = 0xFF66A6FF,
    .reactionSurface = 0xFF1A1E25, .inactiveSubtle = 0xFF6B7480, .inactiveDisabled = 0xFF2A2D31, .activeDisabled = 0xFF00306F,
    .dropOverlay = 0xFF000C20, .badge = 0xFFD63636, .success = 0xFF6ACD8B, .errorBackground = 0xFF2E0D0D,
    .warningBackground = 0xFF2B2306
};

constexpr ZaloPalette kDarkHighContrast{
    .accent = 0xFF0A5FE8, .accentHover = 0xFF3D85FF, .accentTonal = 0xFF0B3A80, .accentTonalText = 0xFFCFE2FF,
    .rail = 0xFF0A0B0D, .chat = 0xFF0A0C0F, .surface = 0xFF262A2F, .elevatedSurface = 0xFF3A4048, .card = 0xFF343940,
    .text = 0xFFFFFFFF, .secondaryText = 0xFFE4EBF4, .border = 0x59FFFFFF, .bubbleMine = 0xFF173A66,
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
    .text = 0xFFEAEFF3, .secondaryText = 0xFF9FABBC, .border = 0x1AFFFFFF, .bubbleMine = 0xFF21405E,
    .bubbleTheir = 0xFF233244, .hover = 0x14FFFFFF, .selected = 0xFF21405E, .pinned = 0xFF172230,
    .inputFill = 0xFF0B1420, .inputFillHover = 0xFF131D2B, .controlFill = 0xFF161F29, .controlFillHover = 0xFF283644,
    .controlBorder = 0x1FFFFFFF, .mediaPlaceholder = 0xFF202B36, .divider = 0x1AFFFFFF, .placeholder = 0xFF9DAABB,
    .icon = 0xFF7F8C9B, .link = 0xFF6BB1FF, .focusRing = 0xFF5294FF, .railHover = 0x1AFFFFFF, .railSelected = 0x14FFFFFF,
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
        return atmosphere ? tintLightBase(p->chat, acc, 0.06) : QColor::fromRgba(p->chat);
    }
    if (role == QLatin1String("bubbleMine")) {
        if (ownAccent) {
            if (atmosphere) {
                return compositeOver(QColor(acc.red(), acc.green(), acc.blue(), 24), QColor(Qt::white));
            }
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
    const auto& seeds = m_isDarkMode ? kDarkSenderSeeds : kLightSenderSeeds;
    const QColor surface = opaque(surfaceColor());
    const QColor card = opaque(cardBackgroundColor());
    const QColor chatBg = opaque(chatBackgroundColor());
    const QColor bubbleTheir = opaque(chatBubbleTheir());
    const QColor bubbleMine = opaque(chatBubbleMine());
    const QColor hoverSurface = compositeOver(hoverColor(), surface);
    const QColor hoverCard = compositeOver(hoverColor(), card);
    const QColor quoteHoverTheir = compositeOver(hoverColor(), bubbleTheir);
    const QColor quoteHoverMine = compositeOver(hoverColor(), bubbleMine);
    const QColor quoteSel = opaque(selectedColor());
    const double minRatio = highContrast ? 7.0 : 4.5;
    for (size_t i = 0; i < m_senderNameColors.size(); ++i) {
        QColor c = QColor::fromRgba(seeds[i]);
        for (const QColor& bg : {surface, card, chatBg, bubbleTheir, bubbleMine,
                                 hoverSurface, hoverCard, quoteHoverTheir, quoteHoverMine, quoteSel}) {
            c = ensureContrast(c, bg, minRatio, m_isDarkMode);
        }
        m_senderNameColors[i] = c;
    }
}

QColor ThemeManager::mixUntilContrast(const QColor& base, const QColor& ink, std::initializer_list<QColor> regions,
                                      double target) {
    return ThemeColorMath::mixUntilContrast(base, ink, regions, target);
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

QString ThemeManager::accentPresetSwatch(const QString& preset) const {
    return (preset == QLatin1String("custom") ? m_customAccent : accentPresetBaseColor(preset)).name();
}

QString ThemeManager::accentPresetLabel(const QString& preset, bool english) const {
    struct Label {
        const char* preset;
        const char* vi;
        const char* en;
    };
    static constexpr Label kLabels[] = {
        {"custom", "Tùy chọn", "Custom"}, {"sky", "Xanh da trời", "Sky"},   {"indigo", "Chàm", "Indigo"},
        {"teal", "Xanh ngọc", "Teal"},    {"emerald", "Lục bảo", "Emerald"}, {"amber", "Hổ phách", "Amber"},
        {"orange", "Cam", "Orange"},      {"rose", "Đỏ hoa hồng", "Rose"},  {"pink", "Hồng", "Pink"},
        {"violet", "Tím", "Violet"},      {"brown", "Nâu", "Brown"},        {"gray", "Xám", "Gray"},
    };
    for (const Label& label : kLabels) {
        if (preset == QLatin1String(label.preset)) return QString::fromUtf8(english ? label.en : label.vi);
    }
    return english ? QStringLiteral("Zalo Blue") : QStringLiteral("Xanh Zalo");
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
    return ThemeColorMath::contrastRatio(fg, bg);
}

double ThemeManager::oklabLightness(const QColor& color) {
    return ThemeColorMath::oklabLightness(color);
}

QColor ThemeManager::liftLightness(const QColor& color, double deltaL) {
    return ThemeColorMath::liftLightness(color, deltaL);
}

QColor ThemeManager::ensureContrast(const QColor& fg, const QColor& bg, double minRatio, bool preferLighter) {
    return ThemeColorMath::ensureContrast(fg, bg, minRatio, preferLighter);
}

QColor ThemeManager::paletteTint(QRgb base, double atmosphereRatio) const {
    if (m_themeMode == ZaloLight && m_lightVariant == LightAtmosphere) return tintLightBase(base, accentColor(), atmosphereRatio);
    return QColor::fromRgba(base);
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
    if (const ZaloPalette* p = zaloPalette()) return paletteTint(p->chat, 0.06);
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
    if (const ZaloPalette* p = zaloPalette()) return paletteTint(p->surface, 0.045);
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
    if (const ZaloPalette* p = zaloPalette()) return paletteTint(p->elevatedSurface, 0.015);
    if (m_isDarkMode) return liftLightness(cardBackgroundColor(), 0.04);
    return QColor(QStringLiteral("#FFFFFF"));
}

QColor ThemeManager::computeCardBackgroundColor() const {
    if (const ZaloPalette* p = zaloPalette()) return paletteTint(p->card, 0.015);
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
    return ensureContrast(fg.isValid() ? fg : (m_isDarkMode ? QColor("#E8ECEF") : QColor("#21252E")),
                          surf, 4.5, m_isDarkMode);
}

QColor ThemeManager::computeSecondaryTextColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->secondaryText);
    const QColor surf = surfaceColor();
    const QColor t = systemPaletteColor(QPalette::WindowText);
    const QColor c = t.isValid() ? QColor(t.red(), t.green(), t.blue(), 212)
                                 : (m_isDarkMode ? QColor("#9BA5B0") : QColor("#545B68"));
    return ensureContrast(c, surf, 4.5, m_isDarkMode);
}

QColor ThemeManager::mutedTextColor() const {
    return placeholderColor();
}

size_t ThemeManager::identityColorSlot(const QString& key) {
    uint32_t hash = 2166136261u;
    for (const QChar ch : key) {
        hash ^= uint32_t(ch.unicode());
        hash *= 16777619u;
    }
    return size_t(hash % kLightSenderSeeds.size());
}

QColor ThemeManager::senderNameColor(const QString& key) const {
    const QColor color = m_senderNameColors[identityColorSlot(key)];
    return color.isValid() ? color : secondaryTextColor();
}

QColor ThemeManager::avatarFillColor(const QString& key) const {
    if (key.isEmpty()) return inputFillHoverColor();
    return QColor::fromRgba(kLightSenderSeeds[identityColorSlot(key)]);
}

QColor ThemeManager::borderColor() const {
    if (m_popupBorderColor.isValid()) return m_popupBorderColor;
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->border);
    return m_isDarkMode ? QColor(255, 255, 255, 28) : QColor(0, 0, 0, 28);
}

QColor ThemeManager::chatBubbleMine() const {
    if (hasCustomAccent()) {
        const QColor acc = accentColor();
        if (!m_isDarkMode && m_themeMode == ZaloLight && m_lightVariant == LightAtmosphere) {
            return compositeOver(QColor(acc.red(), acc.green(), acc.blue(), 24), QColor(Qt::white));
        }
        return m_isDarkMode ? readableAccentTint(75, chatBackgroundColor()) : readableAccentTint(42, surfaceColor());
    }
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->bubbleMine);
    QColor acc = accentColor();
    return m_isDarkMode ? QColor(acc.red(), acc.green(), acc.blue(), 75)
                        : QColor(acc.red(), acc.green(), acc.blue(), 40);
}

QColor ThemeManager::computeChatBubbleTheir() const {
    if (const ZaloPalette* p = zaloPalette()) return paletteTint(p->bubbleTheir, 0.015);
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
        return readableAccentTint(m_isDarkMode ? 64 : 38, surfaceColor());
    }
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->selected);
    QColor acc = accentColor();
    return QColor(acc.red(), acc.green(), acc.blue(), m_isDarkMode ? 50 : 35);
}

QColor ThemeManager::pinnedColor() const {
    if (const ZaloPalette* p = zaloPalette()) return paletteTint(p->pinned, 0.06);
    return compositeOver(m_isDarkMode ? QColor(0, 0, 0, 45) : QColor(0, 0, 0, 8), surfaceColor());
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
    const QColor chrome = chatChromeColor();
    const int offset = highContrast ? 11 : 3;
    const auto shift = [offset](int channel) { return std::max(0, channel - offset); };
    return QColor(shift(chrome.red()), shift(chrome.green()), shift(chrome.blue()));
}

QColor ThemeManager::computeInputFillColor() const {
    if (const ZaloPalette* p = zaloPalette()) return paletteTint(p->inputFill, 0.08);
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
    if (const ZaloPalette* p = zaloPalette()) return paletteTint(p->inputFillHover, 0.11);
    return cardBackgroundColor();
}

QColor ThemeManager::controlFillColor() const {
    if (const ZaloPalette* p = zaloPalette()) return paletteTint(p->controlFill, 0.07);
    return m_isDarkMode ? inputFillColor() : surfaceColor();
}

QColor ThemeManager::controlFillHoverColor() const {
    if (const ZaloPalette* p = zaloPalette()) return paletteTint(p->controlFillHover, 0.10);
    if (m_isDarkMode) return inputFillHoverColor();
    return liftLightness(surfaceColor(), -0.02);
}

QColor ThemeManager::controlBorderColor() const {
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->controlBorder);
    if (m_isDarkMode) return borderColor();
    return QColor(0, 0, 0, 46);
}

QColor ThemeManager::mediaPlaceholderColor() const {
    if (const ZaloPalette* p = zaloPalette()) return paletteTint(p->mediaPlaceholder, 0.09);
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

QColor ThemeManager::readableLinkColor(const QColor& base) const {
    QColor out = base;
    for (const QColor& background : {surfaceColor(), cardBackgroundColor()}) out = ensureContrast(out, background, 4.5, m_isDarkMode);
    if (m_themeMode == SystemTheme) return out;
    for (const QColor& background : {selectedColor(), pinnedColor(), chatBackgroundColor(), chatBubbleMine()}) out = ensureContrast(out, background, 4.5, m_isDarkMode);
    return out;
}

QColor ThemeManager::readableAccentTint(int alpha, const QColor& background) const {
    QColor tint = accentColor();
    const QColor muted = mutedTextColor();
    for (int a = alpha; a > 12; a -= 4) {
        tint.setAlpha(a);
        const QColor fill = compositeOver(tint, background);
        if (contrastRatio(muted, fill) >= 4.5) return fill;
    }
    tint.setAlpha(12);
    return compositeOver(tint, background);
}

QColor ThemeManager::systemLinkColor() const {
    const QColor link = systemPaletteColor(QPalette::Link);
    return readableLinkColor(link.isValid() ? link : accentColor());
}

QColor ThemeManager::linkColor() const {
    if (hasCustomAccent()) return readableLinkColor(accentColor());
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->link);
    return systemLinkColor();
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
    return memoColor(ColorToken::UiLink, &ThemeManager::computeUiLinkColor);
}

QColor ThemeManager::dangerTextColor() const {
    return memoColor(ColorToken::DangerText, &ThemeManager::computeDangerTextColor);
}

QColor ThemeManager::successTextColor() const {
    return memoColor(ColorToken::SuccessText, &ThemeManager::computeSuccessTextColor);
}

QColor ThemeManager::computeUiLinkColor() const {
    if (hasCustomAccent()) return linkColor();
    if (const ZaloPalette* p = zaloPalette()) return QColor::fromRgba(p->uiLink);
    return systemLinkColor();
}

QColor ThemeManager::computeDangerTextColor() const {
    return readableLinkColor(badgeColor());
}

QColor ThemeManager::computeSuccessTextColor() const {
    return readableLinkColor(successColor());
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
