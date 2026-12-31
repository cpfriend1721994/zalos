pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: preview
    readonly property bool toolsOnTop: ZaloClient.settings.composerToolsOnTop
    readonly property bool ownOnLeft: ZaloClient.settings.ownMessageSide === "left"
    readonly property string backgroundMode: ZaloClient.settings.chatBackgroundMode
    readonly property string avatarSource: ZaloClient.currentConversationAvatar !== "" ? ZaloClient.currentConversationAvatar
                                                                                      : ZaloClient.currentUserAvatar
    readonly property string backgroundSource: preview.backgroundMode === "avatar" ? preview.avatarSource
        : (preview.backgroundMode === "custom" && ZaloClient.settings.chatBackgroundImage !== ""
           ? "file://" + ZaloClient.settings.chatBackgroundImage : "")
    readonly property real gutter: Theme.dp(14)
    readonly property real bubbleLeft: preview.gutter + Theme.dp(34)

    Layout.fillWidth: true
    implicitHeight: Theme.dp(156)
    radius: Theme.radiusMedium
    color: ThemeManager.chatBackgroundColor
    Accessible.role: Accessible.Graphic
    Accessible.name: I18n.t("Xem trước khung trò chuyện", "Chat preview")

    ZRoundedImage {
        id: backgroundImage
        objectName: "chatPreviewBackground"
        width: preview.width
        height: messageArea.height
        topOnly: true
        visible: preview.backgroundSource !== "" && backgroundImage.status === Image.Ready
        source: preview.backgroundSource
        radius: preview.radius
        opacity: ZaloClient.settings.chatBackgroundOpacity
        blur: Theme.glassBlur
        tint: preview.backgroundMode === "avatar" ? Theme.glassTint : "transparent"
        tintContrast: preview.backgroundMode === "avatar" ? 45 : 0
        errorGlyph: false
    }

    Item {
        id: messageArea
        width: preview.width
        height: preview.height - composerBar.height

        readonly property real blockTop: Math.round((messageArea.height - Theme.dp(80)) / 2)

        Rectangle {
            x: preview.gutter
            y: messageArea.blockTop
            width: Theme.dp(26)
            height: Theme.dp(26)
            radius: width / 2
            color: Theme.zaloBlue

            ZIcon {
                anchors.centerIn: parent
                name: "user"
                size: 16
                color: Theme.textOnColor
            }
        }

        Rectangle {
            id: peerBubble
            x: preview.bubbleLeft
            y: messageArea.blockTop
            width: Theme.dp(170)
            height: Theme.dp(38)
            radius: Theme.dp(10)
            color: ThemeManager.chatBubbleTheir

            Rectangle {
                x: Theme.dp(12)
                y: Theme.dp(11)
                width: Theme.dp(140)
                height: Theme.dp(5)
                radius: height / 2
                color: ThemeManager.placeholderColor
                opacity: 0.5
            }

            Rectangle {
                x: Theme.dp(12)
                y: Theme.dp(22)
                width: Theme.dp(92)
                height: Theme.dp(5)
                radius: height / 2
                color: ThemeManager.placeholderColor
                opacity: 0.5
            }

            Rectangle {
                x: peerBubble.width - width - Theme.dp(8)
                y: peerBubble.height - height / 2
                width: Theme.dp(24)
                height: Theme.dp(18)
                radius: height / 2
                color: ThemeManager.cardBackgroundColor
                border.width: 1
                border.color: ThemeManager.borderColor

                Text {
                    objectName: "chatPreviewReaction"
                    anchors.centerIn: parent
                    text: ZaloClient.settings.defaultReactionEmoji
                    textFormat: Text.PlainText
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.dp(11)
                    renderType: Text.NativeRendering
                }
            }
        }

        ZAvatar {
            objectName: "chatPreviewOwnAvatar"
            visible: preview.ownOnLeft
            x: preview.gutter
            y: messageArea.blockTop + Theme.dp(53)
            size: 26
            avatarUrl: ZaloClient.currentUserAvatar
            name: ZaloClient.currentUserName
        }

        Rectangle {
            objectName: "chatPreviewOwnBubble"
            x: preview.ownOnLeft ? preview.bubbleLeft : preview.width - width - preview.gutter
            y: messageArea.blockTop + Theme.dp(52)
            width: Theme.dp(130)
            height: Theme.dp(28)
            radius: Theme.dp(10)
            color: ThemeManager.chatBubbleMine

            Rectangle {
                x: Theme.dp(12)
                y: Theme.dp(12)
                width: Theme.dp(106)
                height: Theme.dp(5)
                radius: height / 2
                color: ThemeManager.placeholderColor
                opacity: 0.5
            }
        }
    }

    Rectangle {
        id: composerBar
        objectName: "chatPreviewComposer"
        y: preview.height - height
        width: preview.width
        height: preview.toolsOnTop ? Theme.dp(56) : Theme.dp(34)
        bottomLeftRadius: preview.radius
        bottomRightRadius: preview.radius
        color: ThemeManager.chatChromeColor

        Row {
            objectName: "chatPreviewTools"
            visible: preview.toolsOnTop
            x: preview.gutter
            y: Theme.dp(8)
            spacing: Theme.dp(14)

            ZIcon { name: "image"; size: 16; color: ThemeManager.secondaryTextColor }
            ZIcon { name: "clip"; size: 16; color: ThemeManager.secondaryTextColor }
            ZIcon { name: "contact_card"; size: 16; color: ThemeManager.secondaryTextColor }
            ZIcon { name: "bank"; size: 16; color: ThemeManager.secondaryTextColor }
            ZIcon { name: "edit"; size: 16; color: ThemeManager.secondaryTextColor }
        }

        Row {
            id: pickerIcons
            objectName: "chatPreviewPickers"
            x: quickEmoji.x - pickerIcons.width - Theme.dp(12)
            y: Math.round(quickEmoji.y + (quickEmoji.height - pickerIcons.height) / 2)
            spacing: Theme.dp(12)

            ZIcon { name: "sticker"; size: 16; color: ThemeManager.secondaryTextColor }
            ZIcon { visible: ZaloClient.settings.composerPickerSplit; name: "sticker_square"; size: 16; color: ThemeManager.secondaryTextColor }
            ZIcon { visible: ZaloClient.settings.composerPickerSplit; name: "gif"; size: 16; color: ThemeManager.secondaryTextColor }
        }

        ZIcon {
            visible: !preview.toolsOnTop
            x: preview.gutter
            y: Math.round((composerBar.height - height) / 2)
            name: "more_horiz"
            size: 16
            color: ThemeManager.secondaryTextColor
        }

        Rectangle {
            x: preview.toolsOnTop ? preview.gutter : preview.bubbleLeft
            y: Math.round(quickEmoji.y + (quickEmoji.height - height) / 2)
            width: Theme.dp(150)
            height: Theme.dp(5)
            radius: height / 2
            color: ThemeManager.placeholderColor
            opacity: 0.5
        }

        Text {
            id: quickEmoji
            objectName: "chatPreviewQuickEmoji"
            x: composerBar.width - width - preview.gutter
            y: Math.round(composerBar.height - Theme.dp(17) - height / 2)
            text: ZaloClient.settings.defaultReactionEmoji
            textFormat: Text.PlainText
            font.family: Theme.fontFamily
            font.pixelSize: Theme.dp(16)
            renderType: Text.NativeRendering
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: preview.radius
        color: "transparent"
        border.width: 1
        border.color: ThemeManager.borderColor
    }
}
