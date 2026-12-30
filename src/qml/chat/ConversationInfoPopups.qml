pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: popups

    required property string groupDesc
    required property string myRole
    signal changePhotoRequested()
    signal saveReminderRequested(string id, string title, string dateText, string timeText, string emoji, int repeatIndex)

    readonly property list<var> reminderRepeatLabels: [I18n.t("Không lặp", "No repeat"), I18n.t("Hàng ngày", "Daily"),
        I18n.t("Hàng tuần", "Weekly"), I18n.t("Hàng tháng", "Monthly")]
    readonly property ReminderDetailView reminderDetail: ZaloClient.reminderDetail

    property string confirmAction: ""
    property string confirmTarget: ""
    property string confirmName: ""
    property string menuMemberId: ""
    property string menuMemberName: ""
    property string menuMemberRole: "member"
    property string reminderEditId: ""
    property string reminderEditTitle: ""
    property string reminderEditEmoji: ""
    property real reminderEditMs: 0
    property int reminderEditRepeat: 0
    property string reminderRemoveId: ""


    readonly property string openMemberMenuFor: memberMenuLazy.opened ? popups.menuMemberId : ""

    MemberRoster { id: leaveOwnerRoster }

    Component.onCompleted: popups.syncReminderDetail()

    Connections {
        target: popups.reminderDetail
        function onChanged(): void { popups.syncReminderDetail(); }
    }

    function infoEditPopup(): ConversationInfoEditDialog { return infoEditLazy.ensure() as ConversationInfoEditDialog; }
    function reportMenuPopup(): ZPopupMenu { return reportMenuLazy.ensure() as ZPopupMenu; }
    function memberMenuPopup(): ZPopupMenu { return memberMenuLazy.ensure() as ZPopupMenu; }
    function openInfoEditor(): void {
        popups.infoEditPopup().openEditor();
    }
    function openInfoEditorWithAvatar(avatarUrl: url): void {
        const path = TextUtils.urlText(avatarUrl);
        const dialog = popups.infoEditPopup();
        dialog.pendingAvatarUrl = avatarUrl;
        dialog.pendingAvatarPath = path;
        dialog.open();
    }
    function openInfoEditorDialog(): void {
        popups.infoEditPopup().open();
    }
    function askConfirm(action: string, target: string, name: string): void {
        popups.confirmAction = action;
        popups.confirmTarget = target;
        popups.confirmName = name;
        if (action === "leave") {
            leaveOwnerRoster.setAll(ZaloClient.groupMembers(ZaloClient.currentConversationId));
        }
        confirmLazy.open();
    }
    function openBlockUser(): void {
        blockUserLazy.open();
    }
    function openDeleteHistory(): void {
        deleteHistoryLazy.open();
    }
    function openReportMenu(anchor: Item): void {
        const menu = popups.reportMenuPopup();
        PopupPlacement.placeMenuAtItem(menu, anchor, popups, anchor.width / 2, anchor.height);
        menu.open();
    }
    function openMemberMenu(anchor: Item, id: string, name: string, role: string): void {
        popups.menuMemberId = id;
        popups.menuMemberName = name;
        popups.menuMemberRole = role;
        const menu = popups.memberMenuPopup();
        PopupPlacement.placeUnderCorner(menu, anchor, ZOverlay.overlay, Theme.dp(4));
        menu.open();
    }
    function openReminderEditor(id: string, title: string, emoji: string, whenMs: real, repeat: int): void {
        popups.reminderEditId = id;
        popups.reminderEditTitle = title;
        popups.reminderEditEmoji = emoji;
        popups.reminderEditMs = whenMs;
        popups.reminderEditRepeat = repeat;
        reminderEditorLazy.open();
    }
    function confirmRemoveReminder(id: string): void {
        popups.reminderRemoveId = id;
        reminderRemoveLazy.open();
    }
    function syncReminderDetail(): void {
        if (popups.reminderDetail.active) {
            if (!reminderDetailLazy.opened) reminderDetailLazy.open();
        } else if (reminderDetailLazy.opened) {
            reminderDetailLazy.close();
        }
    }

    LazyPopup {
        id: infoEditLazy
        destroyOnClose: true
        ConversationInfoEditDialog {
            groupDesc: popups.groupDesc
            onChangePhotoRequested: popups.changePhotoRequested()
        }
    }

    LazyPopup {
        id: confirmLazy
        destroyOnClose: true
        ConversationLeaveConfirmDialog {
            confirmAction: popups.confirmAction
            confirmTarget: popups.confirmTarget
            confirmName: popups.confirmName
            myRole: popups.myRole
            leaveOwnerRoster: leaveOwnerRoster
        }
    }

    LazyPopup {
        id: blockUserLazy
        destroyOnClose: true
        ZConfirmDialog {
            objectName: "blockUserConfirmDialog"
            danger: true
            title: I18n.t("Chặn người này?", "Block this person?")
            message: I18n.t("Người này sẽ không gửi được tin nhắn hay gọi cho bạn. Bạn có thể bỏ chặn bất cứ lúc nào.",
                            "This person will not be able to message or call you. You can unblock at any time.")
            okText: I18n.t("Chặn", "Block")
            onAccepted: ZaloClient.blockList.block(ZaloClient.currentConversationId)
        }
    }

    LazyPopup {
        id: reportMenuLazy
        destroyOnClose: true
        ZPopupMenu {
            id: reportMenu
            objectName: "reportAbuseMenu"
            contentItem: ColumnLayout {
                spacing: Theme.dp(2)
                ZMenuRow {
                    objectName: "reportReasonSensitive"
                    label: I18n.t("Nội dung nhạy cảm", "Sensitive content")
                    onTriggered: { reportMenu.close(); ZaloClient.reportAbuse(ZaloClient.currentConversationId, false, 1, ""); }
                }
                ZMenuRow {
                    objectName: "reportReasonAnnoy"
                    label: I18n.t("Làm phiền", "Harassment")
                    onTriggered: { reportMenu.close(); ZaloClient.reportAbuse(ZaloClient.currentConversationId, false, 2, ""); }
                }
                ZMenuRow {
                    objectName: "reportReasonFraud"
                    label: I18n.t("Lừa đảo", "Fraud")
                    onTriggered: { reportMenu.close(); ZaloClient.reportAbuse(ZaloClient.currentConversationId, false, 3, ""); }
                }
                ZMenuRow {
                    objectName: "reportReasonOther"
                    label: I18n.t("Lý do khác…", "Other reason…")
                    onTriggered: { reportMenu.close(); reportOtherLazy.open(); }
                }
            }
        }
    }

    LazyPopup {
        id: reportOtherLazy
        destroyOnClose: true
        ZConfirmDialog {
            objectName: "reportOtherConfirmDialog"
            danger: true
            title: I18n.t("Báo xấu: lý do khác", "Report: other reason")
            okText: I18n.t("Báo xấu", "Report")
            okEnabled: TextUtils.trimmed(reportOtherInput.text) !== ""
            onAboutToShow: reportOtherInput.text = ""
            onAccepted: ZaloClient.reportAbuse(ZaloClient.currentConversationId, false, 0, TextUtils.trimmed(reportOtherInput.text))
            ZTextField {
                id: reportOtherInput
                Layout.fillWidth: true
                placeholderText: I18n.t("Mô tả ngắn lý do", "Briefly describe the reason")
            }
        }
    }

    LazyPopup {
        id: deleteHistoryLazy
        destroyOnClose: true
        ZConfirmDialog {
            id: deleteHistoryConfirm
            objectName: "deleteHistoryConfirmDialog"
            property string pendingId: ""
            maxWidth: 340
            danger: true
            title: I18n.t("Xóa hội thoại?", "Delete conversation?")
            message: I18n.t("Toàn bộ tin nhắn của hội thoại này sẽ bị xóa ở phía bạn trên mọi thiết bị. Người kia vẫn giữ tin nhắn.",
                            "All messages of this conversation will be deleted for you on every device. The other side keeps them.")
            okText: I18n.t("Xóa", "Delete")
            onAboutToShow: deleteHistoryConfirm.pendingId = ZaloClient.currentConversationId
            onAccepted: ZaloClient.removal.deleteConversationWithUndo(deleteHistoryConfirm.pendingId)
        }
    }

    LazyPopup {
        id: memberMenuLazy
        destroyOnClose: true
        ZPopupMenu {
            id: memberMenu
            objectName: "memberMenu"
            parent: ZOverlay.overlay
            contentItem: ColumnLayout {
                spacing: Theme.dp(2)
                ZMenuRow {
                    visible: popups.myRole === "owner"
                    icon: popups.menuMemberRole === "admin" ? "group_remove" : "user_check"
                    label: popups.menuMemberRole === "admin" ? I18n.t("Gỡ quyền phó nhóm", "Remove as deputy")
                                                             : I18n.t("Thêm làm phó nhóm", "Make deputy")
                    onTriggered: {
                        memberMenu.close();
                        ZaloClient.groupAdmin.setGroupDeputy(ZaloClient.currentConversationId, popups.menuMemberId,
                                                             popups.menuMemberRole !== "admin");
                    }
                }
                ZMenuRow {
                    visible: popups.myRole === "owner"
                    icon: "shield"
                    label: I18n.t("Chuyển quyền trưởng nhóm", "Transfer ownership")
                    onTriggered: {
                        memberMenu.close();
                        popups.askConfirm("owner", popups.menuMemberId, popups.menuMemberName);
                    }
                }
                ZMenuRow {
                    icon: "group_remove"
                    danger: true
                    label: I18n.t("Xóa khỏi nhóm", "Remove from group")
                    onTriggered: {
                        memberMenu.close();
                        popups.askConfirm("kick", popups.menuMemberId, popups.menuMemberName);
                    }
                }
                ZMenuRow {
                    icon: "block"
                    danger: true
                    label: I18n.t("Chặn khỏi nhóm", "Block from group")
                    onTriggered: {
                        memberMenu.close();
                        popups.askConfirm("block", popups.menuMemberId, popups.menuMemberName);
                    }
                }
            }
        }
    }

    LazyPopup {
        id: reminderRemoveLazy
        destroyOnClose: true
        ZConfirmDialog {
            objectName: "removeReminderConfirmDialog"
            maxWidth: 320
            danger: true
            title: I18n.t("Xóa nhắc hẹn này?", "Delete this reminder?")
            message: I18n.t("Nhắc hẹn sẽ bị xóa cho mọi thành viên trong nhóm.", "The reminder will be removed for every member of the group.")
            okText: I18n.t("Xóa", "Delete")
            onAccepted: ZaloClient.reminderBoard.remove(popups.reminderRemoveId)
        }
    }

    LazyPopup {
        id: reminderEditorLazy
        destroyOnClose: true
        ConversationReminderEditorDialog {
            editId: popups.reminderEditId
            editTitle: popups.reminderEditTitle
            editEmoji: popups.reminderEditEmoji
            editMs: popups.reminderEditMs
            editRepeat: popups.reminderEditRepeat
            repeatLabels: popups.reminderRepeatLabels
            onSaveRequested: function(id: string, title: string, dateText: string, timeText: string, emoji: string, repeatIndex: int): void {
                popups.saveReminderRequested(id, title, dateText, timeText, emoji, repeatIndex);
            }
        }
    }

    LazyPopup {
        id: reminderDetailLazy
        destroyOnClose: true
        ConversationReminderDetailDialog {
            reminderDetail: popups.reminderDetail
            hostWidth: popups.width
            hostHeight: popups.height
            onEditRequested: function(id: string, title: string, emoji: string, startTime: real, repeat: int): void {
                popups.openReminderEditor(id, title, emoji, startTime, repeat);
            }
            onDeleteRequested: function(id: string): void {
                popups.confirmRemoveReminder(id);
            }
            onClosed: ZaloClient.reminderBoard.closeDetail()
        }
    }
}
