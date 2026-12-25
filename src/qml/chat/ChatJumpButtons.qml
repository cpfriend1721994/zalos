pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: jumpButtonsLayer
    z: 10
    anchors.fill: parent
    required property int messageCount
    required property real listHeight
    required property real distanceToEnd
    required property int newBelow
    signal jumpToBottomRequested()
    signal mentionJumpRequested(msgId: string)
    signal reactionJumpRequested()

    component JumpSlot: Loader {
        id: slot
        required property bool wanted
        readonly property bool shown: slot.wanted && slot.status === Loader.Ready
        active: false
        onWantedChanged: if (slot.wanted) slot.active = true
        Component.onCompleted: if (slot.wanted) slot.active = true
        Timer {
            interval: 240
            running: slot.active && !slot.wanted
            onTriggered: slot.active = false
        }
    }

    JumpSlot {
        id: jumpDownSlot
        anchors.right: jumpButtonsLayer.right
        anchors.bottom: jumpButtonsLayer.bottom
        anchors.rightMargin: 16
        anchors.bottomMargin: 14
        wanted: jumpButtonsLayer.messageCount > 0 && jumpButtonsLayer.distanceToEnd > Math.max(160, jumpButtonsLayer.listHeight * 0.35)
        sourceComponent: ChatJumpDownButton {
            newCount: jumpButtonsLayer.newBelow
            shown: jumpDownSlot.shown
            onClicked: jumpButtonsLayer.jumpToBottomRequested()
        }
    }

    JumpSlot {
        id: mentionJumpSlot
        anchors.right: jumpButtonsLayer.right
        anchors.bottom: jumpButtonsLayer.bottom
        anchors.rightMargin: 16
        anchors.bottomMargin: (jumpDownSlot.wanted ? 14 + jumpDownSlot.height + 18 : 14)
                              + (reactionJumpSlot.wanted ? reactionJumpSlot.height + 12 : 0)
        wanted: jumpButtonsLayer.messageCount > 0 && ZaloClient.currentMentionIds.length > 0
        sourceComponent: ChatReactionJumpButton {
            objectName: "mentionJumpButton"
            count: ZaloClient.currentMentionIds.length
            emoji: "@"
            tipText: I18n.t("Tới tin nhắn nhắc đến bạn", "Go to messages that mention you")
            shown: mentionJumpSlot.shown
            onClicked: {
                const id = ZaloClient.currentMentionIds[0];
                jumpButtonsLayer.mentionJumpRequested(id);
                ZaloClient.consumeMention(id);
            }
        }
    }

    JumpSlot {
        id: reactionJumpSlot
        anchors.right: jumpButtonsLayer.right
        anchors.bottom: jumpButtonsLayer.bottom
        anchors.rightMargin: 16
        anchors.bottomMargin: jumpDownSlot.wanted ? 14 + jumpDownSlot.height + 18 : 14
        wanted: jumpButtonsLayer.messageCount > 0 && ZaloClient.currentUnreadReactionCount > 0
        sourceComponent: ChatReactionJumpButton {
            count: ZaloClient.currentUnreadReactionCount
            emoji: ZaloClient.currentUnreadReactionIcon
            shown: reactionJumpSlot.shown
            onClicked: jumpButtonsLayer.reactionJumpRequested()
        }
    }
}
