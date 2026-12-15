pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: emptyState
    required property real nameMaxWidth
    readonly property list<var> emptyItems: []
    signal helloRequested()
    height: emptyCol.implicitHeight

    ColumnLayout {
        id: emptyCol
        anchors.centerIn: emptyState
        spacing: 12

        ZAvatar {
            Layout.alignment: Qt.AlignHCenter
            size: 72
            avatarUrl: ZaloClient.currentConversationAvatar
            name: ZaloClient.currentConversationName
            isOnline: ZaloClient.currentConversationIsOnline
            isGroup: ZaloClient.currentConversationIsGroup
            memberCount: ZaloClient.currentConversationMemberCount
            memberAvatars: ZaloClient.currentConversationIsGroup ? ZaloClient.groupComposite(ZaloClient.currentConversationId, ZaloClient.currentConversationMemberCount) : emptyState.emptyItems
            showStatusDot: false
        }

        ZText {
            Layout.alignment: Qt.AlignHCenter
            Layout.maximumWidth: emptyState.nameMaxWidth
            elide: Text.ElideRight
            text: ZaloClient.currentConversationName
            font.weight: Font.DemiBold
            font.pixelSize: Theme.fontTitle
        }

        ZText {
            Layout.alignment: Qt.AlignHCenter
            text: I18n.t("Chưa có tin nhắn nào trong cuộc trò chuyện này.", "No messages in this conversation yet.")
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
        }

        Rectangle {
            id: helloButton
            Layout.alignment: Qt.AlignHCenter
            width: Math.max(Theme.dp(140), helloBtnRow.implicitWidth + Theme.dp(28))
            height: Theme.dp(36)
            radius: height / 2
            color: helloBtnMouse.containsMouse ? Theme.zaloBlueHover : Theme.zaloBlue

            RowLayout {
                id: helloBtnRow
                anchors.centerIn: helloButton
                spacing: Theme.dp(6)
                Text { font.family: Theme.fontFamily; text: "👋"; font.pixelSize: Theme.fontBodyLarge }
                ZText {
                    text: I18n.t("Gửi lời chào", "Say hello")
                    font.pixelSize: Theme.fontSmall
                    font.weight: Font.DemiBold
                    color: "#FFFFFF"
                }
            }

            MouseArea {
                id: helloBtnMouse
                anchors.fill: helloButton
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: emptyState.helloRequested()
            }
        }
    }
}
