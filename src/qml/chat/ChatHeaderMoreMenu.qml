pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopupMenu {
    id: headerMoreMenu
    objectName: "headerMoreMenu"
    required property bool searchOverflow
    required property bool canAddMembers
    signal searchRequested()
    signal addToGroupsRequested()
    contentItem: ColumnLayout {
        spacing: Theme.dp(2)
        ZMenuRow {
            visible: headerMoreMenu.searchOverflow
            icon: "search"
            label: I18n.t("Tìm kiếm trong tin nhắn", "Search messages")
            onTriggered: {
                headerMoreMenu.close();
                headerMoreMenu.searchRequested();
            }
        }
        ZMenuRow {
            visible: ZaloClient.currentConversationCanCreateGroup && headerMoreMenu.canAddMembers
            icon: "user_add"
            label: I18n.t("Thêm thành viên vào nhóm", "Add member to group")
            onTriggered: {
                headerMoreMenu.close();
                ZaloClient.ui.openAddMembers(ZaloClient.currentConversationId);
            }
        }
        ZMenuRow {
            visible: ZaloClient.currentConversationCanCreateGroup && !ZaloClient.currentConversationIsGroup
            icon: "add_to_group"
            label: I18n.t("Thêm vào nhóm", "Add to groups")
            onTriggered: {
                headerMoreMenu.close();
                headerMoreMenu.addToGroupsRequested();
            }
        }
        ZMenuRow {
            objectName: "headerMoreCopyGroupLink"
            visible: ZaloClient.currentConversationIsGroup
            icon: "link"
            label: I18n.t("Sao chép link nhóm", "Copy group link")
            onTriggered: {
                headerMoreMenu.close();
                ZaloClient.groupAdmin.copyLinkFor(ZaloClient.currentConversationId);
            }
        }
        ZMenuRow {
            visible: ZaloClient.currentConversationCanShareContact
            icon: "contact_card"
            label: I18n.t("Chia sẻ danh thiếp", "Share contact card")
            onTriggered: {
                headerMoreMenu.close();
                ZaloClient.openShareCard(ZaloClient.currentConversationId, ZaloClient.currentConversationName);
            }
        }
        ZMenuRow {
            icon: "sidebar_panel"
            label: I18n.t("Thông tin hội thoại", "Conversation info")
            onTriggered: {
                headerMoreMenu.close();
                ZaloClient.ui.toggleConversationInfo();
            }
        }
    }
}
