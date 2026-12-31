pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZConfirmDialog {
    id: confirmDialog
    required property string confirmAction
    required property string confirmTarget
    required property string confirmName
    required property string myRole
    required property MemberRoster leaveOwnerRoster
    property string selectedNewOwnerId: ""

    readonly property bool ownerMustPickSuccessor: confirmDialog.confirmAction === "leave"
                                                   && confirmDialog.myRole === "owner"
                                                   && confirmDialog.leaveOwnerRoster.allCount > 0
    maxWidth: ownerMustPickSuccessor ? 380 : 340
    danger: confirmDialog.confirmAction !== "owner"
    okEnabled: !ownerMustPickSuccessor || confirmDialog.selectedNewOwnerId !== ""
    okText: confirmDialog.confirmAction === "disperse" ? I18n.t("Giải tán", "Disband")
          : confirmDialog.confirmAction === "owner" ? I18n.t("Chuyển quyền", "Transfer")
          : confirmDialog.confirmAction === "block" ? I18n.t("Chặn", "Block")
          : confirmDialog.confirmAction === "leave"
            ? (ownerMustPickSuccessor ? I18n.t("Chuyển quyền & Rời nhóm", "Transfer & Leave")
                                      : I18n.t("Rời nhóm", "Leave"))
          : I18n.t("Xóa khỏi nhóm", "Remove")
    onAboutToShow: {
        confirmDialog.selectedNewOwnerId = "";
        leaveSilentCheck.checked = false;
        leaveDeleteCheck.checked = false;
        leaveOwnerSearch.text = "";
    }
    title: confirmDialog.confirmAction === "disperse" ? I18n.t("Giải tán nhóm?", "Disband group?")
         : confirmDialog.confirmAction === "owner" ? I18n.t("Chuyển quyền trưởng nhóm?", "Transfer ownership?")
         : confirmDialog.confirmAction === "block" ? I18n.t("Chặn khỏi nhóm?", "Block from group?")
         : confirmDialog.confirmAction === "leave" ? I18n.t("Rời nhóm?", "Leave group?")
         : I18n.t("Xóa thành viên?", "Remove member?")

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 12

        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: confirmDialog.confirmAction === "disperse"
                  ? I18n.t("Tất cả thành viên sẽ bị xóa khỏi nhóm và tin nhắn nhóm sẽ không còn. Không thể hoàn tác.",
                           "Everyone is removed and the group's messages are gone. This cannot be undone.")
                  : confirmDialog.confirmAction === "owner"
                    ? I18n.t("%1 sẽ trở thành trưởng nhóm, bạn trở thành thành viên.", "%1 becomes the owner; you become a member.").arg(confirmDialog.confirmName)
                    : confirmDialog.confirmAction === "block"
                      ? I18n.t("%1 sẽ bị xóa khỏi nhóm và không thể tự tham gia lại cho đến khi được bỏ chặn.",
                               "%1 is removed and cannot join again until unblocked.").arg(confirmDialog.confirmName)
                      : confirmDialog.confirmAction === "leave"
                        ? (confirmDialog.ownerMustPickSuccessor
                           ? I18n.t("Bạn là trưởng nhóm. Hãy chọn trưởng nhóm mới trước khi rời nhóm.",
                                    "You are the group owner. Choose a new owner before leaving.")
                           : I18n.t("Bạn sẽ rời khỏi nhóm này và không còn nhận được tin nhắn của nhóm.",
                                    "You will leave this group and stop receiving its messages."))
                        : I18n.t("Xóa %1 khỏi nhóm?", "Remove %1 from the group?").arg(confirmDialog.confirmName)
        }

        ColumnLayout {
            objectName: "leaveOwnerPickerSection"
            visible: confirmDialog.ownerMustPickSuccessor
            Layout.fillWidth: true
            spacing: Theme.dp8

            ZSearchField {
                id: leaveOwnerSearch
                visible: confirmDialog.leaveOwnerRoster.allCount > 5
                Layout.fillWidth: true
                showIcon: false
                placeholderText: I18n.t("Tìm thành viên...", "Search members...")
                onSearchRequested: function(query: string): void { confirmDialog.leaveOwnerRoster.filterByName(query); }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(Theme.dp(200), Math.max(Theme.dp44,
                    Math.min(leaveOwnerList.contentHeight + Theme.dp8,
                             (confirmDialog.Window.window ? confirmDialog.Window.window.height : 800) - Theme.dp(332))))
                radius: Theme.radiusSmall
                color: ThemeManager.cardBackgroundColor
                border.color: ThemeManager.borderColor
                border.width: 1
                clip: true

                ListView {
                    id: leaveOwnerList
                    anchors.fill: parent
                    anchors.margins: Theme.dp4
                    clip: true
                    reuseItems: true
                    spacing: Theme.dp2
                    model: confirmDialog.leaveOwnerRoster.shown
                    ZScroll.vertical: ZScrollBar {}
                    delegate: PersonRowItem {
                        id: ownerPickRow
                        required property SocialMemberView modelData
                        readonly property bool picked: confirmDialog.selectedNewOwnerId === modelData.id
                        width: leaveOwnerList.width
                        height: Theme.dp40
                        radius: Theme.radiusSmall
                        leftInset: Theme.dp8
                        rightInset: Theme.dp8
                        itemSpacing: Theme.dp8
                        checkable: true
                        radio: true
                        checked: ownerPickRow.picked
                        selectedFill: ownerPickRow.picked
                        avatarSize: 28
                        avatarUrl: ownerPickRow.modelData.avatar
                        personName: ownerPickRow.modelData.name
                        title: ownerPickRow.modelData.name
                        titleBold: ownerPickRow.picked
                        titleColor: ownerPickRow.picked ? Theme.zaloBlueTonalText : ThemeManager.textColor
                        onClicked: confirmDialog.selectedNewOwnerId = ownerPickRow.modelData.id

                        Accessible.role: Accessible.RadioButton
                        Accessible.name: ownerPickRow.title
                        Accessible.checked: ownerPickRow.picked
                        Accessible.onToggleAction: ownerPickRow.click()
                    }
                }
            }
        }

        ZCheckBox {
            id: leaveSilentCheck
            visible: confirmDialog.confirmAction === "leave"
            Layout.fillWidth: true
            checked: false
            text: I18n.t("Rời nhóm trong im lặng (không thông báo cho thành viên khác)",
                         "Leave quietly (don't notify other members)")
            onToggled: function(value: bool): void { leaveSilentCheck.checked = value; }
        }

        ZCheckBox {
            id: leaveDeleteCheck
            objectName: "leaveDeleteChatCheck"
            visible: confirmDialog.confirmAction === "leave"
            Layout.fillWidth: true
            checked: false
            text: I18n.t("Xóa cả cuộc trò chuyện", "Also delete this chat")
            onToggled: function(value: bool): void { leaveDeleteCheck.checked = value; }
        }
    }

    onAccepted: {
        const gid = ZaloClient.currentConversationId;
        if (confirmDialog.confirmAction === "disperse") ZaloClient.groupAdmin.disperseGroup(gid);
        else if (confirmDialog.confirmAction === "owner") ZaloClient.groupAdmin.transferGroupOwner(gid, confirmDialog.confirmTarget);
        else if (confirmDialog.confirmAction === "kick") ZaloClient.groupAdmin.removeMemberFromGroup(gid, confirmDialog.confirmTarget);
        else if (confirmDialog.confirmAction === "block") ZaloClient.groupAdmin.setBlocked(gid, confirmDialog.confirmTarget, true);
        else if (confirmDialog.confirmAction === "leave") {
            if (confirmDialog.ownerMustPickSuccessor) {
                ZaloClient.groupAdmin.leaveGroupWithOwner(gid, confirmDialog.selectedNewOwnerId, leaveSilentCheck.checked,
                                                          leaveDeleteCheck.checked);
            } else {
                ZaloClient.groupAdmin.leaveGroup(gid, leaveSilentCheck.checked, leaveDeleteCheck.checked);
            }
        }
    }
}
