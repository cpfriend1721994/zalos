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
        Layout.preferredWidth: Theme.dp20
        Layout.preferredHeight: Theme.dp32
        activeFocusOnTab: false
        opacity: glide.enabled ? 1.0 : 0.3
        radius: Theme.dp10
        iconSize: 16
        iconColor: ThemeManager.secondaryTextColor
        pressTint: false
        pressedScale: 1.0
    }

    GlideButton {
        enabled: !reactList.atXBeginning
        iconName: "chevron_left"
        onClicked: stripWheel.glideBy(-3 * Theme.dp34)
    }

    ListView {
        id: reactList
        objectName: "reactionStripList"
        Layout.preferredWidth: 6 * Theme.dp34
        Layout.preferredHeight: Theme.dp32
        orientation: ListView.Horizontal
        clip: true
        spacing: Theme.dp2
        boundsBehavior: Flickable.StopAtBounds
        model: ZaloClient.reactionBoard.options()
        delegate: ZTile {
            id: reactItem
            ReactionOptionView {
                id: reactView
                source: reactItem.modelData
            }
            required property var modelData
            width: Theme.dp32
            height: Theme.dp32
            radius: width / 2
            text: reactView.emoji
            fontPx: Theme.fontTitle
            onClicked: { ZaloClient.reactionBoard.react(reactionStrip.msgId, reactView.key); reactionStrip.picked(); }
        }
    }

    GlideButton {
        enabled: !reactList.atXEnd
        iconName: "chevron_right"
        onClicked: stripWheel.glideBy(3 * Theme.dp34)
    }
}
