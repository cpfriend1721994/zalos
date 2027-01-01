pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZConfirmDialog {
    id: confirmDialog
    objectName: "leaveGroupDialog"
    required property string groupId
    property string selectedNewOwnerId: ""
    readonly property bool ownerMustPickSuccessor: ZaloClient.myGroupRole(confirmDialog.groupId) === "owner" && ownerRoster.allCount > 0

    maxWidth: ownerMustPickSuccessor ? 380 : 340
    danger: true
    okEnabled: !ownerMustPickSuccessor || confirmDialog.selectedNewOwnerId !== ""
    title: I18n.t("Rời nhóm?", "Leave group?")
    okText: ownerMustPickSuccessor ? I18n.t("Chuyển quyền & Rời nhóm", "Transfer & Leave") : I18n.t("Rời nhóm", "Leave")
    message: ownerMustPickSuccessor
             ? I18n.t("Bạn là trưởng nhóm. Hãy chọn trưởng nhóm mới trước khi rời nhóm.",
                      "You are the group owner. Choose a new owner before leaving.")
             : I18n.t("Bạn sẽ rời khỏi nhóm này và không còn nhận được tin nhắn của nhóm.",
                      "You will leave this group and stop receiving its messages.")
    onAboutToShow: {
        const members = ZaloClient.groupMembers(confirmDialog.groupId);
        ownerRoster.setAll(members);
        confirmDialog.selectedNewOwnerId = "";
        leaveSilentCheck.checked = false;
        leaveDeleteCheck.checked = false;
        leaveOwnerSearch.text = "";
    }

    MemberRoster { id: ownerRoster }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.topMargin: Theme.dp2
        spacing: 12

        ColumnLayout {
            objectName: "leaveOwnerPickerSection"
            visible: confirmDialog.ownerMustPickSuccessor
            Layout.fillWidth: true
            spacing: Theme.dp8

            ZSearchField {
                id: leaveOwnerSearch
                visible: ownerRoster.allCount > 5
                Layout.fillWidth: true
                showIcon: false
                placeholderText: I18n.t("Tìm thành viên...", "Search members...")
                onSearchRequested: function(query: string): void { ownerRoster.filterByName(query); }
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
                    model: ownerRoster.shown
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
                        colorKey: ownerPickRow.modelData.id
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
            Layout.fillWidth: true
            checked: false
            text: I18n.t("Rời nhóm trong im lặng (không thông báo cho thành viên khác)",
                         "Leave quietly (don't notify other members)")
            onToggled: function(value: bool): void { leaveSilentCheck.checked = value; }
        }

        ZCheckBox {
            id: leaveDeleteCheck
            objectName: "leaveDeleteChatCheck"
            Layout.fillWidth: true
            checked: false
            text: I18n.t("Xóa cả cuộc trò chuyện", "Also delete this chat")
            onToggled: function(value: bool): void { leaveDeleteCheck.checked = value; }
        }
    }

    onAccepted: ZaloClient.groupAdmin.leaveGroupWithOwner(confirmDialog.groupId, confirmDialog.selectedNewOwnerId,
                                                          leaveSilentCheck.checked, leaveDeleteCheck.checked)
}
