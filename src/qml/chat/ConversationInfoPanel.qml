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

    Rectangle {
        visible: !root.compactWindow
        anchors.left: root.left
        anchors.top: root.top
        anchors.bottom: root.bottom
        width: 1
        color: ThemeManager.borderColor
        z: 5
    }

    readonly property bool isPinned: ZaloClient.currentConversationPinned
    readonly property bool isMuted: ZaloClient.currentConversationMuted
    readonly property bool hasConversation: ZaloClient.currentConversationId !== ""
    property string groupDesc: ""

    ZDialog {
        id: infoEditDialog
        objectName: "infoEditDialog"
        parent: T.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(Theme.dp(380), T.Overlay.overlay.width - Theme.dp(32))
        title: ZaloClient.currentConversationIsGroup ? I18n.t("Sửa thông tin nhóm", "Edit group info") : I18n.t("Đổi biệt danh", "Edit alias")
        titleCentered: true
        contentSpacing: Theme.dp(12)

        property url pendingAvatarUrl: ""
        property string pendingAvatarPath: ""

        function openEditor(): void {
            nameField.text = ZaloClient.currentConversationName;
            descArea.text = root.groupDesc;
            infoEditDialog.pendingAvatarUrl = "";
            infoEditDialog.pendingAvatarPath = "";
            infoEditDialog.open();
        }

        function save(): void {
            const cid = ZaloClient.currentConversationId;
            const newName = root.trimmedText(nameField.text);
            const oldName = root.trimmedText(ZaloClient.currentConversationName);
            if (newName !== oldName) {
                if (ZaloClient.currentConversationIsGroup) {
                    if (newName !== "") ZaloClient.changeGroupName(cid, newName);
                } else {
                    ZaloClient.changeFriendAlias(cid, newName);
                }
            }
            if (ZaloClient.currentConversationIsGroup && root.trimmedText(descArea.text) !== root.trimmedText(root.groupDesc)) {
                ZaloClient.changeGroupDescription(cid, descArea.text);
            }
            if (ZaloClient.currentConversationIsGroup && infoEditDialog.pendingAvatarPath !== "") {
                ZaloClient.changeGroupAvatar(cid, infoEditDialog.pendingAvatarPath);
            }
            infoEditDialog.pendingAvatarUrl = "";
            infoEditDialog.pendingAvatarPath = "";
            infoEditDialog.close();
        }

        ColumnLayout {
            visible: ZaloClient.currentConversationIsGroup
            Layout.fillWidth: true
            spacing: Theme.dp(6)

            ZText {
                font.weight: Font.DemiBold
                text: I18n.t("Ảnh nhóm", "Group photo")
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(10)

                ColumnLayout {
                    spacing: Theme.dp(4)

                    ZAvatar {
                        Layout.alignment: Qt.AlignHCenter
                        size: 56
                        avatarUrl: ZaloClient.currentConversationAvatar
                        name: ZaloClient.currentConversationName
                        isGroup: true
                        memberCount: ZaloClient.currentConversationMemberCount
                        memberAvatars: ZaloClient.groupComposite(ZaloClient.currentConversationId, ZaloClient.currentConversationMemberCount)
                    }

                    ZText {
                        Layout.alignment: Qt.AlignHCenter
                        font.pixelSize: Theme.fontCaption
                        color: ThemeManager.secondaryTextColor
                        text: I18n.t("Hiện tại", "Current")
                    }
                }

                ZIcon {
                    name: "chevron_right"
                    size: 16
                    color: ThemeManager.secondaryTextColor
                }

                ColumnLayout {
                    spacing: Theme.dp(4)

                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        width: Theme.dp(56)
                        height: Theme.dp(56)
                        radius: width / 2
                        color: ThemeManager.inputFillColor
                        border.color: ThemeManager.borderColor
                        border.width: 1
                        clip: true

                        Image {
                            anchors.fill: parent
                            visible: infoEditDialog.pendingAvatarPath !== ""
                            source: infoEditDialog.pendingAvatarUrl
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            sourceSize.width: Theme.dp(112)
                        }

                        ZIcon {
                            anchors.centerIn: parent
                            visible: infoEditDialog.pendingAvatarPath === ""
                            name: "photo_camera"
                            size: 18
                            color: ThemeManager.secondaryTextColor
                        }
                    }

                    ZText {
                        Layout.alignment: Qt.AlignHCenter
                        font.pixelSize: Theme.fontCaption
                        color: ThemeManager.secondaryTextColor
                        text: infoEditDialog.pendingAvatarPath !== "" ? I18n.t("Mới", "New")
                                                                           : I18n.t("Chưa chọn", "Not chosen")
                    }
                }

                Item { Layout.fillWidth: true }

                ZButton {
                    objectName: "infoEditAvatar"
                    variant: "secondary"
                    iconName: "photo_camera"
                    text: I18n.t("Đổi ảnh", "Change photo")
                    onClicked: {
                        infoEditDialog.close();
                        groupPhotoDialog.open();
                    }
                }
            }
        }

        ZText {
            Layout.fillWidth: true
            font.weight: Font.DemiBold
            text: ZaloClient.currentConversationIsGroup ? I18n.t("Tên nhóm", "Group name") : I18n.t("Biệt danh", "Alias")
        }

        ZTextField {
            id: nameField
            objectName: "infoEditName"
            Layout.fillWidth: true
            placeholderText: ZaloClient.currentConversationIsGroup ? I18n.t("Tên nhóm", "Group name") : I18n.t("Biệt danh", "Alias")
        }

        ZText {
            visible: ZaloClient.currentConversationIsGroup
            Layout.fillWidth: true
            font.weight: Font.DemiBold
            text: I18n.t("Mô tả", "Description")
        }

        Rectangle {
            visible: ZaloClient.currentConversationIsGroup
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(104)
            radius: Theme.radiusSmall
            color: ThemeManager.inputFillColor
            border.color: descArea.activeFocus ? Theme.zaloBlue : ThemeManager.borderColor
            border.width: 1

            ZTextArea {
                id: descArea
                objectName: "infoEditDesc"
                anchors.fill: parent
                anchors.margins: Theme.dp(10)
                placeholderText: I18n.t("Thêm mô tả cho nhóm", "Add a group description")
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            Item { Layout.fillWidth: true }

            ZButton {
                objectName: "infoEditCancel"
                variant: "secondary"
                text: I18n.t("Hủy", "Cancel")
                onClicked: infoEditDialog.close()
            }

            ZButton {
                objectName: "infoEditSave"
                variant: "secondary"
                text: I18n.t("Lưu", "Save")
                onClicked: infoEditDialog.save()
            }
        }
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
    readonly property bool showCopy: ZaloClient.currentConversationIsGroup
    readonly property bool showDisband: ZaloClient.currentConversationIsGroup && root.myRole === "owner"
    readonly property bool showLeave: ZaloClient.currentConversationIsGroup
    readonly property int actionCount: 2 + (root.showHide ? 1 : 0) + (root.showManage ? 1 : 0) + (root.showAdd ? 1 : 0)
        + (root.showCopy ? 1 : 0) + (root.showDisband ? 1 : 0) + (root.showLeave ? 1 : 0)
    readonly property int actionRows: Math.max(1, Math.ceil(root.actionCount / 4))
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
    readonly property int sharedMediaCount: root.sharedMedia.length
    property list<var> sharedFiles
    readonly property int sharedFilesCount: root.sharedFiles.length
    property list<var> sharedLinks
    property list<var> avatarViewerItems: []
    readonly property list<var> noMemberAvatars: []
    readonly property int sharedLinksCount: root.sharedLinks.length
    readonly property list<var> reminderRepeatLabels: [I18n.t("Không lặp", "No repeat"), I18n.t("Hàng ngày", "Daily"),
        I18n.t("Hàng tuần", "Weekly"), I18n.t("Hàng tháng", "Monthly")]

    function trimmedText(text: string): string {
        return TextUtils.trimmed(text);
    }

    function mediaUrlText(value: url): string {
        return TextUtils.urlText(value);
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

    function openViewer(msgId: string): void {
        const found = ZaloClient.messageModel.mediaIndexOf(msgId);
        if (found >= 0) {
            ImageViewerState.show(ZaloClient.messageModel.mediaItems(), found);
            return;
        }
        const media = ZaloClient.sharedItemsForConversation(ZaloClient.currentConversationId, "media", 60);
        const sharedIdx = ZaloClient.msgIndexIn(media, msgId);
        if (media.length > 0) {
            ImageViewerState.show(media, Math.max(0, sharedIdx));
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
        confirmDialog.open();
    }

    function dueLabel(ms: real): string {
        return TextUtils.dueLabel(ms, I18n.currentLanguage === "en");
    }

    Component.onCompleted: { root.refreshMembers(); root.refreshShared(); root.requestServerShared(); root.refreshTtl(); root.refreshHide(); root.refreshGroupDesc(); }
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
        target: ZaloClient.messageModel
        function onRowsInserted(): void { sharedTimer.restart(); }
        function onModelReset(): void { sharedTimer.restart(); }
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

                ZTextField {
                    id: leaveOwnerSearch
                    visible: leaveOwnerRoster.allCount > 5
                    Layout.fillWidth: true
                    placeholderText: I18n.t("Tìm thành viên...", "Search members...")
                    onTextChanged: leaveOwnerRoster.filterByName(text)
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

    function reminderMs(): real {
        return TextUtils.reminderMs(remDate.text, remTime.text);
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
    ZConfirmDialog {
        id: reminderDialog
        maxWidth: 320
        title: I18n.t("Thêm nhắc hẹn", "Add reminder")
        okEnabled: root.trimmedText(remTitle.text) !== "" && root.reminderMs() > 0
        okText: I18n.t("Thêm", "Add")
        onAboutToShow: {
            const whenMs = TextUtils.nowMs() + 3600000;
            remTitle.text = "";
            remEmoji.text = "⏰";
            remDate.text = TextUtils.localDateText(whenMs);
            remTime.text = TextUtils.localTimeText(whenMs);
            remRepeat.currentIndex = 0;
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
            ZaloClient.createReminder(t, ms, root.trimmedText(remEmoji.text), remRepeat.currentIndex);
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

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: root.compactWindow ? 0 : 1
        spacing: 0

        ZScrollView {
            id: bodyScroll
            objectName: "infoScroll"
            T.ScrollBar.vertical.objectName: "infoScrollBar"
            visible: root.detailSection === ""
            Layout.fillWidth: true
            Layout.fillHeight: true
            leftPadding: Theme.dp(8)
            rightPadding: Theme.dp(8)
            clip: true
            contentWidth: availableWidth

            ColumnLayout {
                width: bodyScroll.availableWidth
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
                        Layout.preferredWidth: Theme.dp(64)
                        Layout.preferredHeight: Theme.dp(64)

                        ZAvatar {
                            anchors.fill: parent
                            size: 64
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
                                if (!ZaloClient.currentConversationIsGroup) {
                                    ZaloClient.viewProfile(ZaloClient.currentConversationId);
                                } else if (ZaloClient.currentConversationAvatar !== "") {
                                    root.avatarViewerItems = [{
                                        url: ZaloClient.currentConversationAvatar,
                                        thumb: ZaloClient.currentConversationAvatar,
                                        senderName: ZaloClient.currentConversationName,
                                        isVideo: false
                                    }];
                                    ImageViewerState.show(root.avatarViewerItems, 0);
                                }
                            }
                            ZTip {
                                shown: mouseAreaTip1.containsMouse && (!ZaloClient.currentConversationIsGroup || ZaloClient.currentConversationAvatar !== "")
                                text: !ZaloClient.currentConversationIsGroup
                                          ? I18n.t("Xem thông tin cá nhân", "View profile")
                                          : I18n.t("Xem ảnh đại diện nhóm", "View group avatar")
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
                        spacing: 6

                        Item {
                            visible: renameButton.visible
                            Layout.preferredWidth: Theme.dp(24)
                            Layout.preferredHeight: Theme.dp(24)
                        }

                        ZText {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: ZaloClient.currentConversationName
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
                        objectName: "infoManageGroupAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: root.showManage
                        actionEnabled: root.hasConversation
                        iconName: "settings"
                        caption: I18n.t("Quản lý nhóm", "Manage group")
                        onTriggered: ZaloClient.groupAdmin.openManage(ZaloClient.currentConversationId)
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
                        objectName: "infoCopyGroupLinkAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: root.showCopy
                        actionEnabled: root.hasConversation
                        iconName: "link"
                        caption: I18n.t("Sao chép link", "Copy link")
                        onTriggered: ZaloClient.groupAdmin.copyLinkFor(ZaloClient.currentConversationId)
                    }

                    QuickAction {
                        objectName: "infoDisbandGroupAction"
                        Layout.preferredWidth: root.quickActionWidth
                        visible: root.showDisband
                        actionEnabled: root.hasConversation
                        danger: true
                        iconName: "trash"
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
                    visible: root.hasConversation && !ZaloClient.currentConversationIsCloud && !ZaloClient.currentConversationIsOfficial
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
                    spacing: 6

                    ZIcon { name: "timer"; size: 16; color: ThemeManager.accentTonalTextColor }
                    ZText {
                        Layout.fillWidth: true
                        text: I18n.t("Tin nhắn tự xóa", "Disappearing messages")
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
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
                    visible: root.hasConversation
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: ThemeManager.borderColor
                }

                ColumnLayout {
                    visible: root.hasConversation
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dp(16)
                    Layout.rightMargin: Theme.dp(16)
                    spacing: Theme.dp(6)

                    Rectangle {
                        objectName: "infoSectionReminders"
                        Layout.fillWidth: true
                        implicitHeight: Theme.dp(32)
                        radius: Theme.radiusSmall
                        color: remHdrMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                        MouseArea {
                            id: remHdrMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.detailSection = "reminders"
                        }
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Theme.dp(4)
                            anchors.rightMargin: Theme.dp(4)
                            spacing: Theme.dp(8)
                            ZIcon { name: "reminder"; size: 16; color: Theme.zaloBlue }
                            ZText {
                                Layout.fillWidth: true
                                text: I18n.t("Nhắc hẹn", "Reminders") + " (" + ZaloClient.reminders.length + ")"
                                font.weight: Font.DemiBold
                            }
                            Rectangle {
                                Layout.preferredWidth: Theme.dp(26)
                                Layout.preferredHeight: Theme.dp(26)
                                radius: width / 2
                                color: addReminderMouse.containsMouse ? ThemeManager.selectedColor : ThemeManager.hoverClearColor
                                ZIcon { anchors.centerIn: parent; name: "plus"; size: 15; color: Theme.zaloBlue }
                                MouseArea {
                                    id: addReminderMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: reminderDialog.open()
                                    ZTip {
                                        shown: addReminderMouse.containsMouse
                                        text: I18n.t("Thêm nhắc hẹn", "Add reminder")
                                    }
                                }
                            }
                            ZIcon { name: "chevron_right"; size: 16; color: ThemeManager.secondaryTextColor }
                        }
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
                            MouseArea { id: remRowMouse; anchors.fill: parent; hoverEnabled: true }
                            RowLayout {
                                id: remRowLayout
                                anchors.fill: parent
                                anchors.leftMargin: Theme.dp(8)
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
                    visible: ZaloClient.currentConversationIsGroup && root.hasConversation
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: ThemeManager.borderColor
                }

                ColumnLayout {
                    visible: ZaloClient.currentConversationIsGroup && root.hasConversation
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dp(16)
                    Layout.rightMargin: Theme.dp(16)
                    spacing: Theme.dp(4)

                    Rectangle {
                        objectName: "infoSectionMembers"
                        Layout.fillWidth: true
                        implicitHeight: Theme.dp(32)
                        radius: Theme.radiusSmall
                        color: memHdrMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                        MouseArea {
                            id: memHdrMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.detailSection = "members"
                        }
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Theme.dp(4)
                            anchors.rightMargin: Theme.dp(4)
                            spacing: Theme.dp(8)
                            ZIcon { name: "group"; size: 16; color: Theme.zaloBlue }
                            ZText {
                                Layout.fillWidth: true
                                text: I18n.t("Thành viên", "Members") + " (" + Math.max(ZaloClient.currentConversationMemberCount, root.membersCount) + ")"
                                font.weight: Font.DemiBold
                            }
                            ZIcon { name: "chevron_right"; size: 16; color: ThemeManager.secondaryTextColor }
                        }
                    }

                    RowLayout {
                        id: membersLoadingRow
                        visible: root.membersCount === 0
                        Layout.fillWidth: true
                        spacing: Theme.dp(8)
                        ZBusyIndicator {
                            visible: ZaloClient.isLoggedIn && ZaloClient.currentConversationMemberCount > 0
                            width: Theme.dp(16)
                            height: Theme.dp(16)
                            running: membersLoadingRow.visible && visible
                        }
                        ZText {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            text: !ZaloClient.isLoggedIn ? I18n.t("Cần kết nối để xem thành viên", "Connect to see members")
                                  : ZaloClient.currentConversationMemberCount > 0 ? I18n.t("Đang tải danh sách thành viên…", "Loading members…")
                                  : I18n.t("Chưa có thành viên nào", "No members yet")
                            font.pixelSize: Theme.fontSmall
                            color: ThemeManager.secondaryTextColor
                        }
                    }

                    ListView {
                        id: membersList
                        Layout.fillWidth: true
                        Layout.preferredHeight: contentHeight
                        clip: true
                        interactive: false
                        boundsBehavior: Flickable.StopAtBounds
                        cacheBuffer: 160
                        reuseItems: true
                        model: root.memberPreview
                        delegate: Rectangle {
                            id: memberRow
                            MemberView {
                                id: memberView
                                source: memberRow.modelData
                            }
                            objectName: "infoMemberRow"
                            required property var modelData
                            readonly property string memberId: memberView.memberId
                            readonly property string memberName: memberView.memberName
                            readonly property string memberAvatar: memberView.memberAvatar
                            readonly property string memberRole: memberView.memberRole || "member"
                            readonly property bool memberIsMe: memberView.memberIsMe
                            readonly property bool canManage: !memberRow.memberIsMe
                                && (root.myRole === "owner" || (root.myRole === "admin" && memberRow.memberRole === "member"))
                            width: membersList.width
                            height: Math.max(Theme.dp(44), memberRowLayout.implicitHeight + Theme.dp(8))
                            radius: Theme.dp(6)
                            color: memberHover.hovered ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                            HoverHandler { id: memberHover }

                            RowLayout {
                                id: memberRowLayout
                                anchors.fill: parent
                                anchors.leftMargin: Theme.dp(4)
                                anchors.rightMargin: Theme.dp(4)
                                spacing: Theme.dp(8)
                                ZAvatar {
                                    objectName: "infoMemberAvatar"
                                    size: 32
                                    avatarUrl: memberRow.memberAvatar
                                    name: memberRow.memberName
                                    showStatusDot: false
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 0
                                    ZText {
                                        Layout.fillWidth: true
                                        text: (memberRow.memberName !== "" ? memberRow.memberName : I18n.t("Đang tải tên…", "Loading name…"))
                                              + (memberRow.memberIsMe ? I18n.t(" (Bạn)", " (You)") : "")
                                        elide: Text.ElideRight
                                        color: memberRow.memberName !== "" ? ThemeManager.textColor : ThemeManager.secondaryTextColor
                                    }
                                    ZText {
                                        visible: memberRow.memberRole !== "member"
                                        text: memberRow.memberRole === "owner" ? I18n.t("Trưởng nhóm", "Owner") : I18n.t("Phó nhóm", "Deputy")
                                        font.pixelSize: Theme.fontCaption
                                        color: Theme.zaloBlue
                                    }
                                }
                                Rectangle {
                                    id: moreBtn
                                    visible: memberRow.canManage && (memberHover.hovered || (memberMenu.opened && memberMenu.targetMemberId === memberRow.memberId))
                                    Layout.preferredWidth: Theme.dp(26)
                                    Layout.preferredHeight: Theme.dp(26)
                                    radius: width / 2
                                    color: moreMouse.containsMouse ? ThemeManager.selectedColor : ThemeManager.hoverClearColor
                                    ZIcon { anchors.centerIn: parent; name: "more_horiz"; size: 16; color: ThemeManager.secondaryTextColor }
                                    MouseArea {
                                        id: moreMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            const menuWidth = memberMenu.width;
                                            memberMenu.targetMemberId = memberRow.memberId
                                            memberMenu.targetMemberName = memberRow.memberName
                                            memberMenu.targetMemberRole = memberRow.memberRole
                                            const px = PopupPlacement.mapX(moreBtn, T.Overlay.overlay, moreBtn.width, moreBtn.height);
                                            const py = PopupPlacement.mapY(moreBtn, T.Overlay.overlay, moreBtn.width, moreBtn.height);
                                            memberMenu.x = px - menuWidth
                                            memberMenu.y = py + Theme.dp(4)
                                            memberMenu.open()
                                        }
                                    }
                                }
                            }
                            MouseArea {
                                anchors.fill: parent
                                z: -1
                                cursorShape: Qt.PointingHandCursor
                                onClicked: if (!memberRow.memberIsMe) ZaloClient.viewProfile(memberRow.memberId)
                            }
                        }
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
                            ZMenuDivider {
                                visible: root.myRole === "owner"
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
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: ThemeManager.borderColor
                }

                ColumnLayout {
                    visible: root.hasConversation
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    spacing: 8

                    Rectangle {
                        objectName: "infoSectionMedia"
                        Layout.fillWidth: true
                        implicitHeight: Theme.dp(32)
                        radius: Theme.radiusSmall
                        color: mediaHdrMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                        MouseArea {
                            id: mediaHdrMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.detailSection = "media"
                        }
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Theme.dp(4)
                            anchors.rightMargin: Theme.dp(4)
                            spacing: Theme.dp(8)
                            ZIcon { name: "image"; size: 16; color: Theme.zaloBlue }
                            ZText {
                                Layout.fillWidth: true
                                text: I18n.t("Ảnh/Video", "Photos/Videos") + " (" + root.sharedMediaCount + ")"
                                font.weight: Font.DemiBold
                            }
                            ZIcon { name: "chevron_right"; size: 16; color: ThemeManager.secondaryTextColor }
                        }
                    }
                    GridLayout {
                        visible: root.sharedMediaCount > 0
                        Layout.fillWidth: true
                        columns: 4
                        columnSpacing: 4
                        rowSpacing: 4
                        Repeater {
                            model: Math.min(8, root.sharedMediaCount)
                            delegate: Item {
                                id: mediaCell
                                required property int index
                                SharedMediaView {
                                    id: mediaView
                                    source: root.sharedMedia[mediaCell.index] || ({})
                                }
                                Layout.fillWidth: true
                                Layout.preferredHeight: width
                                Rectangle {
                                    anchors.fill: parent
                                    radius: 4
                                    color: Theme.mediaPlaceholder
                                    ZIcon {
                                        objectName: "sharedMediaGlyph"
                                        anchors.centerIn: parent
                                        visible: !(mediaThumb.status === Image.Ready && root.mediaUrlText(mediaThumb.source) !== "")
                                                 && !mediaView.isVideo
                                        name: "image"
                                        size: 20
                                        color: ThemeManager.secondaryTextColor
                                    }
                                }
                                Image {
                                    id: mediaThumb
                                    anchors.fill: parent
                                    source: mediaView.thumb !== "" ? MediaSource.toSource(mediaView.thumb) : ""
                                    asynchronous: true
                                    fillMode: Image.PreserveAspectCrop
                                    sourceSize.width: 160
                                    clip: true
                                }
                                ZIcon {
                                    visible: mediaView.isVideo
                                    anchors.centerIn: parent
                                    name: "play"
                                    size: 20
                                    color: "#FFFFFF"
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.openViewer(mediaView.msgId)
                                }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.topMargin: 8
                        Layout.bottomMargin: 8
                        Layout.preferredHeight: 1
                        color: ThemeManager.borderColor
                    }

                    Rectangle {
                        objectName: "infoSectionFiles"
                        Layout.fillWidth: true
                        implicitHeight: Theme.dp(32)
                        radius: Theme.radiusSmall
                        color: filesHdrMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                        MouseArea {
                            id: filesHdrMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.detailSection = "files"
                        }
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Theme.dp(4)
                            anchors.rightMargin: Theme.dp(4)
                            spacing: Theme.dp(8)
                            ZIcon { name: "file"; size: 16; color: Theme.zaloBlue }
                            ZText {
                                Layout.fillWidth: true
                                text: I18n.t("File", "Files") + " (" + root.sharedFilesCount + ")"
                                font.weight: Font.DemiBold
                            }
                            ZIcon { name: "chevron_right"; size: 16; color: ThemeManager.secondaryTextColor }
                        }
                    }
                    Repeater {
                        model: Math.min(3, root.sharedFilesCount)
                        delegate: ZText {
                            id: fileLine
                            required property int index
                            SharedLinkView {
                                id: fileView
                                source: root.sharedFiles[fileLine.index] || ({})
                            }
                            Layout.fillWidth: true
                            text: fileView.title
                            elide: Text.ElideMiddle
                            font.pixelSize: Theme.fontSmall
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: ZaloClient.openFileMessage(fileView.url, fileView.title)
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.topMargin: 8
                        Layout.bottomMargin: 8
                        Layout.preferredHeight: 1
                        color: ThemeManager.borderColor
                    }

                    Rectangle {
                        objectName: "infoSectionLinks"
                        Layout.fillWidth: true
                        implicitHeight: Theme.dp(32)
                        radius: Theme.radiusSmall
                        color: linksHdrMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                        MouseArea {
                            id: linksHdrMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.detailSection = "links"
                        }
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Theme.dp(4)
                            anchors.rightMargin: Theme.dp(4)
                            spacing: Theme.dp(8)
                            ZIcon { name: "link"; size: 16; color: Theme.zaloBlue }
                            ZText {
                                Layout.fillWidth: true
                                text: I18n.t("Link", "Links") + " (" + root.sharedLinksCount + ")"
                                font.weight: Font.DemiBold
                            }
                            ZIcon { name: "chevron_right"; size: 16; color: ThemeManager.secondaryTextColor }
                        }
                    }
                    Repeater {
                        model: Math.min(3, root.sharedLinksCount)
                        delegate: ZText {
                            id: linkLine
                            required property int index
                            SharedLinkView {
                                id: linkView
                                source: root.sharedLinks[linkLine.index] || ({})
                            }
                            Layout.fillWidth: true
                            text: linkView.title
                            elide: Text.ElideRight
                            font.pixelSize: Theme.fontSmall
                            color: Theme.linkColor
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: ZaloClient.openLink(linkView.url)
                            }
                        }
                    }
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
                onAddReminderRequested: reminderDialog.open()
                onDeleteReminderRequested: function(id: string): void {
                    removeReminderConfirm.pendingId = id;
                    removeReminderConfirm.open();
                }
                onOpenViewerRequested: function(msgId: string): void { root.openViewer(msgId); }
                onMemberMenuRequested: function(anchor: Item, id: string, name: string, role: string): void {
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
            }
        }
    }
}
