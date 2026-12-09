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
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: ThemeManager.borderColor
        z: 5
    }

    readonly property bool isPinned: ZaloClient.currentConversationPinned
    readonly property bool isMuted: ZaloClient.currentConversationMuted
    readonly property bool hasConversation: ZaloClient.currentConversationId.length > 0
    readonly property int quickActionCount: 2 + (ZaloClient.currentConversationIsGroup ? 1 : 0)
        + (ZaloClient.currentConversationCanShareContact ? 1 : 0) + (ZaloClient.currentConversationCanCreateGroup ? 1 : 0)
    readonly property int quickActionWidth: Math.max(Theme.dp(48), Math.min(Theme.dp(84), Math.floor((width - Theme.dp(24) - Theme.dp(6) * (quickActionCount - 1)) / quickActionCount)))

    property list<var> members
    readonly property int membersCount: root.members.length
    property string myRole: ""
    property bool showAllMembers: false
    property string trackedConvId: ""
    readonly property int memberLimit: 5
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
        root.members = all;
        root.memberPreview = TextUtils.sliceList(all, 0, limit);
        root.myRole = ZaloClient.myGroupRole(cid);
    }

    function refreshShared(): void {
        if (!root.visible) return;
        const cid = ZaloClient.currentConversationId;
        root.sharedMedia = ZaloClient.sharedItemsForConversation(cid, "media", 60);
        root.sharedFiles = ZaloClient.sharedItemsForConversation(cid, "file", 30);
        root.sharedLinks = ZaloClient.sharedItemsForConversation(cid, "link", 30);
    }

    function requestServerShared(): void {
        if (!root.visible || ZaloClient.currentConversationId.length === 0) return;
        ZaloClient.fetchConversationSharedMedia(ZaloClient.currentConversationId);
    }

    function openViewer(msgId: string): void {
        const list = ZaloClient.messageModel.mediaItems();
        let found = -1;
        for (let i = 0; i < list.length; ++i) {
            if (JsonField.str(list[i], "msgId") === msgId) { found = i; break; }
        }
        if (found >= 0) {
            ImageViewerState.show(list, found);
            return;
        }
        const media = ZaloClient.sharedItemsForConversation(ZaloClient.currentConversationId, "media", 60);
        let sharedIdx = -1;
        for (let i = 0; i < media.length; ++i) {
            if (JsonField.str(media[i], "msgId") === msgId) { sharedIdx = i; break; }
        }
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

    Component.onCompleted: { root.refreshMembers(); root.refreshShared(); root.requestServerShared(); }
    onVisibleChanged: { root.refreshMembers(); root.refreshShared(); root.requestServerShared(); }
    Connections {
        target: ZaloClient
        function onCurrentConversationChanged() {
            const cid = ZaloClient.currentConversationId;
            const switched = cid !== root.trackedConvId;
            root.trackedConvId = cid;
            if (switched) {
                nameEditRow.isEditingName = false;
                nameEditRow.editingConvId = "";
                root.showAllMembers = false;
            }
            root.refreshMembers();
            root.refreshShared();
            if (switched) root.requestServerShared();
        }
        function onGroupMembersChanged(groupId: string) {
            if (groupId === ZaloClient.currentConversationId) root.refreshMembers();
        }
        function onSharedMediaUpdated(convId: string) {
            if (convId === ZaloClient.currentConversationId) root.refreshShared();
        }
    }
    Connections {
        target: ZaloClient.messageModel
        function onRowsInserted() { sharedTimer.restart(); }
        function onModelReset() { sharedTimer.restart(); }
    }
    Timer { id: sharedTimer; interval: 400; onTriggered: root.refreshShared() }

    ZConfirmDialog {
        id: confirmDialog
        readonly property bool ownerMustPickSuccessor: root.confirmAction === "leave"
                                                       && root.myRole === "owner"
                                                       && leaveOwnerRoster.allCount > 0
        maxWidth: ownerMustPickSuccessor ? 380 : 340
        danger: root.confirmAction !== "owner"
        okEnabled: !ownerMustPickSuccessor || root.selectedNewOwnerId.length > 0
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

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: ThemeManager.textColor
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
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

                                Text {
                                    textFormat: Text.PlainText
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                    text: ownerPickRow.modelData.name
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontBody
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
                onToggled: (value) => leaveSilentCheck.checked = value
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
        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Nhắc hẹn sẽ bị xóa cho mọi thành viên trong nhóm.", "The reminder will be removed for every member of the group.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
        }
    }
    ZConfirmDialog {
        id: reminderDialog
        maxWidth: 320
        title: I18n.t("Thêm nhắc hẹn", "Add reminder")
        okEnabled: root.trimmedText(remTitle.text).length > 0 && root.reminderMs() > 0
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
            Text {
                visible: (remDate.text.length > 0 || remTime.text.length > 0) && root.reminderMs() < 0
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: I18n.t("Nhập ngày dd/MM/yyyy và giờ HH:mm trong tương lai.", "Enter a future date as dd/MM/yyyy and time as HH:mm.")
                font.family: Theme.fontFamily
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
            if (t.length === 0) return;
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
                color: qa.active ? ThemeManager.accentTonalTextColor : ThemeManager.textColor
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

        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: qa.caption
            font.family: Theme.fontFamily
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

        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(56)

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: root.compactWindow ? Theme.dp(8) : Theme.dp(16)
                anchors.rightMargin: Theme.dp(12)
                spacing: Theme.dp(8)

                ZIconButton {
                    objectName: "infoBackButton"
                    visible: root.compactWindow
                    iconName: "arrow_left"
                    iconSize: 16
                    tooltip: I18n.t("Quay lại cuộc trò chuyện", "Back to the chat")
                    onClicked: ZaloClient.ui.toggleConversationInfo()
                }

                Text {
                    Layout.fillWidth: true
                    text: I18n.t("Thông tin hội thoại", "Conversation info")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSubtitle
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                    elide: Text.ElideRight
                }

                ZIconButton {
                    visible: !root.compactWindow
                    Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                    Layout.preferredWidth: Theme.dp(28)
                    Layout.preferredHeight: Theme.dp(28)
                    iconName: "close"
                    iconSize: 16
                    iconColor: ThemeManager.secondaryTextColor
                    tooltip: I18n.t("Đóng", "Close")
                    onClicked: ZaloClient.ui.toggleConversationInfo()
                }
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: ThemeManager.borderColor
            }
        }

        ZScrollView {
            id: bodyScroll
            objectName: "infoScroll"
            T.ScrollBar.vertical.objectName: "infoScrollBar"
            Layout.fillWidth: true
            Layout.fillHeight: true
            leftPadding: Theme.dp(8)
            rightPadding: Theme.dp(8)
            clip: true
            contentWidth: availableWidth

            ColumnLayout {
                width: bodyScroll.availableWidth
                spacing: Theme.dp(16)

                Item { Layout.preferredHeight: 4 }

                ColumnLayout {
                    Layout.fillWidth: true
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
                            cursorShape: (!ZaloClient.currentConversationIsGroup || ZaloClient.currentConversationAvatar.length > 0)
                                         ? Qt.PointingHandCursor : Qt.ArrowCursor
                            onClicked: {
                                if (!ZaloClient.currentConversationIsGroup) {
                                    ZaloClient.viewProfile(ZaloClient.currentConversationId);
                                } else if (ZaloClient.currentConversationAvatar.length > 0) {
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
                                shown: mouseAreaTip1.containsMouse && (!ZaloClient.currentConversationIsGroup || ZaloClient.currentConversationAvatar.length > 0)
                                text: !ZaloClient.currentConversationIsGroup
                                          ? I18n.t("Xem thông tin cá nhân", "View profile")
                                          : I18n.t("Xem ảnh đại diện nhóm", "View group avatar")
                            }
                        }

                        Rectangle {
                            visible: ZaloClient.currentConversationIsGroup && (root.myRole === "owner" || root.myRole === "admin")
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            anchors.rightMargin: -Theme.dp(4)
                            anchors.bottomMargin: -Theme.dp(4)
                            width: Theme.dp(26)
                            height: Theme.dp(26)
                            radius: width / 2
                            color: groupPhotoMouse.containsMouse ? ThemeManager.inputFillHoverColor : ThemeManager.inputFillColor
                            border.color: ThemeManager.surfaceColor
                            border.width: 2
                            ZIcon { anchors.centerIn: parent; name: "photo_camera"; size: 14; color: ThemeManager.textColor }
                            MouseArea {
                                id: groupPhotoMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: groupPhotoDialog.open()
                                ZTip {
                                    shown: groupPhotoMouse.containsMouse
                                    text: I18n.t("Đổi ảnh nhóm", "Change group photo")
                                }
                            }
                        }
                        ZFilePicker {
                            id: groupPhotoDialog
                            title: I18n.t("Chọn ảnh nhóm", "Choose the group photo")
                            nameFilters: [I18n.t("Hình ảnh (*.jpg *.jpeg *.png *.webp)", "Images (*.jpg *.jpeg *.png *.webp)")]
                            onAccepted: ZaloClient.changeGroupAvatar(ZaloClient.currentConversationId, TextUtils.urlText(selectedFile))
                        }
                    }

                    RowLayout {
                        id: nameEditRow
                        Layout.alignment: Qt.AlignHCenter
                        Layout.fillWidth: true
                        spacing: 6

                        property bool isEditingName: false
                        property string editingConvId: ""

                        function commitRename(): void {
                            const cid = nameEditRow.editingConvId;
                            if (cid.length > 0 && cid === ZaloClient.currentConversationId) {
                                const trimmed = root.trimmedText(nameEditField.text);
                                if (trimmed.length > 0 || !ZaloClient.currentConversationIsGroup) {
                                    if (ZaloClient.currentConversationIsGroup) {
                                        ZaloClient.changeGroupName(cid, trimmed);
                                    } else {
                                        ZaloClient.changeFriendAlias(cid, trimmed);
                                    }
                                }
                            }
                            nameEditRow.isEditingName = false;
                            nameEditRow.editingConvId = "";
                        }

                        Item {
                            visible: renameButton.visible
                            Layout.preferredWidth: Theme.dp(24)
                            Layout.preferredHeight: Theme.dp(24)
                        }

                        Text {
                            visible: !nameEditRow.isEditingName
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: ZaloClient.currentConversationName
                            textFormat: Text.PlainText
                            font.family: Theme.fontFamily
                            font.weight: Font.DemiBold
                            font.pixelSize: Theme.fontTitle
                            color: ThemeManager.textColor
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }

                        Rectangle {
                            id: renameButton
                            visible: !nameEditRow.isEditingName && root.hasConversation && !ZaloClient.currentConversationIsCloud && !ZaloClient.currentConversationIsOfficial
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
                                onClicked: {
                                    nameEditRow.editingConvId = ZaloClient.currentConversationId
                                    nameEditRow.isEditingName = true
                                    nameEditField.text = ZaloClient.currentConversationName
                                    nameEditField.forceActiveFocus()
                                }
                            }
                            ZTip {
                                shown: renameHover.containsMouse
                                text: ZaloClient.currentConversationIsGroup ? I18n.t("Đổi tên nhóm", "Rename group") : I18n.t("Đổi biệt danh", "Edit alias")
                            }
                        }

                        ZTextField {
                            id: nameEditField
                            visible: nameEditRow.isEditingName
                            Layout.fillWidth: true
                            color: ThemeManager.textColor
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBodyLarge
                            background: Rectangle {
                                color: ThemeManager.inputFillColor
                                radius: 4
                                border.color: Theme.zaloBlue
                                border.width: 1
                            }
                            onAccepted: nameEditRow.commitRename()
                        }

                        Rectangle {
                            visible: nameEditRow.isEditingName
                            width: Theme.dp(24)
                            height: Theme.dp(24)
                            radius: width / 2
                            color: Theme.zaloBlue
                            ZIcon { anchors.centerIn: parent; name: "check"; size: 14; color: "#FFFFFF" }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: nameEditRow.commitRename()
                            }
                        }
                    }
                }

                RowLayout {
                    objectName: "infoQuickActions"
                    Layout.alignment: Qt.AlignHCenter
                    spacing: Theme.dp(6)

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
                        Layout.preferredWidth: root.quickActionWidth
                        visible: ZaloClient.currentConversationIsGroup
                        actionEnabled: root.hasConversation
                        iconName: "poll"
                        caption: I18n.t("Bình chọn", "Poll")
                        onTriggered: ZaloClient.ui.openCreatePollModal()
                    }

                    QuickAction {
                        Layout.preferredWidth: root.quickActionWidth
                        visible: ZaloClient.currentConversationCanShareContact
                        actionEnabled: root.hasConversation
                        iconName: "contact_card"
                        caption: I18n.t("Chia sẻ danh thiếp", "Share card")
                        onTriggered: ZaloClient.openShareCard(ZaloClient.currentConversationId, ZaloClient.currentConversationName)
                    }

                    QuickAction {
                        Layout.preferredWidth: root.quickActionWidth
                        visible: ZaloClient.currentConversationCanCreateGroup
                        actionEnabled: root.hasConversation
                        iconName: "group_add"
                        caption: ZaloClient.currentConversationIsGroup ? I18n.t("Thêm thành viên", "Add member") : I18n.t("Tạo nhóm", "Create group")
                        onTriggered: ZaloClient.currentConversationIsGroup ? ZaloClient.ui.openAddMembers(ZaloClient.currentConversationId) : ZaloClient.ui.openCreateGroup()
                    }
                }

                ColumnLayout {
                    visible: ZaloClient.currentConversationIsGroup
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dp(16)
                    Layout.rightMargin: Theme.dp(16)
                    spacing: Theme.dp(8)

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: ThemeManager.dividerColor
                    }

                    Text {
                        text: I18n.t("Cài đặt nhóm", "Group settings")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        font.weight: Font.DemiBold
                        color: ThemeManager.textColor
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.dp(36)
                        radius: Theme.dp(6)
                        color: manageHover.containsMouse ? ThemeManager.selectedColor : ThemeManager.hoverColor
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Theme.dp(12)
                            anchors.rightMargin: Theme.dp(12)
                            spacing: Theme.dp(8)
                            ZIcon { name: "settings"; size: 16; color: ThemeManager.iconColor }
                            Text {
                                Layout.fillWidth: true
                                text: I18n.t("Quản lý nhóm", "Manage group")
                                elide: Text.ElideRight
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontBody
                                color: ThemeManager.textColor
                            }
                            ZIcon { name: "chevron_right"; size: 14; color: ThemeManager.secondaryTextColor }
                        }
                        MouseArea {
                            id: manageHover
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: ZaloClient.groupAdmin.openManage(ZaloClient.currentConversationId)
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.dp(36)
                        radius: Theme.dp(6)
                        color: leaveHover.containsMouse ? ThemeManager.errorBackgroundColor : ThemeManager.hoverColor

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Theme.dp(12)
                            anchors.rightMargin: Theme.dp(12)
                            spacing: Theme.dp(8)

                            ZIcon {
                                name: "logout"
                                size: 16
                                color: Theme.badgeRed
                            }

                            Text {
                                Layout.fillWidth: true
                                text: I18n.t("Rời nhóm", "Leave group")
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontBody
                                color: Theme.badgeRed
                            }
                        }

                        MouseArea {
                            id: leaveHover
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.askConfirm("leave", "", "")
                        }
                    }

                    Rectangle {
                        visible: root.myRole === "owner"
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.dp(36)
                        radius: Theme.dp(6)
                        color: disperseHover.containsMouse ? ThemeManager.errorBackgroundColor : ThemeManager.hoverColor
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Theme.dp(12)
                            anchors.rightMargin: Theme.dp(12)
                            spacing: Theme.dp(8)
                            ZIcon { name: "trash"; size: 16; color: Theme.badgeRed }
                            Text {
                                Layout.fillWidth: true
                                text: I18n.t("Giải tán nhóm", "Disband group")
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontBody
                                color: Theme.badgeRed
                            }
                        }
                        MouseArea {
                            id: disperseHover
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.askConfirm("disperse", "", "")
                        }
                    }
                }

                Rectangle {
                    visible: ZaloClient.currentConversationIsGroup
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: ThemeManager.borderColor
                }

                ColumnLayout {
                    id: autoDeleteSection
                    visible: root.hasConversation && !ZaloClient.currentConversationIsCloud && !ZaloClient.currentConversationIsOfficial
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    spacing: 8

                    property double curTtl: 0
                    readonly property list<int> ttlOptions: [0, 86400000, 604800000, 1209600000]
                    readonly property list<var> ttlLabels: [I18n.t("Tắt", "Off"), I18n.t("1 ngày", "1 day"),
                        I18n.t("7 ngày", "7 days"), I18n.t("14 ngày", "14 days")]
                    function refreshTtl(): void {
                        autoDeleteSection.curTtl = ZaloClient.conversationAutoDelete(ZaloClient.currentConversationId);
                    }
                    function ttlLabel(ms: int): string {
                        if (ms <= 0) return I18n.t("Tắt", "Off");
                        if (ms < 604800000) return I18n.t("1 ngày", "1 day");
                        if (ms < 1209600000) return I18n.t("7 ngày", "7 days");
                        return I18n.t("14 ngày", "14 days");
                    }
                    function ttlMs(index: int): int {
                        return autoDeleteSection.ttlOptions[index];
                    }
                    function ttlIndex(): int {
                        if (autoDeleteSection.curTtl <= 0) return 0;
                        if (autoDeleteSection.curTtl < 604800000) return 1;
                        if (autoDeleteSection.curTtl < 1209600000) return 2;
                        return 3;
                    }
                    Component.onCompleted: autoDeleteSection.refreshTtl()
                    Connections {
                        target: ZaloClient
                        function onConversationFlagsChanged() { autoDeleteSection.refreshTtl(); }
                        function onCurrentConversationChanged() { autoDeleteSection.refreshTtl(); }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        ZIcon { name: "timer"; size: 16; color: ThemeManager.accentTonalTextColor }
                        Text {
                            Layout.fillWidth: true
                            text: I18n.t("Tin nhắn tự xóa", "Disappearing messages")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            font.weight: Font.DemiBold
                            color: ThemeManager.textColor
                            wrapMode: Text.WordWrap
                            Layout.minimumWidth: Theme.dp(90)
                        }
                        ZComboBox {
                            id: ttlCombo
                            chromeMinimumWidth: Theme.dp(72)
                            model: autoDeleteSection.ttlLabels
                            currentIndex: autoDeleteSection.ttlIndex()
                            onActivated: function(idx: int) {
                                ZaloClient.setConversationAutoDelete(ZaloClient.currentConversationId,
                                                                     autoDeleteSection.ttlMs(idx));
                            }
                        }
                    }
                }

                Rectangle {
                    id: hideRow
                    objectName: "infoHideRow"
                    property bool hiddenNow: false
                    property bool canHide: false
                    function refresh(): void {
                        hideRow.hiddenNow = ZaloClient.isConversationHidden(ZaloClient.currentConversationId);
                        hideRow.canHide = ZaloClient.canHideConversation(ZaloClient.currentConversationId);
                    }
                    visible: root.hasConversation && !ZaloClient.currentConversationIsCloud && (hideRow.hiddenNow || hideRow.canHide)
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.preferredHeight: 36
                    radius: 6
                    color: hideRowMouse.containsMouse ? ThemeManager.inputFillHoverColor : ThemeManager.hoverClearColor
                    Component.onCompleted: hideRow.refresh()
                    Connections {
                        target: ZaloClient
                        function onConversationFlagsChanged() { hideRow.refresh(); }
                        function onCurrentConversationChanged() { hideRow.refresh(); }
                    }
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 4
                        spacing: 8
                        ZIcon { name: hideRow.hiddenNow ? "eye" : "eye_off"; size: 16; color: ThemeManager.secondaryTextColor }
                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            text: hideRow.hiddenNow ? I18n.t("Bỏ ẩn trò chuyện", "Unhide conversation")
                                                    : I18n.t("Ẩn trò chuyện", "Hide conversation")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            color: ThemeManager.textColor
                        }
                    }
                    MouseArea {
                        id: hideRowMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: ZaloClient.requestHiddenFlow(hideRow.hiddenNow ? "unhide" : "hide",
                                                                ZaloClient.currentConversationId, true)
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

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.dp(8)
                        ZIcon { name: "reminder"; size: 16; color: Theme.zaloBlue }
                        Text {
                            Layout.fillWidth: true
                            text: I18n.t("Nhắc hẹn", "Reminders")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            font.weight: Font.DemiBold
                            color: ThemeManager.textColor
                        }
                        Rectangle {
                            Layout.preferredWidth: Theme.dp(26)
                            Layout.preferredHeight: Theme.dp(26)
                            radius: width / 2
                            color: addReminderMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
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
                    }

                    ZEmptyState {
                        objectName: "remindersEmptyState"
                        visible: ZaloClient.reminders.length === 0
                        Layout.fillWidth: true
                        Layout.topMargin: Theme.dp(4)
                        busy: ZaloClient.isLoadingReminders
                        title: ZaloClient.isLoadingReminders ? I18n.t("Đang tải…", "Loading…")
                                                             : I18n.t("Chưa có nhắc hẹn nào", "No reminders yet")
                    }

                    Repeater {
                        model: ZaloClient.reminders
                        delegate: Rectangle {
                            id: remRow
                            required property var modelData
                            readonly property string remEmoji: JsonField.str(remRow.modelData, "emoji")
                            readonly property string remTitle: JsonField.str(remRow.modelData, "title")
                            readonly property double remStartTime: JsonField.num(remRow.modelData, "startTime")
                            readonly property string remId: JsonField.str(remRow.modelData, "id")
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
                                Text {
                                    textFormat: Text.PlainText
                                    font.family: Theme.fontFamily
                                    text: remRow.remEmoji.length > 0 ? remRow.remEmoji : "⏰"
                                    font.pixelSize: Theme.fontTitle
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 0
                                    Text {
                                        id: remTitleText
                                        Layout.fillWidth: true
                                        text: ZaloClient.linkifyText(remRow.remTitle)
                                        textFormat: Text.StyledText
                                        linkColor: Theme.linkColor
                                        onLinkActivated: function(link) { ZaloClient.openLink(link); }
                                        HoverHandler { cursorShape: remTitleText.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor }
                                        wrapMode: Text.WordWrap
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontBody
                                        color: ThemeManager.textColor
                                    }
                                    Text {
                                        textFormat: Text.PlainText
                                        Layout.fillWidth: true
                                        visible: text.length > 0
                                        text: root.dueLabel(remRow.remStartTime)
                                        font.family: Theme.fontFamily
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
                                            removeReminderConfirm.pendingId = remRow.remId;
                                            removeReminderConfirm.open();
                                        }
                                    }
                                }
                            }
                            ZTip {
                                shown: remRowMouse.containsMouse && remRow.remTitle.length > 0
                                openDelay: 400
                                text: remRow.remTitle + "\n" + root.dueLabel(remRow.remStartTime)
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
                    visible: ZaloClient.currentConversationIsGroup && root.hasConversation
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dp(16)
                    Layout.rightMargin: Theme.dp(16)
                    spacing: Theme.dp(4)

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.dp(8)
                        ZIcon { name: "group"; size: 16; color: Theme.zaloBlue }
                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            text: I18n.t("Thành viên", "Members") + " (" + Math.max(ZaloClient.currentConversationMemberCount, root.membersCount) + ")"
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            font.weight: Font.DemiBold
                            color: ThemeManager.textColor
                        }
                        Text {
                            textFormat: Text.PlainText
                            visible: root.membersCount > root.memberLimit
                            text: root.showAllMembers ? I18n.t("Thu gọn", "Collapse") : I18n.t("Xem tất cả", "Show all")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            color: Theme.zaloBlue
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.showAllMembers = !root.showAllMembers
                            }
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
                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            text: !ZaloClient.isLoggedIn ? I18n.t("Cần kết nối để xem thành viên", "Connect to see members")
                                  : ZaloClient.currentConversationMemberCount > 0 ? I18n.t("Đang tải danh sách thành viên…", "Loading members…")
                                  : I18n.t("Chưa có thành viên nào", "No members yet")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            color: ThemeManager.secondaryTextColor
                        }
                    }

                    ListView {
                        id: membersList
                        Layout.fillWidth: true
                        Layout.preferredHeight: root.showAllMembers ? Math.min(contentHeight, Theme.dp(360)) : contentHeight
                        clip: true
                        interactive: root.showAllMembers && contentHeight > height
                        boundsBehavior: Flickable.StopAtBounds
                        cacheBuffer: 160
                        reuseItems: true
                        model: root.showAllMembers ? root.members : root.memberPreview
                        T.ScrollBar.vertical: ZScrollBar { policy: root.showAllMembers && membersList.contentHeight > membersList.height ? T.ScrollBar.AsNeeded : T.ScrollBar.AlwaysOff }
                        delegate: Rectangle {
                            id: memberRow
                            objectName: "infoMemberRow"
                            required property var modelData
                            readonly property string memberId: JsonField.str(memberRow.modelData, "id")
                            readonly property string memberName: JsonField.str(memberRow.modelData, "name")
                            readonly property string memberAvatar: JsonField.str(memberRow.modelData, "avatar")
                            readonly property string memberRole: JsonField.str(memberRow.modelData, "role") || "member"
                            readonly property bool memberIsMe: JsonField.flag(memberRow.modelData, "isMe")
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
                                    Text {
                                        Layout.fillWidth: true
                                        text: (memberRow.memberName.length > 0 ? memberRow.memberName : I18n.t("Đang tải tên…", "Loading name…"))
                                              + (memberRow.memberIsMe ? I18n.t(" (Bạn)", " (You)") : "")
                                        textFormat: Text.PlainText
                                        elide: Text.ElideRight
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontBody
                                        color: memberRow.memberName.length > 0 ? ThemeManager.textColor : ThemeManager.secondaryTextColor
                                    }
                                    Text {
                                        textFormat: Text.PlainText
                                        visible: memberRow.memberRole !== "member"
                                        text: memberRow.memberRole === "owner" ? I18n.t("Trưởng nhóm", "Owner") : I18n.t("Phó nhóm", "Deputy")
                                        font.family: Theme.fontFamily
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
                                            const p = moreBtn.mapToItem(T.Overlay.overlay, moreBtn.width, moreBtn.height)
                                            memberMenu.x = p.x - menuWidth
                                            memberMenu.y = p.y + Theme.dp(4)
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

                ColumnLayout {
                    visible: root.hasConversation
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    spacing: 8

                    RowLayout {
                        spacing: 8
                        ZIcon { name: "image"; size: 16; color: Theme.zaloBlue }
                        Text {
                            text: I18n.t("Ảnh/Video", "Photos/Videos") + (root.sharedMediaCount > 0 ? " (" + root.sharedMediaCount + ")" : "")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            font.weight: Font.DemiBold
                            color: ThemeManager.textColor
                        }
                    }
                    GridLayout {
                        visible: root.sharedMediaCount > 0
                        Layout.fillWidth: true
                        columns: 4
                        columnSpacing: 4
                        rowSpacing: 4
                        Repeater {
                            model: Math.min(12, root.sharedMediaCount)
                            delegate: Item {
                                id: mediaCell
                                required property int index
                                readonly property var cellData: root.sharedMedia[mediaCell.index] || ({})
                                Layout.fillWidth: true
                                Layout.preferredHeight: width
                                Rectangle {
                                    anchors.fill: parent
                                    radius: 4
                                    color: Theme.mediaPlaceholder
                                    ZIcon {
                                        objectName: "sharedMediaGlyph"
                                        anchors.centerIn: parent
                                        visible: !(mediaThumb.status === Image.Ready && root.mediaUrlText(mediaThumb.source).length > 0)
                                                 && !JsonField.flag(mediaCell.cellData, "isVideo")
                                        name: "image"
                                        size: 20
                                        color: ThemeManager.secondaryTextColor
                                    }
                                }
                                Image {
                                    id: mediaThumb
                                    anchors.fill: parent
                                    source: JsonField.str(mediaCell.cellData, "thumb").length > 0 ? MediaSource.toSource(JsonField.str(mediaCell.cellData, "thumb")) : ""
                                    asynchronous: true
                                    fillMode: Image.PreserveAspectCrop
                                    sourceSize.width: 160
                                    clip: true
                                }
                                ZIcon {
                                    visible: JsonField.flag(mediaCell.cellData, "isVideo")
                                    anchors.centerIn: parent
                                    name: "play"
                                    size: 20
                                    color: "#FFFFFF"
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.openViewer(JsonField.str(mediaCell.cellData, "msgId"))
                                }
                            }
                        }
                    }
                    ZEmptyState {
                        visible: root.sharedMediaCount === 0
                        Layout.fillWidth: true
                        busy: ZaloClient.isLoadingHistory
                        title: ZaloClient.isLoadingHistory
                               ? I18n.t("Đang tải ảnh/video…", "Loading photos and videos…")
                               : I18n.t("Chưa có ảnh/video trong các tin nhắn đã tải", "No photos or videos in the loaded messages")
                    }

                    RowLayout {
                        Layout.topMargin: 8
                        spacing: 8
                        ZIcon { name: "file"; size: 16; color: Theme.zaloBlue }
                        Text {
                            text: I18n.t("File", "Files") + (root.sharedFilesCount > 0 ? " (" + root.sharedFilesCount + ")" : "")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            font.weight: Font.DemiBold
                            color: ThemeManager.textColor
                        }
                    }
                    Repeater {
                        model: Math.min(5, root.sharedFilesCount)
                        delegate: Text {
                            id: fileLine
                            required property int index
                            readonly property var cellData: root.sharedFiles[fileLine.index] || ({})
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            text: JsonField.str(fileLine.cellData, "title")
                            elide: Text.ElideMiddle
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            color: ThemeManager.textColor
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: ZaloClient.openFileMessage(JsonField.str(fileLine.cellData, "url"), JsonField.str(fileLine.cellData, "title"))
                            }
                        }
                    }
                    ZEmptyState {
                        visible: root.sharedFilesCount === 0
                        Layout.fillWidth: true
                        busy: ZaloClient.isLoadingHistory
                        title: ZaloClient.isLoadingHistory
                               ? I18n.t("Đang tải tệp…", "Loading files…")
                               : I18n.t("Chưa có file trong các tin nhắn đã tải", "No files in the loaded messages")
                    }

                    RowLayout {
                        Layout.topMargin: 8
                        spacing: 8
                        ZIcon { name: "link"; size: 16; color: Theme.zaloBlue }
                        Text {
                            text: I18n.t("Link", "Links") + (root.sharedLinksCount > 0 ? " (" + root.sharedLinksCount + ")" : "")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            font.weight: Font.DemiBold
                            color: ThemeManager.textColor
                        }
                    }
                    Repeater {
                        model: Math.min(5, root.sharedLinksCount)
                        delegate: Text {
                            id: linkLine
                            required property int index
                            readonly property var cellData: root.sharedLinks[linkLine.index] || ({})
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            text: JsonField.str(linkLine.cellData, "title")
                            elide: Text.ElideRight
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            color: Theme.linkColor
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: ZaloClient.openLink(JsonField.str(linkLine.cellData, "url"))
                            }
                        }
                    }
                    ZEmptyState {
                        visible: root.sharedLinksCount === 0
                        Layout.fillWidth: true
                        busy: ZaloClient.isLoadingHistory
                        title: ZaloClient.isLoadingHistory
                               ? I18n.t("Đang tải liên kết…", "Loading links…")
                               : I18n.t("Chưa có link trong các tin nhắn đã tải", "No links in the loaded messages")
                    }
                }

                Item { Layout.preferredHeight: 12 }
            }
        }
    }
}
