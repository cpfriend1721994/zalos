pragma Singleton
pragma ComponentBehavior: Bound
import QtQuick
import Zalos

QtObject {
    id: root

    readonly property color zaloBlue: ThemeManager.accentColor
    readonly property color zaloBlueHover: ThemeManager.accentHoverColor
    readonly property color zaloBlueLight: ThemeManager.accentTonalColor
    readonly property color zaloBlueTonalText: ThemeManager.accentTonalTextColor
    readonly property color onlineGreen: ThemeManager.successColor
    readonly property color badgeRed: ThemeManager.badgeColor
    readonly property color goldStar: "#F5A623"

    readonly property color accent: ThemeManager.uiAccentColor
    readonly property color activeness: ThemeManager.activenessColor
    readonly property color inactiveSubtle: ThemeManager.inactiveSubtleColor
    readonly property color inactiveDisabled: ThemeManager.inactiveDisabledColor
    readonly property color activeDisabled: ThemeManager.activeDisabledColor
    readonly property color textOnColor: "#FFFFFF"
    readonly property color textOnColorSoft: "#D9FFFFFF"
    readonly property color clearColor: "transparent"
    readonly property color textOnWarning: "#1F1400"
    readonly property color warningColor: "#F59E0B"
    readonly property color logoPlate: "#FFFFFF"
    readonly property color linkColor: ThemeManager.uiLinkColor
    readonly property string linkStyle: "<style>a{color:" + ThemeManager.linkColorHex + ";text-decoration:none}</style>"
    readonly property color mediaPlaceholder: ThemeManager.mediaPlaceholderColor
    readonly property color mediaHover: "#33000000"
    readonly property color timestampPill: ThemeManager.timestampColor
    readonly property color reactionBackground: ThemeManager.reactionSurfaceColor
    readonly property color dropOverlay: ThemeManager.dropOverlayColor

    readonly property string fontFamily: ThemeManager.systemFontFamily !== "" ? ThemeManager.systemFontFamily : ThemeManager.appFontFamily
    readonly property real uiScale: ThemeManager.uiScale

    function dp(px: int): int {
        return px <= 0 ? 0 : Math.max(1, Math.round(px * root.uiScale));
    }

    readonly property int menuGap: root.dp(10)

    function emojiPx(px: int): int {
        return Math.max(12, Math.round(px * root.uiScale));
    }

    readonly property int fontMicro: Math.max(8, Math.round(9 * root.uiScale))
    readonly property int fontTiny: Math.max(8, Math.round(10 * root.uiScale))
    readonly property int fontCaption: Math.max(8, Math.round(11 * root.uiScale))
    readonly property int fontSmall: Math.max(9, Math.round(12 * root.uiScale))
    readonly property int fontBody: Math.max(10, Math.round(13 * root.uiScale))
    readonly property int fontBodyLarge: Math.max(11, Math.round(14 * root.uiScale))
    readonly property int fontSubtitle: Math.max(11, Math.round(15 * root.uiScale))
    readonly property int fontTitle: Math.max(12, Math.round(16 * root.uiScale))
    readonly property int fontTitleLarge: Math.max(13, Math.round(18 * root.uiScale))
    readonly property int fontHeadline: Math.max(14, Math.round(20 * root.uiScale))
    readonly property int fontEmojiPicker: emojiPx(22)
    readonly property int fontHero: Math.max(16, Math.round(24 * root.uiScale))
    readonly property int fontDisplay: Math.max(18, Math.round(28 * root.uiScale))
    readonly property int fontEmojiStrike: emojiPx(36)

    readonly property int railWidth: dp(64)
    readonly property int sidebarWidth: dp(358)

    readonly property int spacingTiny: dp(4)
    readonly property int spacingSmall: dp(8)
    readonly property int spacingMedium: dp(14)
    readonly property int spacingLarge: dp(20)

    readonly property int radiusSmall: dp(6)
    readonly property int radiusMedium: dp(10)
    readonly property int radiusLarge: dp(16)
    readonly property int radiusRound: 999

    readonly property int glassBlur: dp(2)
    readonly property color glassTint: ThemeManager.glassTintColor
}
