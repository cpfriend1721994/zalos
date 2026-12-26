pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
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
    property string selectedNewOwnerId: ""
    property string menuMemberId: ""
    property string menuMemberName: ""
    property string menuMemberRole: "member"
    property string reminderEditId: ""
    property string reminderEditTitle: ""
    property string reminderEditEmoji: ""
    property real reminderEditMs: 0
    property int reminderEditRepeat: 0
    property string reminderRemoveId: ""

    property ConversationInfoEditDialog infoEditItem: null
    property ZConfirmDialog confirmItem: null
    property ZConfirmDialog blockUserItem: null
    property ZPopupMenu reportMenuItem: null
    property ZConfirmDialog reportOtherItem: null
    property ZConfirmDialog deleteHistoryItem: null
    property ZPopupMenu memberMenuItem: null
    property ZConfirmDialog reminderEditorItem: null
    property ZConfirmDialog reminderRemoveItem: null
    property ZDialog reminderDetailItem: null

    readonly property string openMemberMenuFor: popups.memberMenuItem !== null && popups.memberMenuItem.opened ? popups.menuMemberId : ""

    MemberRoster { id: leaveOwnerRoster }

    Component.onCompleted: popups.syncReminderDetail()

    Connections {
        target: popups.reminderDetail
        function onChanged(): void { popups.syncReminderDetail(); }
    }

    function dueLabel(ms: real): string {
        return TextUtils.dueLabel(ms, I18n.currentLanguage === "en");
    }
    function repeatLabel(repeat: int): string {
        switch (repeat) {
        case 1: return I18n.t("Hàng ngày", "Daily");
        case 2: return I18n.t("Hàng tuần", "Weekly");
        case 3: return I18n.t("Hàng tháng", "Monthly");
        default: return "";
        }
    }

    function infoEditPopup(): ConversationInfoEditDialog {
        if (!popups.infoEditItem) popups.infoEditItem = infoEditComponent.createObject(popups) as ConversationInfoEditDialog;
        return popups.infoEditItem;
    }
    function confirmPopup(): ZConfirmDialog {
        if (!popups.confirmItem) popups.confirmItem = confirmComponent.createObject(popups) as ZConfirmDialog;
        return popups.confirmItem;
    }
    function blockUserPopup(): ZConfirmDialog {
        if (!popups.blockUserItem) popups.blockUserItem = blockUserComponent.createObject(popups) as ZConfirmDialog;
        return popups.blockUserItem;
    }
    function reportMenuPopup(): ZPopupMenu {
        if (!popups.reportMenuItem) popups.reportMenuItem = reportMenuComponent.createObject(popups, { parent: popups }) as ZPopupMenu;
        return popups.reportMenuItem;
    }
    function reportOtherPopup(): ZConfirmDialog {
        if (!popups.reportOtherItem) popups.reportOtherItem = reportOtherComponent.createObject(popups) as ZConfirmDialog;
        return popups.reportOtherItem;
    }
    function deleteHistoryPopup(): ZConfirmDialog {
        if (!popups.deleteHistoryItem) popups.deleteHistoryItem = deleteHistoryComponent.createObject(popups) as ZConfirmDialog;
        return popups.deleteHistoryItem;
    }
    function memberMenuPopup(): ZPopupMenu {
        if (!popups.memberMenuItem) popups.memberMenuItem = memberMenuComponent.createObject(popups) as ZPopupMenu;
        return popups.memberMenuItem;
    }
    function reminderEditorPopup(): ZConfirmDialog {
        if (!popups.reminderEditorItem) popups.reminderEditorItem = reminderEditorComponent.createObject(popups) as ZConfirmDialog;
        return popups.reminderEditorItem;
    }
    function reminderRemovePopup(): ZConfirmDialog {
        if (!popups.reminderRemoveItem) popups.reminderRemoveItem = reminderRemoveComponent.createObject(popups) as ZConfirmDialog;
        return popups.reminderRemoveItem;
    }
    function reminderDetailPopup(): ZDialog {
        if (!popups.reminderDetailItem) popups.reminderDetailItem = reminderDetailComponent.createObject(popups) as ZDialog;
        return popups.reminderDetailItem;
    }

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
            popups.selectedNewOwnerId = "";
            leaveOwnerRoster.setAll(ZaloClient.groupMembers(ZaloClient.currentConversationId));
        }
        popups.confirmPopup().open();
    }
    function openBlockUser(): void {
        popups.blockUserPopup().open();
    }
    function openDeleteHistory(): void {
        popups.deleteHistoryPopup().open();
    }
    function openReportMenu(anchor: Item): void {
        const menu = popups.reportMenuPopup();
        PopupPlacement.placeMenuAtItem(menu, anchor, popups, anchor.width / 2, anchor.height);
        menu.open();
    }
    function openMemberMenu(anchor: Item, id: string, name: string, role: string): void {
        const px = PopupPlacement.mapX(anchor, T.Overlay.overlay, anchor.width, anchor.height);
        const py = PopupPlacement.mapY(anchor, T.Overlay.overlay, anchor.width, anchor.height);
        popups.menuMemberId = id;
        popups.menuMemberName = name;
        popups.menuMemberRole = role;
        const menu = popups.memberMenuPopup();
        menu.x = px - menu.width;
        menu.y = py + Theme.dp(4);
        menu.open();
    }
    function openReminderEditor(id: string, title: string, emoji: string, whenMs: real, repeat: int): void {
        popups.reminderEditId = id;
        popups.reminderEditTitle = title;
        popups.reminderEditEmoji = emoji;
        popups.reminderEditMs = whenMs;
        popups.reminderEditRepeat = repeat;
        popups.reminderEditorPopup().open();
    }
    function confirmRemoveReminder(id: string): void {
        popups.reminderRemoveId = id;
        popups.reminderRemovePopup().open();
    }
    function syncReminderDetail(): void {
        if (popups.reminderDetail.active) {
            const popup = popups.reminderDetailPopup();
            if (!popup.opened) popup.open();
        } else if (popups.reminderDetailItem && popups.reminderDetailItem.opened) {
            popups.reminderDetailItem.close();
        }
    }

    Component {
        id: infoEditComponent
        ConversationInfoEditDialog {
            id: infoEditDialog
            groupDesc: popups.groupDesc
            onChangePhotoRequested: popups.changePhotoRequested()
            onClosed: {
                const dlg = infoEditDialog;
                if (popups.infoEditItem === dlg) popups.infoEditItem = null;
                dlg.destroy();
            }
        }
    }

    Component {
        id: confirmComponent
        ZConfirmDialog {
            id: confirmDialog
            readonly property bool ownerMustPickSuccessor: popups.confirmAction === "leave"
                                                           && popups.myRole === "owner"
                                                           && leaveOwnerRoster.allCount > 0
            maxWidth: ownerMustPickSuccessor ? 380 : 340
            danger: popups.confirmAction !== "owner"
            okEnabled: !ownerMustPickSuccessor || popups.selectedNewOwnerId !== ""
            okText: popups.confirmAction === "disperse" ? I18n.t("Giải tán", "Disband")
                  : popups.confirmAction === "owner" ? I18n.t("Chuyển quyền", "Transfer")
                  : popups.confirmAction === "block" ? I18n.t("Chặn", "Block")
                  : popups.confirmAction === "leave"
                    ? (ownerMustPickSuccessor ? I18n.t("Chuyển quyền & Rời nhóm", "Transfer & Leave")
                                              : I18n.t("Rời nhóm", "Leave"))
                  : I18n.t("Xóa khỏi nhóm", "Remove")
            onAboutToShow: {
                leaveSilentCheck.checked = false;
                leaveDeleteCheck.checked = false;
                leaveOwnerSearch.text = "";
            }
            onClosed: {
                const dlg = confirmDialog;
                if (popups.confirmItem === dlg) popups.confirmItem = null;
                dlg.destroy();
            }
            title: popups.confirmAction === "disperse" ? I18n.t("Giải tán nhóm?", "Disband group?")
                 : popups.confirmAction === "owner" ? I18n.t("Chuyển quyền trưởng nhóm?", "Transfer ownership?")
                 : popups.confirmAction === "block" ? I18n.t("Chặn khỏi nhóm?", "Block from group?")
                 : popups.confirmAction === "leave" ? I18n.t("Rời nhóm?", "Leave group?")
                 : I18n.t("Xóa thành viên?", "Remove member?")

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 12

                ZText {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: popups.confirmAction === "disperse"
                          ? I18n.t("Tất cả thành viên sẽ bị xóa khỏi nhóm và tin nhắn nhóm sẽ không còn. Không thể hoàn tác.",
                                   "Everyone is removed and the group's messages are gone. This cannot be undone.")
                          : popups.confirmAction === "owner"
                            ? I18n.t("%1 sẽ trở thành trưởng nhóm, bạn trở thành thành viên.", "%1 becomes the owner; you become a member.").arg(popups.confirmName)
                            : popups.confirmAction === "block"
                              ? I18n.t("%1 sẽ bị xóa khỏi nhóm và không thể tự tham gia lại cho đến khi được bỏ chặn.",
                                       "%1 is removed and cannot join again until unblocked.").arg(popups.confirmName)
                              : popups.confirmAction === "leave"
                                ? (confirmDialog.ownerMustPickSuccessor
                                   ? I18n.t("Bạn là trưởng nhóm. Hãy chọn trưởng nhóm mới trước khi rời nhóm.",
                                            "You are the group owner. Choose a new owner before leaving.")
                                   : I18n.t("Bạn sẽ rời khỏi nhóm này và không còn nhận được tin nhắn của nhóm.",
                                            "You will leave this group and stop receiving its messages."))
                                : I18n.t("Xóa %1 khỏi nhóm?", "Remove %1 from the group?").arg(popups.confirmName)
                }

                ColumnLayout {
                    objectName: "leaveOwnerPickerSection"
                    visible: confirmDialog.ownerMustPickSuccessor
                    Layout.fillWidth: true
                    spacing: Theme.dp(8)

                    ZSearchField {
                        id: leaveOwnerSearch
                        visible: leaveOwnerRoster.allCount > 5
                        Layout.fillWidth: true
                        showIcon: false
                        placeholderText: I18n.t("Tìm thành viên...", "Search members...")
                        onSearchRequested: function(query: string): void { leaveOwnerRoster.filterByName(query); }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(Theme.dp(200), Math.max(Theme.dp(44),
                            Math.min(leaveOwnerList.contentHeight + Theme.dp(8),
                                     (popups.Window.window ? popups.Window.window.height : 800) - Theme.dp(332))))
                        radius: Theme.radiusSmall
                        color: ThemeManager.cardBackgroundColor
                        border.color: ThemeManager.borderColor
                        border.width: 1
                        clip: true

                        ListView {
                            id: leaveOwnerList
                            anchors.fill: parent
                            anchors.margins: Theme.dp(4)
                            clip: true
                            reuseItems: true
                            spacing: Theme.dp(2)
                            model: leaveOwnerRoster.shown
                            T.ScrollBar.vertical: ZScrollBar {}
                            delegate: Rectangle {
                                id: ownerPickRow
                                required property SocialMemberView modelData
                                readonly property bool picked: popups.selectedNewOwnerId === modelData.id
                                width: leaveOwnerList.width
                                height: Theme.dp(40)
                                radius: Theme.radiusSmall
                                color: picked ? ThemeManager.selectedColor
                                     : (ownerPickMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor)

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: Theme.dp(8)
                                    anchors.rightMargin: Theme.dp(8)
                                    spacing: Theme.dp(8)

                                    ZRadio {
                                        checked: ownerPickRow.picked
                                        onClicked: popups.selectedNewOwnerId = ownerPickRow.modelData.id
                                    }

                                    ZAvatar {
                                        size: 28
                                        avatarUrl: ownerPickRow.modelData.avatar
                                        name: ownerPickRow.modelData.name
                                    }

                                    ZText {
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                        text: ownerPickRow.modelData.name
                                        font.weight: ownerPickRow.picked ? Font.DemiBold : Font.Normal
                                        color: ownerPickRow.picked ? Theme.zaloBlueTonalText : ThemeManager.textColor
                                    }
                                }

                                MouseArea {
                                    id: ownerPickMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: popups.selectedNewOwnerId = ownerPickRow.modelData.id
                                }
                            }
                        }
                    }
                }

                ZCheckBox {
                    id: leaveSilentCheck
                    visible: popups.confirmAction === "leave"
                    Layout.fillWidth: true
                    checked: false
                    text: I18n.t("Rời nhóm trong im lặng (không thông báo cho thành viên khác)",
                                 "Leave quietly (don't notify other members)")
                    onToggled: function(value: bool): void { leaveSilentCheck.checked = value; }
                }

                ZCheckBox {
                    id: leaveDeleteCheck
                    objectName: "leaveDeleteChatCheck"
                    visible: popups.confirmAction === "leave"
                    Layout.fillWidth: true
                    checked: false
                    text: I18n.t("Xóa cả cuộc trò chuyện", "Also delete this chat")
                    onToggled: function(value: bool): void { leaveDeleteCheck.checked = value; }
                }
            }

            onAccepted: {
                const gid = ZaloClient.currentConversationId;
                if (popups.confirmAction === "disperse") ZaloClient.groupAdmin.disperseGroup(gid);
                else if (popups.confirmAction === "owner") ZaloClient.groupAdmin.transferGroupOwner(gid, popups.confirmTarget);
                else if (popups.confirmAction === "kick") ZaloClient.groupAdmin.removeMemberFromGroup(gid, popups.confirmTarget);
                else if (popups.confirmAction === "block") ZaloClient.groupAdmin.setBlocked(gid, popups.confirmTarget, true);
                else if (popups.confirmAction === "leave") {
                    if (confirmDialog.ownerMustPickSuccessor) {
                        ZaloClient.groupAdmin.leaveGroupWithOwner(gid, popups.selectedNewOwnerId, leaveSilentCheck.checked,
                                                                  leaveDeleteCheck.checked);
                    } else {
                        ZaloClient.groupAdmin.leaveGroup(gid, leaveSilentCheck.checked, leaveDeleteCheck.checked);
                    }
                }
            }
        }
    }

    Component {
        id: blockUserComponent
        ZConfirmDialog {
            id: blockUserConfirm
            objectName: "blockUserConfirmDialog"
            danger: true
            title: I18n.t("Chặn người này?", "Block this person?")
            message: I18n.t("Người này sẽ không gửi được tin nhắn hay gọi cho bạn. Bạn có thể bỏ chặn bất cứ lúc nào.",
                            "This person will not be able to message or call you. You can unblock at any time.")
            okText: I18n.t("Chặn", "Block")
            onAccepted: ZaloClient.blockList.block(ZaloClient.currentConversationId)
            onClosed: {
                const dlg = blockUserConfirm;
                if (popups.blockUserItem === dlg) popups.blockUserItem = null;
                dlg.destroy();
            }
        }
    }

    Component {
        id: reportMenuComponent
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
                    onTriggered: { reportMenu.close(); popups.reportOtherPopup().open(); }
                }
            }
        }
    }

    Component {
        id: reportOtherComponent
        ZConfirmDialog {
            id: reportOtherConfirm
            objectName: "reportOtherConfirmDialog"
            danger: true
            title: I18n.t("Báo xấu: lý do khác", "Report: other reason")
            okText: I18n.t("Báo xấu", "Report")
            okEnabled: TextUtils.trimmed(reportOtherInput.text) !== ""
            onAboutToShow: reportOtherInput.text = ""
            onAccepted: ZaloClient.reportAbuse(ZaloClient.currentConversationId, false, 0, TextUtils.trimmed(reportOtherInput.text))
            onClosed: {
                const dlg = reportOtherConfirm;
                if (popups.reportOtherItem === dlg) popups.reportOtherItem = null;
                dlg.destroy();
            }
            ZTextField {
                id: reportOtherInput
                Layout.fillWidth: true
                placeholderText: I18n.t("Mô tả ngắn lý do", "Briefly describe the reason")
            }
        }
    }

    Component {
        id: deleteHistoryComponent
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
            onClosed: {
                const dlg = deleteHistoryConfirm;
                if (popups.deleteHistoryItem === dlg) popups.deleteHistoryItem = null;
                dlg.destroy();
            }
        }
    }

    Component {
        id: memberMenuComponent
        ZPopupMenu {
            id: memberMenu
            objectName: "memberMenu"
            parent: T.Overlay.overlay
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

    Component {
        id: reminderRemoveComponent
        ZConfirmDialog {
            id: removeReminderConfirm
            objectName: "removeReminderConfirmDialog"
            maxWidth: 320
            danger: true
            title: I18n.t("Xóa nhắc hẹn này?", "Delete this reminder?")
            message: I18n.t("Nhắc hẹn sẽ bị xóa cho mọi thành viên trong nhóm.", "The reminder will be removed for every member of the group.")
            okText: I18n.t("Xóa", "Delete")
            onAccepted: ZaloClient.reminderBoard.remove(popups.reminderRemoveId)
            onClosed: {
                const dlg = removeReminderConfirm;
                if (popups.reminderRemoveItem === dlg) popups.reminderRemoveItem = null;
                dlg.destroy();
            }
        }
    }

    Component {
        id: reminderEditorComponent
        ZConfirmDialog {
            id: reminderDialog
            objectName: "reminderEditorDialog"
            maxWidth: 320
            title: popups.reminderEditId !== "" ? I18n.t("Sửa nhắc hẹn", "Edit reminder") : I18n.t("Thêm nhắc hẹn", "Add reminder")
            okEnabled: TextUtils.trimmed(remTitle.text) !== "" && reminderDialog.reminderMs() > 0
            okText: popups.reminderEditId !== "" ? I18n.t("Lưu", "Save") : I18n.t("Thêm", "Add")
            function reminderMs(): real {
                return TextUtils.reminderMs(remDate.text, remTime.text);
            }
            onAboutToShow: {
                const whenMs = popups.reminderEditMs > 0 ? popups.reminderEditMs : TextUtils.nowMs() + 3600000;
                remTitle.text = popups.reminderEditTitle;
                remEmoji.text = popups.reminderEditEmoji !== "" ? popups.reminderEditEmoji : "⏰";
                remDate.text = TextUtils.localDateText(whenMs);
                remTime.text = TextUtils.localTimeText(whenMs);
                remRepeat.currentIndex = popups.reminderEditRepeat;
            }
            onClosed: {
                const dlg = reminderDialog;
                if (popups.reminderEditorItem === dlg) popups.reminderEditorItem = null;
                dlg.destroy();
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8
                ZTextField {
                    id: remTitle
                    Layout.fillWidth: true
                    placeholderText: I18n.t("Nội dung nhắc hẹn", "Reminder title")
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    ZTextField { id: remDate; Layout.fillWidth: true; placeholderText: "dd/MM/yyyy" }
                    ZTextField { id: remTime; Layout.preferredWidth: 90; placeholderText: "HH:mm" }
                }
                ZText {
                    visible: (remDate.text !== "" || remTime.text !== "") && reminderDialog.reminderMs() < 0
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: I18n.t("Nhập ngày dd/MM/yyyy và giờ HH:mm trong tương lai.", "Enter a future date as dd/MM/yyyy and time as HH:mm.")
                    font.pixelSize: Theme.fontCaption
                    color: Theme.badgeRed
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    ZTextField { id: remEmoji; Layout.preferredWidth: 70; placeholderText: "⏰" }
                    ZComboBox {
                        id: remRepeat
                        Layout.fillWidth: true
                        model: popups.reminderRepeatLabels
                    }
                }
            }
            onAccepted: popups.saveReminderRequested(popups.reminderEditId, remTitle.text, remDate.text, remTime.text, remEmoji.text, remRepeat.currentIndex)
        }
    }

    Component {
        id: reminderDetailComponent
        ZDialog {
            id: reminderDetailDialog
            objectName: "reminderDetailDialog"
            readonly property real overlayHeight: T.Overlay.overlay !== null ? T.Overlay.overlay.height : popups.height
            readonly property int visiblePeople: Math.max(3, Math.min(7, Math.floor((reminderDetailDialog.overlayHeight - Theme.dp(330)) / Theme.dp(36))))
            readonly property int acceptedTotal: popups.reminderDetail.accepted.length
            readonly property int rejectedTotal: popups.reminderDetail.rejected.length
            readonly property int hiddenPeople: Math.max(0, reminderDetailDialog.acceptedTotal + reminderDetailDialog.rejectedTotal
                                                            - reminderDetailDialog.visiblePeople)
            property bool peopleExpanded: false
            readonly property int acceptedShown: reminderDetailDialog.peopleExpanded ? reminderDetailDialog.acceptedTotal
                : Math.min(reminderDetailDialog.acceptedTotal, reminderDetailDialog.visiblePeople)
            readonly property int rejectedShown: reminderDetailDialog.peopleExpanded ? reminderDetailDialog.rejectedTotal
                : Math.min(reminderDetailDialog.rejectedTotal, reminderDetailDialog.visiblePeople - reminderDetailDialog.acceptedShown)
            parent: T.Overlay.overlay
            anchors.centerIn: T.Overlay.overlay
            focus: true
            width: Math.min((T.Overlay.overlay !== null ? T.Overlay.overlay.width : popups.width) - Theme.dp(32), Theme.dp(480))
            property real fitHeight: Theme.dp(200)
            height: Math.min(reminderDetailDialog.overlayHeight - Theme.dp(24), reminderDetailDialog.fitHeight)
            onImplicitContentHeightChanged: reminderDetailDialog.fitHeight = reminderDetailDialog.implicitContentHeight + Theme.dp(36)
            padding: Theme.dp(18)
            cornerRadius: Theme.dp(12)
            contentSpacing: Theme.dp(12)
            title: I18n.t("Nhắc hẹn", "Reminder")
            headerIcon: "reminder"
            headerDivider: true
            headerTrailing: [
                ZIconButton {
                    objectName: "reminderEdit"
                    iconName: "edit"
                    iconColor: ThemeManager.secondaryTextColor
                    tooltip: I18n.t("Sửa nhắc hẹn", "Edit reminder")
                    onClicked: {
                        const rd = popups.reminderDetail;
                        popups.openReminderEditor(rd.reminderId, rd.title, rd.emoji, rd.startTime, rd.repeat);
                        reminderDetailDialog.close();
                    }
                },
                ZIconButton {
                    objectName: "reminderDelete"
                    iconName: "trash"
                    iconColor: ThemeManager.secondaryTextColor
                    tooltip: I18n.t("Xóa nhắc hẹn", "Delete reminder")
                    onClicked: {
                        const reminderId = popups.reminderDetail.reminderId;
                        reminderDetailDialog.close();
                        popups.confirmRemoveReminder(reminderId);
                    }
                }
            ]
            onAboutToShow: reminderDetailDialog.peopleExpanded = false
            onClosed: {
                const dlg = reminderDetailDialog;
                if (popups.reminderDetailItem === dlg) popups.reminderDetailItem = null;
                ZaloClient.reminderBoard.closeDetail();
                dlg.destroy();
            }

            Item {
                id: reminderHeading
                Layout.fillWidth: true
                implicitHeight: reminderHeadingText.height
                ZText {
                    id: reminderEmoji
                    objectName: "reminderDetailEmoji"
                    anchors.left: reminderHeading.left
                    anchors.top: reminderHeading.top
                    visible: popups.reminderDetail.emoji !== ""
                    text: popups.reminderDetail.emoji
                    font.pixelSize: Theme.fontTitle
                }
                Column {
                    id: reminderHeadingText
                    x: reminderEmoji.visible ? Math.ceil(reminderEmoji.implicitWidth) + Theme.dp(10) : 0
                    width: reminderHeading.width - reminderHeadingText.x
                    spacing: Theme.dp(4)
                    ZText {
                        objectName: "reminderDetailTitle"
                        width: reminderHeadingText.width
                        text: popups.reminderDetail.title
                        wrapMode: Text.Wrap
                        maximumLineCount: 6
                        elide: Text.ElideRight
                        font.pixelSize: Theme.fontTitle
                        font.weight: Font.DemiBold
                    }
                    ZText {
                        objectName: "reminderDetailDue"
                        width: reminderHeadingText.width
                        visible: popups.reminderDetail.startTime > 0
                        text: popups.dueLabel(popups.reminderDetail.startTime)
                              + (popups.repeatLabel(popups.reminderDetail.repeat) !== "" ? " · " + popups.repeatLabel(popups.reminderDetail.repeat) : "")
                        wrapMode: Text.Wrap
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                visible: popups.reminderDetail.isGroup
                spacing: Theme.dp(8)
                ZButton {
                    objectName: "reminderAccept"
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    variant: active ? "tonal" : "secondary"
                    active: popups.reminderDetail.myResponse === 1
                    text: I18n.t("Tham gia", "Join") + " (" + popups.reminderDetail.acceptCount + ")"
                    onClicked: if (popups.reminderDetail.myResponse !== 1) ZaloClient.reminderBoard.respond(1)
                }
                ZButton {
                    objectName: "reminderReject"
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    variant: active ? "tonal" : "secondary"
                    active: popups.reminderDetail.myResponse === 2
                    text: I18n.t("Từ chối", "Decline") + " (" + popups.reminderDetail.rejectCount + ")"
                    onClicked: if (popups.reminderDetail.myResponse !== 2) ZaloClient.reminderBoard.respond(2)
                }
            }

            ZText {
                Layout.fillWidth: true
                visible: popups.reminderDetail.loading
                text: I18n.t("Đang tải…", "Loading…")
                font.pixelSize: Theme.fontCaption
                color: ThemeManager.secondaryTextColor
            }

            Flickable {
                id: reminderPeopleFlick
                objectName: "reminderPeople"
                readonly property int labelCount: (reminderDetailDialog.rejectedShown > 0 ? 1 : 0)
                    + (reminderDetailDialog.acceptedTotal > 0 && reminderDetailDialog.rejectedTotal > 0 ? 1 : 0)
                readonly property real listHeight: (reminderDetailDialog.acceptedShown + reminderDetailDialog.rejectedShown) * Theme.dp(36)
                    + reminderPeopleFlick.labelCount * Theme.dp(26)
                readonly property bool overflowing: reminderPeopleFlick.listHeight > reminderPeopleFlick.height + 1
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(reminderPeopleFlick.listHeight,
                    reminderDetailDialog.visiblePeople * Theme.dp(36) + reminderPeopleFlick.labelCount * Theme.dp(26))
                visible: popups.reminderDetail.isGroup && reminderDetailDialog.acceptedTotal + reminderDetailDialog.rejectedTotal > 0
                contentHeight: reminderPeopleFlick.listHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                T.ScrollBar.vertical: ZScrollBar {
                    visible: reminderPeopleFlick.overflowing
                    policy: T.ScrollBar.AlwaysOn
                }
                ColumnLayout {
                    id: reminderPeopleCol
                    width: reminderPeopleFlick.width - Theme.dp(12)
                    height: reminderPeopleFlick.listHeight
                    spacing: 0
                    ReminderGroupLabel {
                        visible: reminderDetailDialog.acceptedTotal > 0 && reminderDetailDialog.rejectedTotal > 0
                        text: I18n.t("Tham gia", "Joining")
                    }
                    Repeater {
                        model: VariantRowModel { rows: TextUtils.sliceList(popups.reminderDetail.accepted, 0, reminderDetailDialog.acceptedShown) }
                        delegate: ReminderPersonRow {}
                    }
                    ReminderGroupLabel {
                        visible: reminderDetailDialog.rejectedShown > 0
                        text: I18n.t("Từ chối", "Declined")
                    }
                    Repeater {
                        model: VariantRowModel { rows: TextUtils.sliceList(popups.reminderDetail.rejected, 0, reminderDetailDialog.rejectedShown) }
                        delegate: ReminderPersonRow {}
                    }
                }
            }

            ZLinkText {
                objectName: "reminderMore"
                Layout.alignment: Qt.AlignRight
                visible: reminderPeopleFlick.visible && reminderDetailDialog.hiddenPeople > 0
                text: reminderDetailDialog.peopleExpanded ? I18n.t("Thu gọn", "Show less")
                      : I18n.t("Xem thêm", "Show more") + " (" + reminderDetailDialog.hiddenPeople + ")"
                hitMargin: Theme.dp(4)
                onClicked: {
                    reminderPeopleFlick.contentY = 0;
                    reminderDetailDialog.peopleExpanded = !reminderDetailDialog.peopleExpanded;
                }
            }
        }
    }

    component ReminderGroupLabel: ZText {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(26)
        verticalAlignment: Text.AlignVCenter
        font.pixelSize: Theme.fontCaption
        font.weight: Font.DemiBold
        color: ThemeManager.secondaryTextColor
    }

    component ReminderPersonRow: RowLayout {
        id: personRow
        required property string id
        required property string name
        required property string avatar
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(36)
        spacing: Theme.dp(10)
        ZAvatar {
            size: 28
            avatarUrl: personRow.avatar
            name: personRow.name
            showStatusDot: false
        }
        ZText {
            Layout.fillWidth: true
            text: personRow.name !== "" ? personRow.name : I18n.t("Thành viên", "Member")
            color: personRow.name !== "" ? ThemeManager.textColor : ThemeManager.secondaryTextColor
            elide: Text.ElideRight
        }
    }
}
