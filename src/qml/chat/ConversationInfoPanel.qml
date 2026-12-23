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
    readonly property bool hasConversation: ZaloClient.currentConversationId !== ""
    property string groupDesc: ""

    ConversationInfoEditDialog {
        id: infoEditDialog
        groupDesc: root.groupDesc
        onChangePhotoRequested: groupPhotoDialog.open()
    }

    function refreshGroupDesc(): void {
        root.groupDesc = ZaloClient.groupDescription(ZaloClient.currentConversationId);
    }
    property bool hideHiddenNow: false
    property bool hideCanHide: false
    function refreshHide(): void {
        root.hideHiddenNow = ZaloClient.isConversationHidden(ZaloClient.currentConversationId);
        root.hideCanHide = ZaloClient.canHideConversation(ZaloClient.currentConversationId);
    }
    readonly property bool showHide: root.hasConversation && !ZaloClient.currentConversationIsCloud && (root.hideHiddenNow || root.hideCanHide)
    readonly property bool showManage: ZaloClient.currentConversationIsGroup && root.isGroupAdmin
    readonly property bool showAdd: root.canAddGroupMembers
    readonly property bool showDisband: ZaloClient.currentConversationIsGroup && root.myRole === "owner"
    readonly property bool showLeave: ZaloClient.currentConversationIsGroup
    readonly property bool showDeleteHistory: root.hasConversation && !ZaloClient.currentConversationIsCloud
    readonly property bool showBlockReport: root.hasConversation && !ZaloClient.currentConversationIsGroup
        && !ZaloClient.currentConversationIsCloud && !ZaloClient.currentConversationIsOfficial
    readonly property int actionCount: 2 + (root.showHide ? 1 : 0) + (root.showManage ? 1 : 0) + (root.showAdd ? 1 : 0)
        + (root.showDeleteHistory ? 1 : 0) + (root.showBlockReport ? 2 : 0) + (root.showDisband ? 1 : 0) + (root.showLeave ? 1 : 0)
    readonly property int actionRows: Math.max(1, Math.ceil(root.actionCount / 3))
    readonly property int actionCols: Math.max(1, Math.ceil(root.actionCount / root.actionRows))
    readonly property int quickActionCount: root.actionCols
    readonly property int quickActionWidth: Math.max(Theme.dp(48), Math.min(Theme.dp(84), Math.floor((width - Theme.dp(24) - Theme.dp(6) * (quickActionCount - 1)) / quickActionCount)))
    property double curAutoDeleteTtl: 0
    readonly property list<int> ttlOptions: [0, 86400000, 604800000, 1209600000]
    readonly property list<var> ttlLabels: [I18n.t("Tắt", "Off"), I18n.t("1 ngày", "1 day"),
        I18n.t("7 ngày", "7 days"), I18n.t("14 ngày", "14 days")]
    function refreshTtl(): void {
        root.curAutoDeleteTtl = ZaloClient.conversationAutoDelete(ZaloClient.currentConversationId);
    }
    function ttlIndex(): int {
        if (root.curAutoDeleteTtl <= 0) return 0;
        if (root.curAutoDeleteTtl < 604800000) return 1;
        if (root.curAutoDeleteTtl < 1209600000) return 2;
        return 3;
    }
    function ttlMs(index: int): int {
        return root.ttlOptions[index];
    }
    function setTtlIndex(index: int): void {
        ZaloClient.setConversationAutoDelete(ZaloClient.currentConversationId, root.ttlMs(index));
        root.refreshTtl();
    }
    readonly property bool isGroupAdmin: root.myRole === "owner" || root.myRole === "admin"
    readonly property bool isCommunity: {
        ZaloClient.groupAdmin.isCommunity;
        return ZaloClient.currentConversationIsGroup && ZaloClient.groupAdmin.isCommunityFor(ZaloClient.currentConversationId);
    }
    readonly property bool canEditGroupInfo: {
        ZaloClient.groupAdmin.settingsRevision;
        root.myRole;
        return ZaloClient.groupAdmin.canEditInfo(ZaloClient.currentConversationId);
    }
    readonly property bool canAddGroupMembers: {
        ZaloClient.groupAdmin.settingsRevision;
        root.myRole;
        return ZaloClient.currentConversationCanCreateGroup && ZaloClient.groupAdmin.canAddMembers(ZaloClient.currentConversationId);
    }
    Connections {
        target: ZaloClient
        function onConversationFlagsChanged(): void { root.refreshTtl(); root.refreshHide(); }
        function onCurrentConversationChanged(): void { root.refreshTtl(); root.refreshHide(); root.refreshGroupDesc(); }
        function onGroupDescriptionChanged(groupId: string): void {
            if (groupId === ZaloClient.currentConversationId) root.refreshGroupDesc();
        }
    }

    property list<var> members
    readonly property int membersCount: root.members.length
    property string myRole: ""
    property string detailSection: ""
    property string trackedConvId: ""
    readonly property int memberLimit: 4
    property list<var> memberPreview
    property list<var> sharedMedia
    property list<var> sharedFiles
    property list<var> sharedLinks
    property list<var> avatarViewerItems: []
    readonly property list<var> noMemberAvatars: []
    readonly property list<var> reminderRepeatLabels: [I18n.t("Không lặp", "No repeat"), I18n.t("Hàng ngày", "Daily"),
        I18n.t("Hàng tuần", "Weekly"), I18n.t("Hàng tháng", "Monthly")]

    function trimmedText(text: string): string {
        return TextUtils.trimmed(text);
    }

    function refreshMembers(): void {
        if (!root.visible || !ZaloClient.currentConversationIsGroup) {
            root.members = [];
            root.memberPreview = [];
            root.myRole = "";
            return;
        }
        const cid = ZaloClient.currentConversationId;
        const limit = root.memberLimit;
        const all = ZaloClient.groupMembers(cid);
        const preview = TextUtils.sliceList(all, 0, limit);
        const role = ZaloClient.myGroupRole(cid);
        root.members = all;
        root.memberPreview = preview;
        root.myRole = role;
    }

    function refreshShared(): void {
        if (!root.visible) return;
        const cid = ZaloClient.currentConversationId;
        root.sharedMedia = ZaloClient.sharedItemsForConversation(cid, "media", 200);
        root.sharedFiles = ZaloClient.sharedItemsForConversation(cid, "file", 100);
        root.sharedLinks = ZaloClient.sharedItemsForConversation(cid, "link", 100);
    }

    function requestServerShared(): void {
        if (!root.visible || ZaloClient.currentConversationId === "") return;
        ZaloClient.fetchConversationSharedMedia(ZaloClient.currentConversationId);
    }

    property list<var> sharedViewerItems: []
    property int foundViewerIdx: -1
    function openSharedViewer(msgId: string): void {
        root.sharedViewerItems = ZaloClient.sharedItemsForConversation(ZaloClient.currentConversationId, "media", 60);
        if (root.sharedViewerItems.length > 0) {
            root.foundViewerIdx = Math.max(0, ZaloClient.msgIndexIn(root.sharedViewerItems, msgId));
            ImageViewerState.show(root.sharedViewerItems, root.foundViewerIdx);
        }
    }
    function openViewer(msgId: string): void {
        root.foundViewerIdx = ZaloClient.messageModel.mediaIndexOf(msgId);
        if (root.foundViewerIdx >= 0) {
            root.sharedViewerItems = ZaloClient.messageModel.mediaItems();
            ImageViewerState.show(root.sharedViewerItems, root.foundViewerIdx);
            return;
        }
        root.openSharedViewer(msgId);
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
        confirmDialog.open();
    }

    function dueLabel(ms: real): string {
        return TextUtils.dueLabel(ms, I18n.currentLanguage === "en");
    }

    function consumeSectionRequest(): void {
        const section = ZaloClient.ui.takeConversationInfoSection();
        if (section !== "") root.detailSection = section;
    }

    Component.onCompleted: {
        if (root.reminderDetail.active) reminderDetailDialog.open();
        root.trackedConvId = ZaloClient.currentConversationId;
        root.refreshMembers();
        root.refreshShared();
        root.requestServerShared();
        root.refreshTtl();
        root.refreshHide();
        root.refreshGroupDesc();
        root.consumeSectionRequest();
    }
    onVisibleChanged: {
        if (!root.visible) root.detailSection = "";
        root.refreshMembers();
        root.refreshShared();
        root.requestServerShared();
    }
    Connections {
        target: ZaloClient
        function onCurrentConversationChanged(): void {
            const cid = ZaloClient.currentConversationId;
            const switched = cid !== root.trackedConvId;
            root.trackedConvId = cid;
            if (switched) {
                root.detailSection = "";
            }
            root.refreshMembers();
            root.refreshShared();
            if (switched) root.requestServerShared();
        }
        function onGroupMembersChanged(groupId: string): void {
            if (groupId === ZaloClient.currentConversationId) root.refreshMembers();
        }
        function onSharedMediaUpdated(convId: string): void {
            if (convId === ZaloClient.currentConversationId) root.refreshShared();
        }
    }
    Connections {
        target: ZaloClient.ui
        function onConversationInfoSectionRequested(): void { root.consumeSectionRequest(); }
    }
    Connections {
        target: ZaloClient.messageModel
        function onRowsInserted(): void { sharedTimer.restart(); }
        function onModelReset(): void { sharedTimer.restart(); }
        function onRowsRemoved(): void { sharedTimer.restart(); }
    }
    Timer { id: sharedTimer; interval: 400; onTriggered: root.refreshShared() }

    ZConfirmDialog {
        id: confirmDialog
        readonly property bool ownerMustPickSuccessor: root.confirmAction === "leave"
                                                       && root.myRole === "owner"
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
                    Layout.preferredHeight: Math.min(Theme.dp(200), Math.max(Theme.dp(44), leaveOwnerList.contentHeight + Theme.dp(8)))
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
        }

        onAccepted: {
            const gid = ZaloClient.currentConversationId;
            if (root.confirmAction === "disperse") ZaloClient.disperseGroup(gid);
            else if (root.confirmAction === "owner") ZaloClient.transferGroupOwner(gid, root.confirmTarget);
            else if (root.confirmAction === "kick") ZaloClient.removeMemberFromGroup(gid, root.confirmTarget);
            else if (root.confirmAction === "block") ZaloClient.groupAdmin.setBlocked(gid, root.confirmTarget, true);
            else if (root.confirmAction === "leave") {
                if (confirmDialog.ownerMustPickSuccessor) {
                    ZaloClient.leaveGroupWithOwner(gid, root.selectedNewOwnerId, leaveSilentCheck.checked);
                } else {
                    ZaloClient.leaveGroup(gid, leaveSilentCheck.checked);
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
        function onChanged(): void {
            if (root.reminderDetail.active && !reminderDetailDialog.opened) reminderDetailDialog.open();
            else if (!root.reminderDetail.active && reminderDetailDialog.opened) reminderDetailDialog.close();
        }
    }

    function reminderMs(): real {
        return TextUtils.reminderMs(remDate.text, remTime.text);
    }

    ZConfirmDialog {
        id: blockUserConfirm
        objectName: "blockUserConfirmDialog"
        danger: true
        title: I18n.t("Chặn người này?", "Block this person?")
        okText: I18n.t("Chặn", "Block")
        onAccepted: ZaloClient.blockUser(ZaloClient.currentConversationId)
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Người này sẽ không gửi được tin nhắn hay gọi cho bạn. Bạn có thể bỏ chặn bất cứ lúc nào.",
                         "This person will not be able to message or call you. You can unblock at any time.")
        }
    }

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
                onTriggered: { reportMenu.close(); reportOtherConfirm.open(); }
            }
        }
    }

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

    ZConfirmDialog {
        id: deleteHistoryConfirm
        objectName: "deleteHistoryConfirmDialog"
        property string pendingId: ""
        maxWidth: 340
        danger: true
        title: I18n.t("Xóa hội thoại?", "Delete conversation?")
        okText: I18n.t("Xóa", "Delete")
        onAboutToShow: deleteHistoryConfirm.pendingId = ZaloClient.currentConversationId
        onAccepted: ZaloClient.deleteConversationWithUndo(deleteHistoryConfirm.pendingId)
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Toàn bộ tin nhắn của hội thoại này sẽ bị xóa ở phía bạn trên mọi thiết bị. Người kia vẫn giữ tin nhắn.",
                         "All messages of this conversation will be deleted for you on every device. The other side keeps them.")
        }
    }
    ZConfirmDialog {
        id: removeReminderConfirm
        objectName: "removeReminderConfirmDialog"
        property string pendingId: ""
        maxWidth: 320
        danger: true
        title: I18n.t("Xóa nhắc hẹn này?", "Delete this reminder?")
        okText: I18n.t("Xóa", "Delete")
        onAccepted: ZaloClient.removeReminder(removeReminderConfirm.pendingId)
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Nhắc hẹn sẽ bị xóa cho mọi thành viên trong nhóm.", "The reminder will be removed for every member of the group.")
        }
    }
    function openReminderEditor(id: string, title: string, emoji: string, whenMs: real, repeat: int): void {
        reminderDialog.editingId = id;
        reminderDialog.initialTitle = title;
        reminderDialog.initialEmoji = emoji;
        reminderDialog.initialMs = whenMs;
        reminderDialog.initialRepeat = repeat;
        reminderDialog.open();
    }
    ZConfirmDialog {
        id: reminderDialog
        objectName: "reminderEditorDialog"
        property string editingId: ""
        property string initialTitle: ""
        property string initialEmoji: ""
        property real initialMs: 0
        property int initialRepeat: 0
        maxWidth: 320
        title: reminderDialog.editingId !== "" ? I18n.t("Sửa nhắc hẹn", "Edit reminder") : I18n.t("Thêm nhắc hẹn", "Add reminder")
        okEnabled: root.trimmedText(remTitle.text) !== "" && root.reminderMs() > 0
        okText: reminderDialog.editingId !== "" ? I18n.t("Lưu", "Save") : I18n.t("Thêm", "Add")
        onAboutToShow: {
            const whenMs = reminderDialog.initialMs > 0 ? reminderDialog.initialMs : TextUtils.nowMs() + 3600000;
            remTitle.text = reminderDialog.initialTitle;
            remEmoji.text = reminderDialog.initialEmoji !== "" ? reminderDialog.initialEmoji : "⏰";
            remDate.text = TextUtils.localDateText(whenMs);
            remTime.text = TextUtils.localTimeText(whenMs);
            remRepeat.currentIndex = reminderDialog.initialRepeat;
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
                visible: (remDate.text !== "" || remTime.text !== "") && root.reminderMs() < 0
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
        onAccepted: {
            const t = root.trimmedText(remTitle.text);
            if (t === "") return;
            const ms = root.reminderMs();
            if (ms <= 0) return;
            if (reminderDialog.editingId !== "")
                ZaloClient.editReminder(reminderDialog.editingId, t, ms, root.trimmedText(remEmoji.text), remRepeat.currentIndex);
            else
                ZaloClient.createReminder(t, ms, root.trimmedText(remEmoji.text), remRepeat.currentIndex);
        }
    }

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
                    removeReminderConfirm.pendingId = root.reminderDetail.reminderId;
                    reminderDetailDialog.close();
                    removeReminderConfirm.open();
                }
            }
        ]
        onAboutToShow: reminderDetailDialog.peopleExpanded = false
        onClosed: ZaloClient.closeReminderDetail()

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
                onClicked: if (root.reminderDetail.myResponse !== 1) ZaloClient.respondReminder(1)
            }
            ZButton {
                objectName: "reminderReject"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                variant: active ? "tonal" : "secondary"
                active: root.reminderDetail.myResponse === 2
                text: I18n.t("Từ chối", "Decline") + " (" + root.reminderDetail.rejectCount + ")"
                onClicked: if (root.reminderDetail.myResponse !== 2) ZaloClient.respondReminder(2)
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

        ZText {
            id: reminderMoreLink
            objectName: "reminderMore"
            Layout.alignment: Qt.AlignRight
            visible: reminderPeopleFlick.visible && reminderDetailDialog.hiddenPeople > 0
            text: reminderDetailDialog.peopleExpanded ? I18n.t("Thu gọn", "Show less")
                  : I18n.t("Xem thêm", "Show more") + " (" + reminderDetailDialog.hiddenPeople + ")"
            font.pixelSize: Theme.fontSmall
            font.underline: reminderMoreMouse.containsMouse
            color: Theme.linkColor
            MouseArea {
                id: reminderMoreMouse
                anchors.fill: reminderMoreLink
                anchors.margins: -Theme.dp(4)
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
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
        const menuWidth = memberMenu.width;
        memberMenu.targetMemberId = id;
        memberMenu.targetMemberName = name;
        memberMenu.targetMemberRole = role;
        const px = PopupPlacement.mapX(anchor, T.Overlay.overlay, anchor.width, anchor.height);
        const py = PopupPlacement.mapY(anchor, T.Overlay.overlay, anchor.width, anchor.height);
        memberMenu.x = px - menuWidth;
        memberMenu.y = py + Theme.dp(4);
        memberMenu.open();
    }

    ZPopupMenu {
        id: memberMenu
        objectName: "memberMenu"
        parent: T.Overlay.overlay
        property string targetMemberId: ""
        property string targetMemberName: ""
        property string targetMemberRole: "member"
        contentItem: ColumnLayout {
            spacing: Theme.dp(2)
            ZMenuRow {
                visible: root.myRole === "owner"
                icon: memberMenu.targetMemberRole === "admin" ? "group_remove" : "user_check"
                label: memberMenu.targetMemberRole === "admin" ? I18n.t("Gỡ quyền phó nhóm", "Remove as deputy")
                                                               : I18n.t("Thêm làm phó nhóm", "Make deputy")
                onTriggered: {
                    memberMenu.close();
                    ZaloClient.setGroupDeputy(ZaloClient.currentConversationId, memberMenu.targetMemberId,
                                              memberMenu.targetMemberRole !== "admin");
                }
            }
            ZMenuRow {
                visible: root.myRole === "owner"
                icon: "shield"
                label: I18n.t("Chuyển quyền trưởng nhóm", "Transfer ownership")
                onTriggered: {
                    memberMenu.close();
                    root.askConfirm("owner", memberMenu.targetMemberId, memberMenu.targetMemberName);
                }
            }
            ZMenuRow {
                icon: "group_remove"
                danger: true
                label: I18n.t("Xóa khỏi nhóm", "Remove from group")
                onTriggered: {
                    memberMenu.close();
                    root.askConfirm("kick", memberMenu.targetMemberId, memberMenu.targetMemberName);
                }
            }
            ZMenuRow {
                icon: "block"
                danger: true
                label: I18n.t("Chặn khỏi nhóm", "Block from group")
                onTriggered: {
                    memberMenu.close();
                    root.askConfirm("block", memberMenu.targetMemberId, memberMenu.targetMemberName);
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
            visible: root.detailSection === ""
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
                            onClicked: {
                                if (ZaloClient.currentConversationAvatar !== "") {
                                    root.avatarViewerItems = [{
                                        url: ZaloClient.currentConversationAvatar,
                                        thumb: ZaloClient.currentConversationAvatar,
                                        senderName: ZaloClient.currentConversationName,
                                        isVideo: false
                                    }];
                                    ImageViewerState.show(root.avatarViewerItems, 0);
                                } else if (!ZaloClient.currentConversationIsGroup) {
                                    ZaloClient.viewProfile(ZaloClient.currentConversationId);
                                }
                            }
                            ZTip {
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
                                infoEditDialog.pendingAvatarUrl = selectedFile;
                                infoEditDialog.pendingAvatarPath = TextUtils.urlText(selectedFile);
                                infoEditDialog.open();
                            }
                            onRejected: infoEditDialog.open()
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

                        Rectangle {
                            id: renameButton
                            visible: root.hasConversation && !ZaloClient.currentConversationIsCloud && !ZaloClient.currentConversationIsOfficial
                                     && (!ZaloClient.currentConversationIsGroup || root.canEditGroupInfo)
                                     && !ZaloClient.currentConversationIsDeleted
                            Layout.preferredWidth: Theme.dp(24)
                            Layout.preferredHeight: Theme.dp(24)
                            radius: width / 2
                            color: renameHover.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                            ZIcon { anchors.centerIn: parent; name: "edit"; size: 14; color: ThemeManager.secondaryTextColor }
                            MouseArea {
                                id: renameHover
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: infoEditDialog.openEditor()
                            }
                            ZTip {
                                shown: renameHover.containsMouse
                                text: ZaloClient.currentConversationIsGroup ? I18n.t("Sửa tên và mô tả nhóm", "Edit group name and description")
                                                                             : I18n.t("Đổi biệt danh", "Edit alias")
                            }
                        }
                    }

                    Rectangle {
                        visible: root.isCommunity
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
                        visible: ZaloClient.currentConversationIsGroup && root.groupDesc !== ""
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        maximumLineCount: 3
                        elide: Text.ElideRight
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                        text: root.groupDesc
                    }
                }

                GridLayout {
                    objectName: "infoQuickActions"
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: Theme.dp(8)
                    columns: root.actionCols
                    rowSpacing: Theme.dp(8)
                    columnSpacing: Theme.dp(6)

                    QuickAction {
                        Layout.preferredWidth: root.quickActionWidth
                        actionEnabled: root.hasConversation
                        iconName: root.isMuted ? "bell_off" : "bell"
                        active: root.isMuted
                        caption: root.isMuted ? I18n.t("Bật thông báo", "Unmute") : I18n.t("Tắt thông báo", "Mute")
                        onTriggered: ZaloClient.muteConversation(ZaloClient.currentConversationId)
                    }

                    QuickAction {
                        Layout.preferredWidth: root.quickActionWidth
                        actionEnabled: root.hasConversation
                        iconName: "pin"
                        active: root.isPinned
                        caption: root.isPinned ? I18n.t("Bỏ ghim", "Unpin") : I18n.t("Ghim hội thoại", "Pin chat")
                        onTriggered: ZaloClient.pinConversation(ZaloClient.currentConversationId)
                    }

                    QuickAction {
                        objectName: "infoHideRow"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: root.showHide
                        actionEnabled: root.hasConversation
                        iconName: root.hideHiddenNow ? "eye" : "eye_off"
                        caption: root.hideHiddenNow ? I18n.t("Bỏ ẩn", "Unhide") : I18n.t("Ẩn trò chuyện", "Hide chat")
                        onTriggered: ZaloClient.requestHiddenFlow(root.hideHiddenNow ? "unhide" : "hide",
                                                                  ZaloClient.currentConversationId, true)
                    }

                    QuickAction {
                        objectName: "infoAddMemberAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: root.showAdd
                        actionEnabled: root.hasConversation
                        iconName: "user_add"
                        caption: I18n.t("Thêm thành viên", "Add member")
                        onTriggered: ZaloClient.ui.openAddMembers(ZaloClient.currentConversationId)
                    }

                    QuickAction {
                        objectName: "infoManageGroupAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: root.showManage
                        actionEnabled: root.hasConversation
                        iconName: "settings"
                        caption: I18n.t("Quản lý nhóm", "Manage group")
                        onTriggered: ZaloClient.groupAdmin.openManage(ZaloClient.currentConversationId)
                    }

                    QuickAction {
                        id: blockAction
                        objectName: "infoBlockAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: root.showBlockReport
                        actionEnabled: root.hasConversation
                        active: ZaloClient.currentConversationBlocked
                        iconName: "block"
                        caption: ZaloClient.currentConversationBlocked ? I18n.t("Bỏ chặn", "Unblock") : I18n.t("Chặn", "Block")
                        onTriggered: {
                            if (ZaloClient.currentConversationBlocked) ZaloClient.unblockUser(ZaloClient.currentConversationId);
                            else blockUserConfirm.open();
                        }
                    }

                    QuickAction {
                        objectName: "infoDeleteHistoryAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: root.showDeleteHistory
                        actionEnabled: root.hasConversation
                        danger: true
                        iconName: "trash"
                        caption: I18n.t("Xóa hội thoại", "Delete conversation")
                        onTriggered: deleteHistoryConfirm.open()
                    }

                    QuickAction {
                        id: reportAction
                        objectName: "infoReportAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: root.showBlockReport
                        actionEnabled: root.hasConversation
                        danger: true
                        iconName: "flag"
                        caption: I18n.t("Báo xấu", "Report")
                        onTriggered: {
                            PopupPlacement.placeMenuAtItem(reportMenu, reportAction, root, reportAction.width / 2, reportAction.height);
                            reportMenu.open();
                        }
                    }

                    QuickAction {
                        objectName: "infoDisbandGroupAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: root.showDisband
                        actionEnabled: root.hasConversation
                        danger: true
                        iconName: "group_disband"
                        caption: I18n.t("Giải tán", "Disband")
                        onTriggered: root.askConfirm("disperse", "", "")
                    }

                    QuickAction {
                        objectName: "infoLeaveGroupAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: root.showLeave
                        actionEnabled: root.hasConversation
                        danger: true
                        iconName: "logout"
                        caption: I18n.t("Rời nhóm", "Leave group")
                        onTriggered: root.askConfirm("leave", "", "")
                    }
                }

                Rectangle {
                    antialiasing: true
                    visible: root.hasConversation && !ZaloClient.currentConversationIsCloud && !ZaloClient.currentConversationIsOfficial
                    Layout.leftMargin: Theme.dp(8)
                    Layout.rightMargin: Theme.dp(8)
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: ThemeManager.borderColor
                }

                RowLayout {
                    objectName: "autoDeleteSection"
                    visible: root.hasConversation && !ZaloClient.currentConversationIsCloud && !ZaloClient.currentConversationIsOfficial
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
                        currentIndex: root.ttlIndex()
                        onActivated: function(idx: int): void { root.setTtlIndex(idx); }
                    }
                }

                Rectangle {
                    antialiasing: true
                    visible: root.hasConversation
                    Layout.leftMargin: Theme.dp(8)
                    Layout.rightMargin: Theme.dp(8)
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: ThemeManager.borderColor
                }

                ColumnLayout {
                    visible: root.hasConversation
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dp(12)
                    Layout.rightMargin: Theme.dp(12)
                    spacing: Theme.dp(6)

                    InfoSectionHeader {
                        objectName: "infoSectionReminders"
                        iconName: "reminder"
                        title: I18n.t("Nhắc hẹn", "Reminders")
                        count: ZaloClient.reminders.length
                        showAdd: true
                        addTip: I18n.t("Thêm nhắc hẹn", "Add reminder")
                        onActivated: root.detailSection = "reminders"
                        onAddRequested: root.openReminderEditor("", "", "", 0, 0)
                    }

                    Repeater {
                        model: VariantRowModel { rows: TextUtils.sliceList(ZaloClient.reminders, 0, 3) }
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
                                onClicked: ZaloClient.openReminderDetail(remRow.id)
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
                                        onClicked: {
                                            removeReminderConfirm.pendingId = remRow.id;
                                            removeReminderConfirm.open();
                                        }
                                    }
                                }
                            }
                            ZTip {
                                shown: remRowMouse.containsMouse && remRow.title !== ""
                                openDelay: 400
                                text: remRow.title + "\n" + root.dueLabel(remRow.startTime)
                            }
                        }
                    }
                }

                Rectangle {
                    antialiasing: true
                    visible: ZaloClient.currentConversationIsGroup && root.hasConversation
                    Layout.leftMargin: Theme.dp(8)
                    Layout.rightMargin: Theme.dp(8)
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: ThemeManager.borderColor
                }

                InfoMembersSection {
                    visible: ZaloClient.currentConversationIsGroup && root.hasConversation
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dp(12)
                    Layout.rightMargin: Theme.dp(12)
                    memberPreview: root.memberPreview
                    membersCount: root.membersCount
                    myRole: root.myRole
                    menuOpenFor: memberMenu.opened ? memberMenu.targetMemberId : ""
                    onDetailRequested: root.detailSection = "members"
                    onMemberMenuRequested: function(anchor: Item, id: string, name: string, role: string): void {
                        root.openMemberMenu(anchor, id, name, role);
                    }
                }

                Rectangle {
                    antialiasing: true
                    visible: root.hasConversation
                    Layout.leftMargin: Theme.dp(8)
                    Layout.rightMargin: Theme.dp(8)
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: ThemeManager.borderColor
                }

                InfoSharedPreviews {
                    visible: root.hasConversation
                    Layout.fillWidth: true
                    sharedMedia: root.sharedMedia
                    sharedFiles: root.sharedFiles
                    sharedLinks: root.sharedLinks
                    onSectionRequested: function(section: string): void { root.detailSection = section; }
                    onOpenViewerRequested: function(msgId: string): void { root.openViewer(msgId); }
                }

                Item { Layout.preferredHeight: 12 }
            }
        }

        Loader {
            id: detailLoader
            objectName: "infoDetailLoader"
            Layout.fillWidth: true
            Layout.fillHeight: true
            active: root.detailSection !== ""
            visible: active
            sourceComponent: ConversationInfoDetailView {
                section: root.detailSection
                reminders: ZaloClient.reminders
                members: root.members
                totalMemberCount: ZaloClient.currentConversationMemberCount
                myRole: root.myRole
                sharedMedia: root.sharedMedia
                sharedFiles: root.sharedFiles
                sharedLinks: root.sharedLinks
                onBackRequested: root.detailSection = ""
                onAddReminderRequested: root.openReminderEditor("", "", "", 0, 0)
                onDeleteReminderRequested: function(id: string): void {
                    removeReminderConfirm.pendingId = id;
                    removeReminderConfirm.open();
                }
                onOpenViewerRequested: function(msgId: string): void { root.openViewer(msgId); }
                onMemberMenuRequested: function(anchor: Item, id: string, name: string, role: string): void {
                    root.openMemberMenu(anchor, id, name, role);
                }
            }
        }
    }
}
