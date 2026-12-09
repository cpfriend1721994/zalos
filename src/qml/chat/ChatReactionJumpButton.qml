import QtQuick
import Zalos

Rectangle {
    id: root
    property int count: 0
    property string emoji: ""
    property bool shown: false
    property string tipText: I18n.t("Tới tin nhắn có cảm xúc chưa xem", "Go to unseen reactions")
    signal clicked()

    width: content.implicitWidth + Theme.dp(20)
    height: Theme.dp(38)
    radius: Theme.dp(19)
    color: ThemeManager.surfaceColor
    border.color: ThemeManager.borderColor
    border.width: 1
    visible: opacity > 0
    opacity: shown ? 1.0 : 0.0
    scale: shown ? (mouse.pressed ? 0.92 : (mouse.containsMouse ? 1.06 : 1.0)) : 0.6
    Behavior on opacity { NumberAnimation { duration: 160 } }
    Behavior on scale { NumberAnimation { duration: 160; easing.type: Easing.OutBack } }

    Row {
        id: content
        anchors.centerIn: parent
        spacing: Theme.dp(8)
        ZIcon { anchors.verticalCenter: parent.verticalCenter; name: "arrow_up"; size: 16; color: Theme.zaloBlue }
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 1
            height: Theme.dp(18)
            color: ThemeManager.dividerColor
        }
        Item {
            id: glyphBox
            anchors.verticalCenter: parent.verticalCenter
            width: Theme.dp(16)
            height: Theme.dp(16)
            readonly property bool isMentionGlyph: root.emoji === "@"
            Text {
                anchors.centerIn: parent
                text: root.emoji.length > 0 ? root.emoji : "❤️"
                textFormat: Text.PlainText
                font.family: glyphBox.isMentionGlyph
                             ? Theme.fontFamily
                             : (ThemeManager.emojiFontFamily.length > 0 ? ThemeManager.emojiFontFamily : Theme.fontFamily)
                font.pixelSize: glyphBox.isMentionGlyph ? Theme.fontBodyLarge : Theme.fontEmojiStrike
                font.weight: glyphBox.isMentionGlyph ? Font.Bold : Font.Normal
                color: glyphBox.isMentionGlyph ? Theme.zaloBlue : ThemeManager.textColor
                renderType: glyphBox.isMentionGlyph ? Text.NativeRendering : Text.QtRendering
                scale: glyphBox.isMentionGlyph ? 1.0 : (glyphBox.width / 36)
                smooth: true
                antialiasing: true
            }
        }
    }

    Rectangle {
        visible: root.count > 1
        anchors.right: parent.right
        anchors.rightMargin: -Theme.dp(4)
        anchors.bottom: parent.top
        anchors.bottomMargin: -Theme.dp(10)
        height: Theme.dp(18)
        width: Math.max(Theme.dp(18), countText.implicitWidth + Theme.dp(10))
        radius: Theme.dp(9)
        color: Theme.badgeRed
        Text {
            textFormat: Text.PlainText
            id: countText
            anchors.centerIn: parent
            text: root.count > 99 ? "99+" : TextUtils.numberText(root.count)
            color: "#FFFFFF"
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            font.weight: Font.DemiBold
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
        ZTip {
            shown: mouse.containsMouse
            openDelay: 400
            text: root.tipText
        }
    }
}
