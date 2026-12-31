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

    Rectangle {
        id: reactPrev
        readonly property bool usable: !reactList.atXBeginning
        Layout.preferredWidth: Theme.dp(20)
        Layout.preferredHeight: Theme.dp(32)
        radius: Theme.dp(10)
        color: reactPrevMouse.containsMouse && usable ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
        opacity: usable ? 1.0 : 0.3
        ZIcon { anchors.centerIn: parent; name: "chevron_left"; size: 16; color: ThemeManager.secondaryTextColor }
        MouseArea {
            id: reactPrevMouse
            anchors.fill: parent
            hoverEnabled: true
            enabled: reactPrev.usable
            cursorShape: Qt.PointingHandCursor
            onClicked: stripWheel.glideBy(-3 * Theme.dp(34))
        }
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

    Rectangle {
        id: reactNext
        readonly property bool usable: !reactList.atXEnd
        Layout.preferredWidth: Theme.dp(20)
        Layout.preferredHeight: Theme.dp(32)
        radius: Theme.dp(10)
        color: reactNextMouse.containsMouse && usable ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
        opacity: usable ? 1.0 : 0.3
        ZIcon { anchors.centerIn: parent; name: "chevron_right"; size: 16; color: ThemeManager.secondaryTextColor }
        MouseArea {
            id: reactNextMouse
            anchors.fill: parent
            hoverEnabled: true
            enabled: reactNext.usable
            cursorShape: Qt.PointingHandCursor
            onClicked: stripWheel.glideBy(3 * Theme.dp(34))
        }
    }
}
