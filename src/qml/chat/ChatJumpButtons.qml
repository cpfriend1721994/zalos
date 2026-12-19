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

    ChatJumpDownButton {
        id: jumpDownButton
        anchors.right: jumpButtonsLayer.right
        anchors.bottom: jumpButtonsLayer.bottom
        anchors.rightMargin: 16
        anchors.bottomMargin: 14
        newCount: jumpButtonsLayer.newBelow
        shown: jumpButtonsLayer.messageCount > 0 && jumpButtonsLayer.distanceToEnd > Math.max(160, jumpButtonsLayer.listHeight * 0.35)
        onClicked: jumpButtonsLayer.jumpToBottomRequested()
    }

    ChatReactionJumpButton {
        id: mentionJumpButton
        objectName: "mentionJumpButton"
        anchors.right: jumpButtonsLayer.right
        anchors.bottom: jumpButtonsLayer.bottom
        anchors.rightMargin: 16
        anchors.bottomMargin: (jumpDownButton.shown ? 14 + jumpDownButton.height + 18 : 14)
                              + (reactionJumpButton.shown ? reactionJumpButton.height + 12 : 0)
        count: ZaloClient.currentMentionIds.length
        emoji: "@"
        tipText: I18n.t("Tới tin nhắn nhắc đến bạn", "Go to messages that mention you")
        shown: jumpButtonsLayer.messageCount > 0 && ZaloClient.currentMentionIds.length > 0
        onClicked: {
            const id = ZaloClient.currentMentionIds[0];
            jumpButtonsLayer.mentionJumpRequested(id);
            ZaloClient.consumeMention(id);
        }
    }

    ChatReactionJumpButton {
        id: reactionJumpButton
        anchors.right: jumpButtonsLayer.right
        anchors.bottom: jumpButtonsLayer.bottom
        anchors.rightMargin: 16
        anchors.bottomMargin: jumpDownButton.shown ? 14 + jumpDownButton.height + 18 : 14
        count: ZaloClient.currentUnreadReactionCount
        emoji: ZaloClient.currentUnreadReactionIcon
        shown: jumpButtonsLayer.messageCount > 0 && ZaloClient.currentUnreadReactionCount > 0
        onClicked: jumpButtonsLayer.reactionJumpRequested()
    }
}
