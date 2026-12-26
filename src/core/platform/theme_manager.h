#pragma once

#include "font_choice.h"

#include <array>
#include <functional>
#include <initializer_list>

#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

#include <QObject>
#include <QColor>
#include <QPalette>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QDBusVariant>
#include <QFileSystemWatcher>
#include <QTimer>

namespace Zalos::Core::Platform {

struct ZaloPalette;

class ThemeManager : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool isDarkMode READ isDarkMode WRITE setDarkMode NOTIFY darkModeChanged FINAL)
    Q_PROPERTY(int themeMode READ themeMode WRITE setThemeMode NOTIFY themeModeChanged FINAL)
    Q_PROPERTY(int lightVariant READ lightVariant WRITE setLightVariant NOTIFY themeVariantChanged FINAL)
    Q_PROPERTY(int darkVariant READ darkVariant WRITE setDarkVariant NOTIFY themeVariantChanged FINAL)
    Q_PROPERTY(QString accentPreset READ accentPreset WRITE setAccentPreset NOTIFY accentPresetChanged FINAL)
    Q_PROPERTY(QString customAccentHex READ customAccentHex NOTIFY accentPresetChanged FINAL)
    Q_PROPERTY(bool customAccentAdjusted READ customAccentAdjusted NOTIFY customAccentAdjustedChanged FINAL)
    Q_PROPERTY(QString systemFontFamily READ systemFontFamily WRITE setSystemFontFamily NOTIFY systemFontFamilyChanged FINAL)
    Q_PROPERTY(QString appFontFamily READ appFontFamily NOTIFY systemFontFamilyChanged FINAL)
    Q_PROPERTY(QString fontChoice READ fontChoice WRITE setFontChoice NOTIFY fontChoiceChanged FINAL)
    Q_PROPERTY(QString defaultFontFamily READ defaultFontFamily CONSTANT FINAL)
    Q_PROPERTY(QString desktopFontFamily READ desktopFontFamily NOTIFY desktopFontFamilyChanged FINAL)
    Q_PROPERTY(QColor systemAccentColor READ systemAccentColor NOTIFY systemAccentColorChanged FINAL)
    Q_PROPERTY(bool isWayland READ isWayland CONSTANT FINAL)
    Q_PROPERTY(bool isGtkEnvironment READ isGtkEnvironment CONSTANT FINAL)
    Q_PROPERTY(QColor railBackgroundColor READ railBackgroundColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(bool railIsLight READ railIsLight NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor railForegroundColor READ railForegroundColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor railIdleIconColor READ railIdleIconColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor railSurfaceTint READ railSurfaceTint NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor railSurfaceActiveTint READ railSurfaceActiveTint NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor chatBackgroundColor READ chatBackgroundColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor backgroundColor READ backgroundColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor surfaceColor READ surfaceColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor chatChromeColor READ chatChromeColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor titleBarColor READ titleBarColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor titleBarInactiveTextColor READ titleBarInactiveTextColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor elevatedSurfaceColor READ elevatedSurfaceColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor cardBackgroundColor READ cardBackgroundColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor textColor READ textColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor secondaryTextColor READ secondaryTextColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor borderColor READ borderColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor chatBubbleMine READ chatBubbleMine NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor chatBubbleTheir READ chatBubbleTheir NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor hoverColor READ hoverColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor hoverClearColor READ hoverClearColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor controlFillColor READ controlFillColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor controlFillHoverColor READ controlFillHoverColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor controlBorderColor READ controlBorderColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor popupBorderColor READ popupBorderColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor railDividerColor READ railDividerColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor mediaPlaceholderColor READ mediaPlaceholderColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor railHoverClearColor READ railHoverClearColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor selectedColor READ selectedColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor pinnedColor READ pinnedColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor pinnedHoverColor READ pinnedHoverColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor pinBarColor READ pinBarColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor inputFillColor READ inputFillColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor inputFillHoverColor READ inputFillHoverColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor dividerColor READ dividerColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor placeholderColor READ placeholderColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor iconColor READ iconColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor accentColor READ accentColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor accentHoverColor READ accentHoverColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor accentTonalColor READ accentTonalColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor accentWashColor READ accentWashColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor accentTonalTextColor READ accentTonalTextColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor buttonFillColor READ buttonFillColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor buttonHoverColor READ buttonHoverColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor buttonTextColor READ buttonTextColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor selectionTextColor READ selectionTextColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(bool systemButtonStyle READ hasSystemButtonColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor disabledButtonFillColor READ disabledButtonFillColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor disabledButtonTextColor READ disabledButtonTextColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor secondaryButtonFillColor READ secondaryButtonFillColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor secondaryButtonHoverColor READ secondaryButtonHoverColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor secondaryButtonBorderColor READ secondaryButtonBorderColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor secondaryButtonTextColor READ secondaryButtonTextColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor tonalButtonFillColor READ tonalButtonFillColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor tonalButtonHoverColor READ tonalButtonHoverColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor tonalButtonTextColor READ tonalButtonTextColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor linkColor READ linkColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor focusRingColor READ focusRingColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor badgeColor READ badgeColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor successColor READ successColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor errorBackgroundColor READ errorBackgroundColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor warningBackgroundColor READ warningBackgroundColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor infoBackgroundColor READ infoBackgroundColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QVariantMap systemPreview READ systemPreview NOTIFY systemPreviewChanged FINAL)
    Q_PROPERTY(QColor timestampColor READ timestampColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QString emojiFontFamily READ emojiFontFamily CONSTANT FINAL)
    Q_PROPERTY(QColor uiAccentColor READ uiAccentColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor activenessColor READ activenessColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor uiLinkColor READ uiLinkColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QString linkColorHex READ uiLinkColorHex NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor reactionSurfaceColor READ reactionSurfaceColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor inactiveSubtleColor READ inactiveSubtleColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor inactiveDisabledColor READ inactiveDisabledColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor activeDisabledColor READ activeDisabledColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor dropOverlayColor READ dropOverlayColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor dangerHoverColor READ dangerHoverColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor railActiveButtonColor READ railActiveButtonColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor railActiveHoverColor READ railActiveHoverColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor railButtonHoverColor READ railButtonHoverColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor railButtonPressedColor READ railButtonPressedColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor warningTintColor READ warningTintColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor glassTintColor READ glassTintColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor surfaceAlpha55Color READ surfaceAlpha55Color NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor surfaceAlpha90Color READ surfaceAlpha90Color NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor surfaceAlpha96Color READ surfaceAlpha96Color NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor textAlpha10Color READ textAlpha10Color NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor accentLighterColor READ accentLighterColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor successLighterColor READ successLighterColor NOTIFY themeColorsChanged FINAL)
    Q_PROPERTY(QColor systemPreviewSurfaceColor READ systemPreviewSurfaceColor NOTIFY systemPreviewChanged FINAL)
    Q_PROPERTY(QColor systemPreviewRailColor READ systemPreviewRailColor NOTIFY systemPreviewChanged FINAL)
    Q_PROPERTY(QColor systemPreviewChatColor READ systemPreviewChatColor NOTIFY systemPreviewChanged FINAL)
    Q_PROPERTY(QColor systemPreviewBubbleMineColor READ systemPreviewBubbleMineColor NOTIFY systemPreviewChanged FINAL)
    Q_PROPERTY(QColor lightPreviewSurfaceColor READ lightPreviewSurfaceColor NOTIFY previewColorsChanged FINAL)
    Q_PROPERTY(QColor lightPreviewRailColor READ lightPreviewRailColor NOTIFY previewColorsChanged FINAL)
    Q_PROPERTY(QColor lightPreviewChatColor READ lightPreviewChatColor NOTIFY previewColorsChanged FINAL)
    Q_PROPERTY(QColor lightPreviewBubbleMineColor READ lightPreviewBubbleMineColor NOTIFY previewColorsChanged FINAL)
    Q_PROPERTY(QColor darkPreviewSurfaceColor READ darkPreviewSurfaceColor NOTIFY previewColorsChanged FINAL)
    Q_PROPERTY(QColor darkPreviewRailColor READ darkPreviewRailColor NOTIFY previewColorsChanged FINAL)
    Q_PROPERTY(QColor darkPreviewChatColor READ darkPreviewChatColor NOTIFY previewColorsChanged FINAL)
    Q_PROPERTY(QColor darkPreviewBubbleMineColor READ darkPreviewBubbleMineColor NOTIFY previewColorsChanged FINAL)
    Q_PROPERTY(qreal uiScale READ uiScale NOTIFY uiScaleChanged FINAL)
    Q_PROPERTY(int effectiveInterfaceScale READ effectiveInterfaceScale NOTIFY uiScaleChanged FINAL)
    Q_PROPERTY(QStringList titleBarLeftButtons READ titleBarLeftButtons NOTIFY windowButtonLayoutChanged FINAL)
    Q_PROPERTY(QStringList titleBarRightButtons READ titleBarRightButtons NOTIFY windowButtonLayoutChanged FINAL)

public:
    struct WindowButtonLayout {
        QStringList left;
        QStringList right;
    };

    static inline ThemeManager* s_instance = nullptr;
    enum ThemeMode {
        ZaloLight = 0,
        ZaloDark = 1,
        SystemTheme = 2
    };
    Q_ENUM(ThemeMode)
    enum LightVariant {
        LightStandard = 0,
        LightSoft = 1,
        LightHighContrast = 2,
        LightAtmosphere = 3
    };
    Q_ENUM(LightVariant)
    enum DarkVariant {
        DarkStandard = 0,
        DarkBlack = 1,
        DarkHighContrast = 2,
        DarkMidnight = 3
    };
    Q_ENUM(DarkVariant)

    explicit ThemeManager(QObject* parent = nullptr);

    bool isDarkMode() const { return m_isDarkMode; }
    Q_INVOKABLE void setDarkMode(bool dark);

    int themeMode() const { return m_themeMode; }
    Q_INVOKABLE void setThemeMode(int mode);

    int lightVariant() const { return m_lightVariant; }
    int darkVariant() const { return m_darkVariant; }
    Q_INVOKABLE void setLightVariant(int variant);
    Q_INVOKABLE void setDarkVariant(int variant);
    QString accentPreset() const { return m_accentPreset; }
    Q_INVOKABLE void setAccentPreset(const QString& preset);
    QString customAccentHex() const { return m_customAccent.name(QColor::HexRgb); }
    bool customAccentAdjusted() const;
    Q_INVOKABLE bool setCustomAccent(const QString& hex);
    Q_INVOKABLE QString hexFromHsv(qreal h, qreal s, qreal v) const;
    Q_INVOKABLE qreal hueOfHex(const QString& hex) const;
    Q_INVOKABLE qreal saturationOfHex(const QString& hex) const;
    Q_INVOKABLE qreal valueOfHex(const QString& hex) const;
    QColor presetBaseColor() const;
    QColor presetColorOn(const QColor& surface, bool dark) const;
    static QString normalizeAccentPreset(const QString& preset);
    static int normalizeLightVariant(int variant);
    static int normalizeDarkVariant(int variant);
    Q_INVOKABLE QColor previewColor(int mode, int variant, const QString& role) const;
    QVariantMap systemPreview() const;
    Q_INVOKABLE QColor systemPreviewColor(const QString& role) const;
    Q_INVOKABLE bool systemPreviewDark() const;
    Q_INVOKABLE QString uiLinkColorHex() const;

    QString systemFontFamily() const { return m_systemFontFamily; }
    QString appFontFamily() const;
    Q_INVOKABLE void setSystemFontFamily(const QString& family);
    static QString desktopFontChoice() { return desktopFontChoiceKey(); }
    QString fontChoice() const { return m_fontChoice; }
    void setFontChoice(const QString& choice);
    QString defaultFontFamily() const { return fallbackUiFamily(); }
    QString emojiFontFamily() const { return registerEmojiFallbackFont(); }
    QString desktopFontFamily() const { return m_desktopFontFamily; }
    Q_INVOKABLE QStringList availableFontFamilies();
    static QString baseFontFamily(const QString& family, const QStringList& installed);
    static QString familyFromFontSpec(const QString& spec);
    static QString registerEmojiFallbackFont();
    static QString fallbackUiFamily();
    static QString installedFamilyName(const QString& family);
    static bool isEmojiOrSymbolFamily(const QString& family);
    static bool isUsableUiFamily(const QString& family);
    static QString chooseUiFont(const QStringList& specs, const std::function<bool(const QString&)>& usable,
                                const QString& fallback);
    static void applyEmojiFallbackToFamily(const QString& family);
    static constexpr int kMinInterfaceScale = 80;
    static constexpr int kMaxInterfaceScale = 150;
    static constexpr int kInterfaceScaleStep = 5;
    static int normalizeScalePercent(int pct);

    qreal uiScale() const { return m_uiScale; }
    int effectiveInterfaceScale() const { return m_effectiveScale; }
    Q_INVOKABLE void setInterfaceScalePercent(int pct);
    QStringList titleBarLeftButtons() const { return m_titleBarLeftButtons; }
    QStringList titleBarRightButtons() const { return m_titleBarRightButtons; }

    static double contrastRatio(const QColor& fg, const QColor& bg);
    static constexpr double kPopupBorderContrast = 1.4;
    static constexpr double kPopupBorderContrastHigh = 3.0;
    static constexpr double kRailDividerContrast = 1.6;
    static constexpr double kRailDividerContrastHigh = 3.0;
    static double oklabLightness(const QColor& color);
    static QColor liftLightness(const QColor& color, double deltaL);
    static QColor ensureContrast(const QColor& fg, const QColor& bg, double minRatio, bool preferLighter);

    QColor systemAccentColor() const { return m_systemAccentColor; }

    bool isWayland() const;
    bool isGtkEnvironment() const;

    QColor railBackgroundColor() const;
    bool railIsLight() const;
    QColor railForegroundColor() const;
    QColor railIdleIconColor() const;
    QColor railSurfaceTint() const;
    QColor railSurfaceActiveTint() const;
    QColor chatBackgroundColor() const;
    QColor backgroundColor() const;
    QColor surfaceColor() const;
    QColor chatChromeColor() const;
    QColor titleBarColor() const;
    QColor titleBarInactiveTextColor() const;
    QColor elevatedSurfaceColor() const;
    QColor cardBackgroundColor() const;
    QColor textColor() const;
    QColor secondaryTextColor() const;
    QColor borderColor() const;
    QColor chatBubbleMine() const;
    QColor chatBubbleTheir() const;
    QColor hoverColor() const;
    QColor hoverClearColor() const { QColor c = hoverColor(); c.setAlpha(0); return c; }
    QColor railHoverClearColor() const { QColor c = railHoverColor(); c.setAlpha(0); return c; }
    QColor selectedColor() const;
    QColor pinnedColor() const;
    QColor pinnedHoverColor() const;
    QColor pinBarColor() const;
    QColor inputFillColor() const;
    QColor inputFillHoverColor() const;
    QColor controlFillColor() const;
    QColor controlFillHoverColor() const;
    QColor controlBorderColor() const;
    QColor popupBorderColor() const { return m_popupBorderColor; }
    QColor railDividerColor() const { return m_railDividerColor; }
    QColor mediaPlaceholderColor() const;
    QColor dividerColor() const;
    QColor placeholderColor() const;
    QColor iconColor() const;
    QColor accentColor() const;
    bool hasSystemButtonColor() const;
    QColor buttonFillColor() const;
    QColor buttonHoverColor() const;
    QColor buttonTextColor() const;
    QColor selectionTextColor() const;
    QColor disabledButtonFillColor() const;
    QColor disabledButtonTextColor() const;
    QColor secondaryButtonFillColor() const;
    QColor secondaryButtonHoverColor() const;
    QColor secondaryButtonBorderColor() const;
    QColor secondaryButtonTextColor() const;
    QColor tonalButtonFillColor() const;
    QColor tonalButtonHoverColor() const;
    QColor tonalButtonTextColor() const;
    QColor accentHoverColor() const;
    QColor accentTonalColor() const;
    QColor accentWashColor() const;
    QColor accentTonalTextColor() const;
    QColor linkColor() const;
    QColor focusRingColor() const;
    QColor badgeColor() const;
    QColor successColor() const;
    QColor errorBackgroundColor() const;
    QColor warningBackgroundColor() const;
    QColor infoBackgroundColor() const;
    QColor railHoverColor() const;
    QColor timestampColor() const;

    QColor uiAccentColor() const;
    QColor activenessColor() const;
    QColor uiLinkColor() const;
    QColor reactionSurfaceColor() const;
    QColor inactiveSubtleColor() const;
    QColor inactiveDisabledColor() const;
    QColor activeDisabledColor() const;
    QColor dropOverlayColor() const;
    QColor dangerHoverColor() const { return m_dangerHoverColor; }
    QColor railActiveButtonColor() const { return m_railActiveButtonColor; }
    QColor railActiveHoverColor() const { return m_railActiveHoverColor; }
    QColor railButtonHoverColor() const { return m_railButtonHoverColor; }
    QColor railButtonPressedColor() const { return m_railButtonPressedColor; }
    QColor warningTintColor() const { return m_warningTintColor; }
    QColor glassTintColor() const;
    QColor surfaceAlpha55Color() const;
    QColor surfaceAlpha90Color() const;
    QColor surfaceAlpha96Color() const;
    QColor textAlpha10Color() const;
    QColor accentLighterColor() const;
    QColor successLighterColor() const;
    QColor systemPreviewSurfaceColor() const;
    QColor systemPreviewRailColor() const;
    QColor systemPreviewChatColor() const;
    QColor systemPreviewBubbleMineColor() const;
    QColor lightPreviewSurfaceColor() const { return m_lightPreviewSurfaceColor; }
    QColor lightPreviewRailColor() const { return m_lightPreviewRailColor; }
    QColor lightPreviewChatColor() const { return m_lightPreviewChatColor; }
    QColor lightPreviewBubbleMineColor() const { return m_lightPreviewBubbleMineColor; }
    QColor darkPreviewSurfaceColor() const { return m_darkPreviewSurfaceColor; }
    QColor darkPreviewRailColor() const { return m_darkPreviewRailColor; }
    QColor darkPreviewChatColor() const { return m_darkPreviewChatColor; }
    QColor darkPreviewBubbleMineColor() const { return m_darkPreviewBubbleMineColor; }

    static bool isGtkDesktop(const QString& desktopEnv);
    static QPalette adwaitaPalette(bool dark);
    static QPalette buildAdwaitaPalette(bool dark);
    static QString gtkFontFromSettingsIni(const QByteArray& content);
    static QString gtkDecorationLayoutFromSettingsIni(const QByteArray& content);
    static WindowButtonLayout parseWindowButtonLayout(const QString& spec);
    static bool kdeDarkFromGlobals(const QByteArray& content, bool* known);
    static QColor kdeAccentFromGlobals(const QByteArray& content);
    static bool gtkDarkFromSettingsIni(const QByteArray& content, bool* known);
    static bool portalColorSchemeFromVariant(const QVariant& raw, bool* known);
    static QColor portalAccentFromVariant(const QVariant& raw);
    static bool paletteIsDark(const QPalette& pal);
    static QString resolveFontSpecForTesting(const QString& spec);
    void setSystemPaletteForTesting(const QPalette& pal) {
        m_systemPalette = pal;
        m_hasExplicitSystemPalette = true;
        m_systemIsDark = paletteIsDark(pal);
        if (m_themeMode == 2) {
            m_isDarkMode = m_systemIsDark;
            syncApplicationPalette();
            notifyThemeColorsChanged();
        }
        refreshSystemPreview();
    }
    void setGtkEnvironmentForTesting(bool on) {
        if (m_isGtkEnv == on) return;
        m_isGtkEnv = on;
        if (m_themeMode == 2) {
            syncApplicationPalette();
            notifyThemeColorsChanged();
        }
        refreshSystemPreview();
    }
    void setWindowButtonLayoutForTesting(const QString& spec);

signals:
    void darkModeChanged(bool isDark);
    void themeModeChanged(int mode);
    void themeVariantChanged();
    void accentPresetChanged();
    void customAccentAdjustedChanged();
    void themeColorsChanged();
    void systemPreviewChanged();
    void previewColorsChanged();
    void systemFontFamilyChanged(const QString& family);
    void fontChoiceChanged();
    void desktopFontFamilyChanged();
    void systemAccentColorChanged(const QColor& color);
    void uiScaleChanged();
    void windowButtonLayoutChanged();
    void lookChanged();

public slots:
    void detectGnomeOrPortalTheme();
    void detectSystemAccentColor();
    void onPortalSettingChanged(const QString& ns, const QString& key);
    void onPortalSettingChanged(const QString& ns, const QString& key, const QDBusVariant& value);

private:
    void initSystemThemeDetection();
    void detectKdeTheme();
    const QByteArray& kdeGlobals();
    void watchKdeGlobals();
    void watchGtkConfigs();
    bool adwaitaStyleActive() const;
    bool gnomeStyleActive() const;
    QColor adwaitaAccentTextColor(const QColor& accent) const;
    void detectSystemFont();
    void detectWindowButtonLayout();
    void applyWindowButtonLayout(const QString& spec, bool persist);
    void applyDetectedFont(const QString& family);
    void applyFontChoice();
    bool followsDesktopFont() const { return m_fontChoice == desktopFontChoice(); }
    void applySystemAccentColor(const QColor& detectedAccent);
    void applyPortalDarkMode(bool dark);
    bool fallbackLocalDarkMode();
    void syncApplicationPalette();
    QVariantMap computeSystemPreview() const;
    void refreshSystemPreview();
    void refreshThemeTokens();
    static QColor mixUntilContrast(const QColor& base, const QColor& ink, std::initializer_list<QColor> regions, double target);
    void notifyThemeColorsChanged();
    void refreshPreviewColors();
    void refreshAccentAdjusted();
    void recomputeUiScale();
    QColor systemPaletteColor(QPalette::ColorRole role) const;
    const ZaloPalette* zaloPalette() const;
    bool hasCustomAccent() const;

    enum class ColorToken : quint8 {
        Accent, Surface, ChatBackground, CardBackground, InputFill,
        Text, SecondaryText, Placeholder, AccentTonalText, RailBackground,
        RailForeground, ChatBubbleTheir, SelectionText, ButtonText, SecondaryButtonText,
        TonalButtonText, DisabledButtonText,
        Count
    };
    struct ColorMemo {
        int themeMode{-1};
        int lightVariant{0};
        int darkVariant{0};
        bool dark{false};
        bool gtk{false};
        bool explicitPalette{false};
        QColor systemAccent;
        QColor customAccent;
        QString accentPreset;
        QPalette systemPalette;
        std::array<QColor, size_t(ColorToken::Count)> colors;
    };
    void syncColorMemo() const;
    QColor memoColor(ColorToken token, QColor (ThemeManager::*compute)() const) const;
    QColor computeAccentColor() const;
    QColor computeSurfaceColor() const;
    QColor computeChatBackgroundColor() const;
    QColor computeCardBackgroundColor() const;
    QColor computeInputFillColor() const;
    QColor computeTextColor() const;
    QColor computeSecondaryTextColor() const;
    QColor computePlaceholderColor() const;
    QColor computeAccentTonalTextColor() const;
    QColor computeRailBackgroundColor() const;
    QColor computeRailForegroundColor() const;
    QColor computeChatBubbleTheir() const;
    QColor computeSelectionTextColor() const;
    QColor computeButtonTextColor() const;
    QColor computeSecondaryButtonTextColor() const;
    QColor computeTonalButtonTextColor() const;
    QColor computeDisabledButtonTextColor() const;

    int m_themeMode{2};
    int m_lightVariant{LightStandard};
    int m_darkVariant{DarkStandard};
    QString m_accentPreset{QStringLiteral("blue")};
    QColor m_customAccent{QStringLiteral("#0068FF")};
    bool m_accentAdjusted{false};
    bool m_isDarkMode{false};
    bool m_systemIsDark{false};
    mutable ColorMemo m_colorMemo;
    mutable QVariantMap m_systemPreview;
    QColor m_dangerHoverColor;
    QColor m_popupBorderColor;
    QColor m_railDividerColor;
    QColor m_railActiveButtonColor;
    QColor m_railActiveHoverColor;
    QColor m_railButtonHoverColor;
    QColor m_railButtonPressedColor;
    QColor m_warningTintColor{0xF5, 0x9E, 0x0B, 51};
    QColor m_lightPreviewSurfaceColor;
    QColor m_lightPreviewRailColor;
    QColor m_lightPreviewChatColor;
    QColor m_lightPreviewBubbleMineColor;
    QColor m_darkPreviewSurfaceColor;
    QColor m_darkPreviewRailColor;
    QColor m_darkPreviewChatColor;
    QColor m_darkPreviewBubbleMineColor;
    bool m_isGtkEnv{false};
    bool m_hasExplicitSystemPalette{false};
    QColor m_systemAccentColor;
    QPalette m_systemPalette;
    QString m_systemFontFamily;
    QString m_fontChoice;
    QString m_desktopFontFamily;
    QStringList m_availableFontFamilies;
    QStringList m_titleBarLeftButtons;
    QStringList m_titleBarRightButtons{QStringLiteral("minimize"), QStringLiteral("maximize"), QStringLiteral("close")};
    int m_configuredScale{100};
    int m_effectiveScale{100};
    qreal m_uiScale{1.0};
    QFileSystemWatcher* m_kdeWatcher{nullptr};
    QTimer m_kdeDebounce;
    QByteArray m_kdeGlobals;
    bool m_kdeGlobalsLoaded{false};
    QFileSystemWatcher* m_gtkWatcher{nullptr};
    QTimer m_gtkDebounce;
};

}
