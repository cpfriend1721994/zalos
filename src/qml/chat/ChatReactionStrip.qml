pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

RowLayout {
    id: reactionStrip
    required property string msgId
    signal picked()

    Layout.fillWidth: true
    spacing: 0

    ZSideWheel { id: stripWheel; list: reactList }

    component GlideButton: ZIconButton {
        id: glide
        Layout.preferredWidth: Theme.dp(20)
        Layout.preferredHeight: Theme.dp(32)
        activeFocusOnTab: false
        opacity: glide.enabled ? 1.0 : 0.3
        radius: Theme.dp(10)
        iconSize: 16
        iconColor: ThemeManager.secondaryTextColor
        pressTint: false
        pressedScale: 1.0
    }

    GlideButton {
        enabled: !reactList.atXBeginning
        iconName: "chevron_left"
        onClicked: stripWheel.glideBy(-3 * Theme.dp(34))
    }

    ListView {
        id: reactList
        objectName: "reactionStripList"
        Layout.preferredWidth: 6 * Theme.dp(34)
        Layout.preferredHeight: Theme.dp(32)
        orientation: ListView.Horizontal
        clip: true
        spacing: Theme.dp(2)
        boundsBehavior: Flickable.StopAtBounds
        model: ZaloClient.reactionBoard.options()
        delegate: Rectangle {
            id: reactItem
            ReactionOptionView {
                id: reactView
                source: reactItem.modelData
            }
            required property var modelData
            width: Theme.dp(32)
            height: Theme.dp(32)
            radius: width / 2
            color: reactMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
            Text { anchors.centerIn: parent; text: reactView.emoji; font.family: Theme.fontFamily; font.pixelSize: Theme.fontTitle }
            MouseArea {
                id: reactMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: { ZaloClient.reactionBoard.react(reactionStrip.msgId, reactView.key); reactionStrip.picked(); }
            }
        }
    }

    GlideButton {
        enabled: !reactList.atXEnd
        iconName: "chevron_right"
        onClicked: stripWheel.glideBy(3 * Theme.dp(34))
    }
}
