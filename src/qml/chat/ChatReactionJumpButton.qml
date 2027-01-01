pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ZSurface {
    id: root
    property int count: 0
    property string emoji: ""
    property bool shown: false
    property string tipText: I18n.t("Tới tin nhắn có cảm xúc chưa xem", "Go to unseen reactions")
    signal clicked()

    width: content.implicitWidth + Theme.dp20
    height: Theme.dp38
    radius: Theme.dp(19)
    visible: opacity > 0
    opacity: shown ? 1.0 : 0.0
    scale: shown ? (mouse.pressed ? 0.92 : (mouse.containsMouse ? 1.06 : 1.0)) : 0.6
    Behavior on opacity { NumberAnimation { duration: 160 * Theme.motion } }
    Behavior on scale { NumberAnimation { duration: 160 * Theme.motion; easing.type: Easing.OutBack } }

    Row {
        id: content
        anchors.centerIn: parent
        spacing: Theme.dp8
        ZIcon { anchors.verticalCenter: content.verticalCenter; name: "chevron_up"; size: 16; color: Theme.zaloBlue }
        Rectangle {
            antialiasing: true
            anchors.verticalCenter: content.verticalCenter
            width: 1
            height: Theme.dp18
            color: ThemeManager.dividerColor
        }
        Item {
            id: glyphBox
            anchors.verticalCenter: content.verticalCenter
            width: Theme.dp16
            height: Theme.dp16
            readonly property bool isMentionGlyph: root.emoji === "@"
            Text {
                anchors.centerIn: parent
                text: root.emoji !== "" ? root.emoji : "❤️"
                textFormat: Text.PlainText
                font.family: glyphBox.isMentionGlyph
                             ? Theme.fontFamily
                             : (ThemeManager.emojiFontFamily !== "" ? ThemeManager.emojiFontFamily : Theme.fontFamily)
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

    ZBadge {
        count: root.count
        visible: root.count > 1
        anchors.right: root.right
        anchors.rightMargin: -Theme.dp4
        anchors.bottom: root.top
        anchors.bottomMargin: -Theme.dp10
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
        ZLazyTip {
            host: mouse
            shown: mouse.containsMouse
            openDelay: 400
            text: root.tipText
        }
    }
}
