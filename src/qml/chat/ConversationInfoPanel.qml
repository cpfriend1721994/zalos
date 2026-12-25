pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    readonly property bool compactWindow: (Window.window ? Window.window.width : 1000) < Theme.dp(720)
    readonly property bool shortWindow: (Window.window ? Window.window.height : 800) < Theme.dp(600)
    clip: true
    color: ThemeManager.surfaceColor

    readonly property bool isPinned: ZaloClient.currentConversationPinned
    readonly property bool isMuted: ZaloClient.currentConversationMuted
    readonly property int quickActionWidth: Math.max(Theme.dp(48), Math.min(Theme.dp(84), Math.floor((width - Theme.dp(24) - Theme.dp(6) * (infoView.actionColumns - 1)) / infoView.actionColumns)))
    readonly property list<var> ttlLabels: [I18n.t("Tắt", "Off"), I18n.t("1 ngày", "1 day"),
        I18n.t("7 ngày", "7 days"), I18n.t("14 ngày", "14 days")]
    readonly property list<var> noMemberAvatars: []
    readonly property list<var> reminderRepeatLabels: [I18n.t("Không lặp", "No repeat"), I18n.t("Hàng ngày", "Daily"),
        I18n.t("Hàng tuần", "Weekly"), I18n.t("Hàng tháng", "Monthly")]

    ConversationInfoView {
        id: infoView
        client: ZaloClient
        active: root.visible
        onViewerRequested: function(items: var, index: int): void { ImageViewerState.show(items, index); }
    }

    Component {
        id: infoEditComponent
        ConversationInfoEditDialog {
            groupDesc: infoView.groupDesc
            onChangePhotoRequested: groupPhotoDialog.open()
        }
    }

    property string confirmAction: ""
    property string confirmTarget: ""
    property string confirmName: ""
    property string selectedNewOwnerId: ""
    MemberRoster { id: leaveOwnerRoster }
    function askConfirm(action: string, target: string, name: string): void {
        root.confirmAction = action;
        root.confirmTarget = target;
        root.confirmName = name;
        if (action === "leave") {
            root.selectedNewOwnerId = "";
            leaveOwnerRoster.setAll(ZaloClient.groupMembers(ZaloClient.currentConversationId));
        }
        root.confirmPopup().open();
    }

    function dueLabel(ms: real): string {
        return TextUtils.dueLabel(ms, I18n.currentLanguage === "en");
    }

    Component.onCompleted: root.syncReminderDetail()

    Component {
        id: confirmComponent
        ZConfirmDialog {
            id: confirmDialog
            readonly property bool ownerMustPickSuccessor: root.confirmAction === "leave"
                                                           && infoView.myRole === "owner"
                                                           && leaveOwnerRoster.allCount > 0
            maxWidth: ownerMustPickSuccessor ? 380 : 340
            danger: root.confirmAction !== "owner"
            okEnabled: !ownerMustPickSuccessor || root.selectedNewOwnerId !== ""
            okText: root.confirmAction === "disperse" ? I18n.t("Giải tán", "Disband")
                  : root.confirmAction === "owner" ? I18n.t("Chuyển quyền", "Transfer")
                  : root.confirmAction === "block" ? I18n.t("Chặn", "Block")
                  : root.confirmAction === "leave"
                    ? (ownerMustPickSuccessor ? I18n.t("Chuyển quyền & Rời nhóm", "Transfer & Leave")
                                              : I18n.t("Rời nhóm", "Leave"))
                  : I18n.t("Xóa khỏi nhóm", "Remove")
            onAboutToShow: {
                leaveSilentCheck.checked = false;
                leaveDeleteCheck.checked = false;
                leaveOwnerSearch.text = "";
            }
            title: root.confirmAction === "disperse" ? I18n.t("Giải tán nhóm?", "Disband group?")
                 : root.confirmAction === "owner" ? I18n.t("Chuyển quyền trưởng nhóm?", "Transfer ownership?")
                 : root.confirmAction === "block" ? I18n.t("Chặn khỏi nhóm?", "Block from group?")
                 : root.confirmAction === "leave" ? I18n.t("Rời nhóm?", "Leave group?")
                 : I18n.t("Xóa thành viên?", "Remove member?")

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 12

                ZText {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: root.confirmAction === "disperse"
                          ? I18n.t("Tất cả thành viên sẽ bị xóa khỏi nhóm và tin nhắn nhóm sẽ không còn. Không thể hoàn tác.",
                                   "Everyone is removed and the group's messages are gone. This cannot be undone.")
                          : root.confirmAction === "owner"
                            ? I18n.t("%1 sẽ trở thành trưởng nhóm, bạn trở thành thành viên.", "%1 becomes the owner; you become a member.").arg(root.confirmName)
                            : root.confirmAction === "block"
                              ? I18n.t("%1 sẽ bị xóa khỏi nhóm và không thể tự tham gia lại cho đến khi được bỏ chặn.",
                                       "%1 is removed and cannot join again until unblocked.").arg(root.confirmName)
                              : root.confirmAction === "leave"
                                ? (confirmDialog.ownerMustPickSuccessor
                                   ? I18n.t("Bạn là trưởng nhóm. Hãy chọn trưởng nhóm mới trước khi rời nhóm.",
                                            "You are the group owner. Choose a new owner before leaving.")
                                   : I18n.t("Bạn sẽ rời khỏi nhóm này và không còn nhận được tin nhắn của nhóm.",
                                            "You will leave this group and stop receiving its messages."))
                                : I18n.t("Xóa %1 khỏi nhóm?", "Remove %1 from the group?").arg(root.confirmName)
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
                                     (root.Window.window ? root.Window.window.height : 800) - Theme.dp(332))))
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
                                readonly property bool picked: root.selectedNewOwnerId === modelData.id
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
                                        onClicked: root.selectedNewOwnerId = ownerPickRow.modelData.id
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
                                    onClicked: root.selectedNewOwnerId = ownerPickRow.modelData.id
                                }
                            }
                        }
                    }
                }

                ZCheckBox {
                    id: leaveSilentCheck
                    visible: root.confirmAction === "leave"
                    Layout.fillWidth: true
                    checked: false
                    text: I18n.t("Rời nhóm trong im lặng (không thông báo cho thành viên khác)",
                                 "Leave quietly (don't notify other members)")
                    onToggled: function(value: bool): void { leaveSilentCheck.checked = value; }
                }

                ZCheckBox {
                    id: leaveDeleteCheck
                    objectName: "leaveDeleteChatCheck"
                    visible: root.confirmAction === "leave"
                    Layout.fillWidth: true
                    checked: false
                    text: I18n.t("Xóa cả cuộc trò chuyện", "Also delete this chat")
                    onToggled: function(value: bool): void { leaveDeleteCheck.checked = value; }
                }
            }

            onAccepted: {
                const gid = ZaloClient.currentConversationId;
                if (root.confirmAction === "disperse") ZaloClient.disperseGroup(gid);
                else if (root.confirmAction === "owner") ZaloClient.transferGroupOwner(gid, root.confirmTarget);
                else if (root.confirmAction === "kick") ZaloClient.removeMemberFromGroup(gid, root.confirmTarget);
                else if (root.confirmAction === "block") ZaloClient.groupAdmin.setBlocked(gid, root.confirmTarget, true);
                else if (root.confirmAction === "leave") {
                    if (confirmDialog.ownerMustPickSuccessor) {
                        ZaloClient.leaveGroupWithOwner(gid, root.selectedNewOwnerId, leaveSilentCheck.checked,
                                                       leaveDeleteCheck.checked);
                    } else {
                        ZaloClient.leaveGroup(gid, leaveSilentCheck.checked, leaveDeleteCheck.checked);
                    }
                }
            }
        }
    }

    readonly property ReminderDetailView reminderDetail: ZaloClient.reminderDetail

    function repeatLabel(repeat: int): string {
        switch (repeat) {
        case 1: return I18n.t("Hàng ngày", "Daily");
        case 2: return I18n.t("Hàng tuần", "Weekly");
        case 3: return I18n.t("Hàng tháng", "Monthly");
        default: return "";
        }
    }

    Connections {
        target: root.reminderDetail
        function onChanged(): void { root.syncReminderDetail(); }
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
            onAccepted: ZaloClient.blockUser(ZaloClient.currentConversationId)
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
                    onTriggered: { reportMenu.close(); root.reportOtherPopup().open(); }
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
            onAccepted: ZaloClient.deleteConversationWithUndo(deleteHistoryConfirm.pendingId)
        }
    }

    property ConversationInfoEditDialog infoEditItem: null
    property ZConfirmDialog confirmItem: null
    property ZConfirmDialog blockUserItem: null
    property ZPopupMenu reportMenuItem: null
    property ZConfirmDialog reportOtherItem: null
    property ZConfirmDialog deleteHistoryItem: null
    property ZPopupMenu memberMenuItem: null
    property string menuMemberId: ""
    property string menuMemberName: ""
    property string menuMemberRole: "member"
    property ZConfirmDialog reminderEditorItem: null
    property ZConfirmDialog reminderRemoveItem: null
    property ZDialog reminderDetailItem: null
    property string reminderEditId: ""
    property string reminderEditTitle: ""
    property string reminderEditEmoji: ""
    property real reminderEditMs: 0
    property int reminderEditRepeat: 0
    property string reminderRemoveId: ""

    function infoEditPopup(): ConversationInfoEditDialog {
        if (!root.infoEditItem) root.infoEditItem = infoEditComponent.createObject(root) as ConversationInfoEditDialog;
        return root.infoEditItem;
    }
    function confirmPopup(): ZConfirmDialog {
        if (!root.confirmItem) root.confirmItem = confirmComponent.createObject(root) as ZConfirmDialog;
        return root.confirmItem;
    }
    function blockUserPopup(): ZConfirmDialog {
        if (!root.blockUserItem) root.blockUserItem = blockUserComponent.createObject(root) as ZConfirmDialog;
        return root.blockUserItem;
    }
    function reportMenuPopup(): ZPopupMenu {
        if (!root.reportMenuItem) root.reportMenuItem = reportMenuComponent.createObject(root, { parent: root }) as ZPopupMenu;
        return root.reportMenuItem;
    }
    function reportOtherPopup(): ZConfirmDialog {
        if (!root.reportOtherItem) root.reportOtherItem = reportOtherComponent.createObject(root) as ZConfirmDialog;
        return root.reportOtherItem;
    }
    function deleteHistoryPopup(): ZConfirmDialog {
        if (!root.deleteHistoryItem) root.deleteHistoryItem = deleteHistoryComponent.createObject(root) as ZConfirmDialog;
        return root.deleteHistoryItem;
    }
    function memberMenuPopup(): ZPopupMenu {
        if (!root.memberMenuItem) root.memberMenuItem = memberMenuComponent.createObject(root) as ZPopupMenu;
        return root.memberMenuItem;
    }
    function reminderEditorPopup(): ZConfirmDialog {
        if (!root.reminderEditorItem) root.reminderEditorItem = reminderEditorComponent.createObject(root) as ZConfirmDialog;
        return root.reminderEditorItem;
    }
    function reminderRemovePopup(): ZConfirmDialog {
        if (!root.reminderRemoveItem) root.reminderRemoveItem = reminderRemoveComponent.createObject(root) as ZConfirmDialog;
        return root.reminderRemoveItem;
    }
    function reminderDetailPopup(): ZDialog {
        if (!root.reminderDetailItem) root.reminderDetailItem = reminderDetailComponent.createObject(root) as ZDialog;
        return root.reminderDetailItem;
    }
    function openReminderEditor(id: string, title: string, emoji: string, whenMs: real, repeat: int): void {
        root.reminderEditId = id;
        root.reminderEditTitle = title;
        root.reminderEditEmoji = emoji;
        root.reminderEditMs = whenMs;
        root.reminderEditRepeat = repeat;
        root.reminderEditorPopup().open();
    }
    function confirmRemoveReminder(id: string): void {
        root.reminderRemoveId = id;
        root.reminderRemovePopup().open();
    }
    function syncReminderDetail(): void {
        if (root.reminderDetail.active) {
            const popup = root.reminderDetailPopup();
            if (!popup.opened) popup.open();
        } else if (root.reminderDetailItem && root.reminderDetailItem.opened) {
            root.reminderDetailItem.close();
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
            onAccepted: ZaloClient.reminderBoard.remove(root.reminderRemoveId)
        }
    }

    Component {
        id: reminderEditorComponent
        ZConfirmDialog {
            id: reminderDialog
            objectName: "reminderEditorDialog"
            maxWidth: 320
            title: root.reminderEditId !== "" ? I18n.t("Sửa nhắc hẹn", "Edit reminder") : I18n.t("Thêm nhắc hẹn", "Add reminder")
            okEnabled: TextUtils.trimmed(remTitle.text) !== "" && reminderDialog.reminderMs() > 0
            okText: root.reminderEditId !== "" ? I18n.t("Lưu", "Save") : I18n.t("Thêm", "Add")
            function reminderMs(): real {
                return TextUtils.reminderMs(remDate.text, remTime.text);
            }
            onAboutToShow: {
                const whenMs = root.reminderEditMs > 0 ? root.reminderEditMs : TextUtils.nowMs() + 3600000;
                remTitle.text = root.reminderEditTitle;
                remEmoji.text = root.reminderEditEmoji !== "" ? root.reminderEditEmoji : "⏰";
                remDate.text = TextUtils.localDateText(whenMs);
                remTime.text = TextUtils.localTimeText(whenMs);
                remRepeat.currentIndex = root.reminderEditRepeat;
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
                        model: root.reminderRepeatLabels
                    }
                }
            }
            onAccepted: infoView.saveReminder(root.reminderEditId, remTitle.text, remDate.text, remTime.text, remEmoji.text, remRepeat.currentIndex)
        }
    }

    Component {
        id: reminderDetailComponent
        ZDialog {
            id: reminderDetailDialog
            objectName: "reminderDetailDialog"
            readonly property real overlayHeight: T.Overlay.overlay !== null ? T.Overlay.overlay.height : root.height
            readonly property int visiblePeople: Math.max(3, Math.min(7, Math.floor((reminderDetailDialog.overlayHeight - Theme.dp(330)) / Theme.dp(36))))
            readonly property int acceptedTotal: root.reminderDetail.accepted.length
            readonly property int rejectedTotal: root.reminderDetail.rejected.length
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
            width: Math.min((T.Overlay.overlay !== null ? T.Overlay.overlay.width : root.width) - Theme.dp(32), Theme.dp(480))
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
                        const rd = root.reminderDetail;
                        root.openReminderEditor(rd.reminderId, rd.title, rd.emoji, rd.startTime, rd.repeat);
                        reminderDetailDialog.close();
                    }
                },
                ZIconButton {
                    objectName: "reminderDelete"
                    iconName: "trash"
                    iconColor: ThemeManager.secondaryTextColor
                    tooltip: I18n.t("Xóa nhắc hẹn", "Delete reminder")
                    onClicked: {
                        const reminderId = root.reminderDetail.reminderId;
                        reminderDetailDialog.close();
                        root.confirmRemoveReminder(reminderId);
                    }
                }
            ]
            onAboutToShow: reminderDetailDialog.peopleExpanded = false
            onClosed: ZaloClient.reminderBoard.closeDetail()

            Item {
                id: reminderHeading
                Layout.fillWidth: true
                implicitHeight: reminderHeadingText.height
                ZText {
                    id: reminderEmoji
                    objectName: "reminderDetailEmoji"
                    anchors.left: reminderHeading.left
                    anchors.top: reminderHeading.top
                    visible: root.reminderDetail.emoji !== ""
                    text: root.reminderDetail.emoji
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
                        text: root.reminderDetail.title
                        wrapMode: Text.Wrap
                        maximumLineCount: 6
                        elide: Text.ElideRight
                        font.pixelSize: Theme.fontTitle
                        font.weight: Font.DemiBold
                    }
                    ZText {
                        objectName: "reminderDetailDue"
                        width: reminderHeadingText.width
                        visible: root.reminderDetail.startTime > 0
                        text: root.dueLabel(root.reminderDetail.startTime)
                              + (root.repeatLabel(root.reminderDetail.repeat) !== "" ? " · " + root.repeatLabel(root.reminderDetail.repeat) : "")
                        wrapMode: Text.Wrap
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                visible: root.reminderDetail.isGroup
                spacing: Theme.dp(8)
                ZButton {
                    objectName: "reminderAccept"
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    variant: active ? "tonal" : "secondary"
                    active: root.reminderDetail.myResponse === 1
                    text: I18n.t("Tham gia", "Join") + " (" + root.reminderDetail.acceptCount + ")"
                    onClicked: if (root.reminderDetail.myResponse !== 1) ZaloClient.reminderBoard.respond(1)
                }
                ZButton {
                    objectName: "reminderReject"
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    variant: active ? "tonal" : "secondary"
                    active: root.reminderDetail.myResponse === 2
                    text: I18n.t("Từ chối", "Decline") + " (" + root.reminderDetail.rejectCount + ")"
                    onClicked: if (root.reminderDetail.myResponse !== 2) ZaloClient.reminderBoard.respond(2)
                }
            }

            ZText {
                Layout.fillWidth: true
                visible: root.reminderDetail.loading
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
                visible: root.reminderDetail.isGroup && reminderDetailDialog.acceptedTotal + reminderDetailDialog.rejectedTotal > 0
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
                        model: VariantRowModel { rows: TextUtils.sliceList(root.reminderDetail.accepted, 0, reminderDetailDialog.acceptedShown) }
                        delegate: ReminderPersonRow {}
                    }
                    ReminderGroupLabel {
                        visible: reminderDetailDialog.rejectedShown > 0
                        text: I18n.t("Từ chối", "Declined")
                    }
                    Repeater {
                        model: VariantRowModel { rows: TextUtils.sliceList(root.reminderDetail.rejected, 0, reminderDetailDialog.rejectedShown) }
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

    component QuickAction: ColumnLayout {
        id: qa
        property string iconName: ""
        property string caption: ""
        property bool active: false
        property bool actionEnabled: true
        property bool danger: false
        readonly property int circleSize: Math.min(Theme.dp(36), Math.max(Theme.dp(28), root.quickActionWidth - Theme.dp(6)))
        signal triggered()

        spacing: Theme.dp(6)
        Layout.preferredWidth: Theme.dp(76)
        Layout.alignment: Qt.AlignTop
        Accessible.role: Accessible.Button
        Accessible.name: qa.caption
        Accessible.onPressAction: if (qa.actionEnabled) qa.triggered()

        Rectangle {
            objectName: "quickActionCircle"
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: qa.circleSize
            Layout.preferredHeight: qa.circleSize
            radius: width / 2
            opacity: qa.actionEnabled ? 1.0 : 0.5
            color: qa.active ? ThemeManager.accentTonalColor
                             : (qaMouse.containsMouse ? ThemeManager.inputFillHoverColor : ThemeManager.inputFillColor)

            ZIcon {
                anchors.centerIn: parent
                name: qa.iconName
                size: 18
                color: qa.danger ? Theme.badgeRed : (qa.active ? ThemeManager.accentTonalTextColor : ThemeManager.textColor)
            }

            MouseArea {
                id: qaMouse
                anchors.fill: parent
                enabled: qa.actionEnabled
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: qa.triggered()
            }
        }

        ZText {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: qa.caption
            font.pixelSize: Theme.fontCaption
            color: ThemeManager.secondaryTextColor
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            elide: Text.ElideRight
            Layout.preferredHeight: Math.ceil(font.pixelSize * 2.8)
            verticalAlignment: Text.AlignTop
        }
    }

    function openMemberMenu(anchor: Item, id: string, name: string, role: string): void {
        const px = PopupPlacement.mapX(anchor, T.Overlay.overlay, anchor.width, anchor.height);
        const py = PopupPlacement.mapY(anchor, T.Overlay.overlay, anchor.width, anchor.height);
        root.menuMemberId = id;
        root.menuMemberName = name;
        root.menuMemberRole = role;
        const menu = root.memberMenuPopup();
        menu.x = px - menu.width;
        menu.y = py + Theme.dp(4);
        menu.open();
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
                    visible: infoView.myRole === "owner"
                    icon: root.menuMemberRole === "admin" ? "group_remove" : "user_check"
                    label: root.menuMemberRole === "admin" ? I18n.t("Gỡ quyền phó nhóm", "Remove as deputy")
                                                             : I18n.t("Thêm làm phó nhóm", "Make deputy")
                    onTriggered: {
                        memberMenu.close();
                        ZaloClient.setGroupDeputy(ZaloClient.currentConversationId, root.menuMemberId,
                                                  root.menuMemberRole !== "admin");
                    }
                }
                ZMenuRow {
                    visible: infoView.myRole === "owner"
                    icon: "shield"
                    label: I18n.t("Chuyển quyền trưởng nhóm", "Transfer ownership")
                    onTriggered: {
                        memberMenu.close();
                        root.askConfirm("owner", root.menuMemberId, root.menuMemberName);
                    }
                }
                ZMenuRow {
                    icon: "group_remove"
                    danger: true
                    label: I18n.t("Xóa khỏi nhóm", "Remove from group")
                    onTriggered: {
                        memberMenu.close();
                        root.askConfirm("kick", root.menuMemberId, root.menuMemberName);
                    }
                }
                ZMenuRow {
                    icon: "block"
                    danger: true
                    label: I18n.t("Chặn khỏi nhóm", "Block from group")
                    onTriggered: {
                        memberMenu.close();
                        root.askConfirm("block", root.menuMemberId, root.menuMemberName);
                    }
                }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        ZScrollView {
            id: bodyScroll
            objectName: "infoScroll"
            T.ScrollBar.vertical.objectName: "infoScrollBar"
            visible: infoView.detailSection === ""
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width

            ColumnLayout {
                width: bodyScroll.width
                spacing: Theme.dp(16)

                RowLayout {
                    visible: root.compactWindow
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dp(8)
                    Layout.rightMargin: Theme.dp(16)
                    spacing: 0

                    ZIconButton {
                        objectName: "infoBackButton"
                        visible: root.compactWindow
                        iconName: "arrow_left"
                        iconSize: 16
                        tooltip: I18n.t("Quay lại cuộc trò chuyện", "Back to the chat")
                        onClicked: ZaloClient.ui.toggleConversationInfo()
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.dp(24)
                    Layout.leftMargin: Theme.dp(16)
                    Layout.rightMargin: Theme.dp(16)
                    spacing: Theme.dp(8)

                    Item {
                        objectName: "infoAvatarBox"
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: Theme.dp(88)
                        Layout.preferredHeight: Theme.dp(88)

                        ZAvatar {
                            anchors.fill: parent
                            size: 88
                            avatarUrl: ZaloClient.currentConversationAvatar
                            name: ZaloClient.currentConversationName
                            isGroup: ZaloClient.currentConversationIsGroup
                            isVerified: ZaloClient.currentConversationIsOfficial || ZaloClient.currentConversationIsCloud
                            memberCount: ZaloClient.currentConversationMemberCount
                            memberAvatars: ZaloClient.currentConversationIsGroup ? ZaloClient.groupComposite(ZaloClient.currentConversationId, ZaloClient.currentConversationMemberCount) : root.noMemberAvatars
                        }

                        MouseArea {
                            id: mouseAreaTip1
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: (!ZaloClient.currentConversationIsGroup || ZaloClient.currentConversationAvatar !== "")
                                         ? Qt.PointingHandCursor : Qt.ArrowCursor
                            onClicked: infoView.openAvatar()
                            ZLazyTip {
                                host: mouseAreaTip1
                                shown: mouseAreaTip1.containsMouse && (!ZaloClient.currentConversationIsGroup || ZaloClient.currentConversationAvatar !== "")
                                text: ZaloClient.currentConversationAvatar === ""
                                          ? I18n.t("Xem thông tin cá nhân", "View profile")
                                          : (ZaloClient.currentConversationIsGroup
                                                 ? I18n.t("Xem ảnh đại diện nhóm", "View group avatar")
                                                 : I18n.t("Xem ảnh đại diện", "View profile picture"))
                            }
                        }

                        ZFilePicker {
                            id: groupPhotoDialog
                            title: I18n.t("Chọn ảnh nhóm", "Choose the group photo")
                            nameFilters: [I18n.t("Hình ảnh (*.jpg *.jpeg *.png *.webp)", "Images (*.jpg *.jpeg *.png *.webp)")]
                            onAccepted: {
                                const dialog = root.infoEditPopup();
                                dialog.pendingAvatarUrl = groupPhotoDialog.selectedFile;
                                dialog.pendingAvatarPath = TextUtils.urlText(groupPhotoDialog.selectedFile);
                                dialog.open();
                            }
                            onRejected: root.infoEditPopup().open()
                        }
                    }

                    RowLayout {
                        id: nameEditRow
                        Layout.alignment: Qt.AlignHCenter
                        Layout.fillWidth: true
                        Layout.topMargin: Theme.dp(4)
                        spacing: Theme.dp(8)

                        Item {
                            visible: renameButton.visible
                            Layout.preferredWidth: Theme.dp(24)
                            Layout.preferredHeight: Theme.dp(24)
                        }

                        ZText {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: ZaloClient.currentConversationIsDeleted ? I18n.t("Người dùng Zalo", "Zalo user") : ZaloClient.currentConversationName
                            font.weight: Font.DemiBold
                            font.pixelSize: Theme.fontTitle
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }

                        ZIconButton {
                            id: renameButton
                            visible: infoView.canRename
                            Layout.preferredWidth: Theme.dp(24)
                            Layout.preferredHeight: Theme.dp(24)
                            iconName: "edit"
                            iconSize: 14
                            iconColor: ThemeManager.secondaryTextColor
                            tooltip: ZaloClient.currentConversationIsGroup ? I18n.t("Sửa tên và mô tả nhóm", "Edit group name and description")
                                                                           : I18n.t("Đổi biệt danh", "Edit alias")
                            onClicked: root.infoEditPopup().openEditor()
                        }
                    }

                    Rectangle {
                        visible: infoView.isCommunity
                        Layout.alignment: Qt.AlignHCenter
                        implicitWidth: communityBadgeRow.implicitWidth + Theme.dp(16)
                        implicitHeight: communityBadgeRow.implicitHeight + Theme.dp(6)
                        radius: Theme.dp(10)
                        color: ThemeManager.inputFillColor
                        border.color: ThemeManager.borderColor
                        border.width: 1

                        RowLayout {
                            id: communityBadgeRow
                            anchors.centerIn: parent
                            spacing: Theme.dp(4)
                            ZIcon { name: "group"; size: 12; color: Theme.zaloBlue }
                            ZText {
                                font.pixelSize: Theme.fontCaption
                                font.weight: Font.Medium
                                color: ThemeManager.secondaryTextColor
                                text: I18n.t("Cộng đồng", "Community")
                            }
                        }
                    }

                    ZText {
                        id: groupDescText
                        visible: ZaloClient.currentConversationIsGroup && infoView.groupDesc !== ""
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        maximumLineCount: 3
                        elide: Text.ElideRight
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                        text: infoView.groupDesc
                    }
                }

                GridLayout {
                    objectName: "infoQuickActions"
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: Theme.dp(8)
                    columns: infoView.actionColumns
                    rowSpacing: Theme.dp(8)
                    columnSpacing: Theme.dp(6)

                    QuickAction {
                        Layout.preferredWidth: root.quickActionWidth
                        actionEnabled: infoView.hasConversation
                        iconName: root.isMuted ? "bell_off" : "bell"
                        active: root.isMuted
                        caption: root.isMuted ? I18n.t("Bật thông báo", "Unmute") : I18n.t("Tắt thông báo", "Mute")
                        onTriggered: ZaloClient.muteConversation(ZaloClient.currentConversationId)
                    }

                    QuickAction {
                        Layout.preferredWidth: root.quickActionWidth
                        actionEnabled: infoView.hasConversation
                        iconName: "pin"
                        active: root.isPinned
                        caption: root.isPinned ? I18n.t("Bỏ ghim", "Unpin") : I18n.t("Ghim hội thoại", "Pin chat")
                        onTriggered: ZaloClient.pinConversation(ZaloClient.currentConversationId)
                    }

                    QuickAction {
                        objectName: "infoHideRow"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: infoView.showHide
                        actionEnabled: infoView.hasConversation
                        iconName: infoView.hiddenNow ? "eye" : "eye_off"
                        caption: infoView.hiddenNow ? I18n.t("Bỏ ẩn", "Unhide") : I18n.t("Ẩn trò chuyện", "Hide chat")
                        onTriggered: ZaloClient.requestHiddenFlow(infoView.hiddenNow ? "unhide" : "hide",
                                                                  ZaloClient.currentConversationId, true)
                    }

                    QuickAction {
                        objectName: "infoAddMemberAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: infoView.showAdd
                        actionEnabled: infoView.hasConversation
                        iconName: "user_add"
                        caption: I18n.t("Thêm thành viên", "Add member")
                        onTriggered: ZaloClient.ui.openAddMembers(ZaloClient.currentConversationId)
                    }

                    QuickAction {
                        objectName: "infoManageGroupAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: infoView.showManage
                        actionEnabled: infoView.hasConversation
                        iconName: "settings"
                        caption: I18n.t("Quản lý nhóm", "Manage group")
                        onTriggered: ZaloClient.groupAdmin.openManage(ZaloClient.currentConversationId)
                    }

                    QuickAction {
                        id: blockAction
                        objectName: "infoBlockAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: infoView.showBlockReport
                        actionEnabled: infoView.hasConversation
                        active: ZaloClient.currentConversationBlocked
                        iconName: "block"
                        caption: ZaloClient.currentConversationBlocked ? I18n.t("Bỏ chặn", "Unblock") : I18n.t("Chặn", "Block")
                        onTriggered: {
                            if (ZaloClient.currentConversationBlocked) ZaloClient.unblockUser(ZaloClient.currentConversationId);
                            else root.blockUserPopup().open();
                        }
                    }

                    QuickAction {
                        objectName: "infoDeleteHistoryAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: infoView.showDeleteHistory
                        actionEnabled: infoView.hasConversation
                        danger: true
                        iconName: "trash"
                        caption: I18n.t("Xóa hội thoại", "Delete conversation")
                        onTriggered: root.deleteHistoryPopup().open()
                    }

                    QuickAction {
                        id: reportAction
                        objectName: "infoReportAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: infoView.showBlockReport
                        actionEnabled: infoView.hasConversation
                        danger: true
                        iconName: "flag"
                        caption: I18n.t("Báo xấu", "Report")
                        onTriggered: {
                            const menu = root.reportMenuPopup();
                            PopupPlacement.placeMenuAtItem(menu, reportAction, root, reportAction.width / 2, reportAction.height);
                            menu.open();
                        }
                    }

                    QuickAction {
                        objectName: "infoDisbandGroupAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: infoView.showDisband
                        actionEnabled: infoView.hasConversation
                        danger: true
                        iconName: "group_disband"
                        caption: I18n.t("Giải tán", "Disband")
                        onTriggered: root.askConfirm("disperse", "", "")
                    }

                    QuickAction {
                        objectName: "infoLeaveGroupAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: infoView.showLeave
                        actionEnabled: infoView.hasConversation
                        danger: true
                        iconName: "logout"
                        caption: I18n.t("Rời nhóm", "Leave group")
                        onTriggered: root.askConfirm("leave", "", "")
                    }
                }

                ZDivider {
                    visible: infoView.hasConversation && !ZaloClient.currentConversationIsCloud && !ZaloClient.currentConversationIsOfficial
                    Layout.leftMargin: Theme.dp(8)
                    Layout.rightMargin: Theme.dp(8)
                }

                RowLayout {
                    objectName: "autoDeleteSection"
                    visible: infoView.hasConversation && !ZaloClient.currentConversationIsCloud && !ZaloClient.currentConversationIsOfficial
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dp(16)
                    Layout.rightMargin: Theme.dp(16)
                    spacing: Theme.dp(8)

                    ZIcon { name: "timer"; size: 16; color: Theme.zaloBlue }
                    ZText {
                        Layout.fillWidth: true
                        text: I18n.t("Tin nhắn tự xóa", "Disappearing messages")
                        font.weight: Font.DemiBold
                        wrapMode: Text.Wrap
                        Layout.minimumWidth: Theme.dp(90)
                    }
                    ZComboBox {
                        objectName: "ttlCombo"
                        chromeMinimumWidth: Theme.dp(72)
                        model: root.ttlLabels
                        currentIndex: infoView.ttlIndex
                        onActivated: function(idx: int): void { infoView.setTtlIndex(idx); }
                    }
                }

                ZDivider {
                    visible: infoView.hasConversation
                    Layout.leftMargin: Theme.dp(8)
                    Layout.rightMargin: Theme.dp(8)
                }

                ColumnLayout {
                    visible: infoView.hasConversation
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dp(12)
                    Layout.rightMargin: Theme.dp(12)
                    spacing: Theme.dp(6)

                    InfoSectionHeader {
                        objectName: "infoSectionReminders"
                        iconName: "reminder"
                        title: I18n.t("Nhắc hẹn", "Reminders")
                        count: ZaloClient.reminderBoard.items.length
                        showAdd: true
                        addTip: I18n.t("Thêm nhắc hẹn", "Add reminder")
                        onActivated: infoView.detailSection = "reminders"
                        onAddRequested: root.openReminderEditor("", "", "", 0, 0)
                    }

                    Repeater {
                        model: VariantRowModel { rows: TextUtils.sliceList(ZaloClient.reminderBoard.items, 0, 3) }
                        delegate: Rectangle {
                            id: remRow
                            required property string emoji
                            required property string title
                            required property real startTime
                            required property string id
                            Layout.fillWidth: true
                            implicitHeight: Math.max(Theme.dp(42), remRowLayout.implicitHeight + Theme.dp(8))
                            radius: Theme.dp(6)
                            color: remRowMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                            MouseArea {
                                id: remRowMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: ZaloClient.reminderBoard.openDetail(remRow.id)
                            }
                            RowLayout {
                                id: remRowLayout
                                anchors.fill: parent
                                anchors.leftMargin: Theme.dp(4)
                                anchors.rightMargin: Theme.dp(4)
                                spacing: Theme.dp(8)
                                ZIcon {
                                    name: "reminder"
                                    size: 16
                                    color: ThemeManager.iconColor
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 0
                                    Text {
                                        id: remTitleText
                                        Layout.fillWidth: true
                                        text: ZaloClient.linkifyText(remRow.title)
                                        textFormat: Text.StyledText
                                        linkColor: Theme.linkColor
                                        onLinkActivated: function(link: string): void { ZaloClient.openLink(link); }
                                        HoverHandler { cursorShape: remTitleText.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor }
                                        wrapMode: Text.WordWrap
                                        maximumLineCount: 2
                                        elide: Text.ElideRight
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontBody
                                        color: ThemeManager.textColor
                                    }
                                    ZText {
                                        Layout.fillWidth: true
                                        visible: text !== ""
                                        text: root.dueLabel(remRow.startTime)
                                        font.pixelSize: Theme.fontCaption
                                        color: ThemeManager.secondaryTextColor
                                    }
                                }
                                Rectangle {
                                    Layout.preferredWidth: Theme.dp(26)
                                    Layout.preferredHeight: Theme.dp(26)
                                    radius: width / 2
                                    opacity: remRowMouse.containsMouse || remDelMouse.containsMouse || InputActivity.touchActive ? 1 : 0
                                    color: remDelMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                                    ZIcon { anchors.centerIn: parent; name: "trash"; size: 14; color: Theme.badgeRed }
                                    MouseArea {
                                        id: remDelMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: root.confirmRemoveReminder(remRow.id)
                                    }
                                }
                            }
                            ZLazyTip {
                                host: remRow
                                shown: remRowMouse.containsMouse && remRow.title !== ""
                                openDelay: 400
                                text: remRow.title + "\n" + root.dueLabel(remRow.startTime)
                            }
                        }
                    }
                }

                ZDivider {
                    visible: ZaloClient.currentConversationIsGroup && infoView.hasConversation
                    Layout.leftMargin: Theme.dp(8)
                    Layout.rightMargin: Theme.dp(8)
                }

                InfoMembersSection {
                    visible: ZaloClient.currentConversationIsGroup && infoView.hasConversation
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dp(12)
                    Layout.rightMargin: Theme.dp(12)
                    memberPreview: infoView.memberPreview
                    membersCount: infoView.membersCount
                    myRole: infoView.myRole
                    menuOpenFor: root.memberMenuItem !== null && root.memberMenuItem.opened ? root.menuMemberId : ""
                    onDetailRequested: infoView.detailSection = "members"
                    onMemberMenuRequested: function(anchor: Item, id: string, name: string, role: string): void {
                        root.openMemberMenu(anchor, id, name, role);
                    }
                }

                ZDivider {
                    visible: infoView.hasConversation
                    Layout.leftMargin: Theme.dp(8)
                    Layout.rightMargin: Theme.dp(8)
                }

                InfoSharedPreviews {
                    visible: infoView.hasConversation
                    Layout.fillWidth: true
                    sharedMedia: infoView.sharedMedia
                    sharedFiles: infoView.sharedFiles
                    sharedLinks: infoView.sharedLinks
                    onSectionRequested: function(section: string): void { infoView.detailSection = section; }
                    onOpenViewerRequested: function(msgId: string): void { infoView.openViewer(msgId); }
                }

                Item { Layout.preferredHeight: 12 }
            }
        }

        Loader {
            id: detailLoader
            objectName: "infoDetailLoader"
            Layout.fillWidth: true
            Layout.fillHeight: true
            active: infoView.detailSection !== ""
            visible: active
            sourceComponent: ConversationInfoDetailView {
                section: infoView.detailSection
                reminders: ZaloClient.reminderBoard.items
                members: infoView.members
                totalMemberCount: ZaloClient.currentConversationMemberCount
                myRole: infoView.myRole
                sharedMedia: infoView.sharedMedia
                sharedFiles: infoView.sharedFiles
                sharedLinks: infoView.sharedLinks
                onBackRequested: infoView.detailSection = ""
                onAddReminderRequested: root.openReminderEditor("", "", "", 0, 0)
                onDeleteReminderRequested: function(id: string): void { root.confirmRemoveReminder(id); }
                onOpenViewerRequested: function(msgId: string): void { infoView.openViewer(msgId); }
                onMemberMenuRequested: function(anchor: Item, id: string, name: string, role: string): void {
                    root.openMemberMenu(anchor, id, name, role);
                }
            }
        }
    }
}
