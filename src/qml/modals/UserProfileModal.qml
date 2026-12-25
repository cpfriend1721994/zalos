pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    ZConfirmDialog {
        id: unfriendConfirm
        danger: true
        title: I18n.t("Xóa bạn này?", "Unfriend this person?")
        message: I18n.t("Người này sẽ bị xóa khỏi danh sách bạn bè của bạn. Bạn có thể gửi lời mời lại sau.", "This person will be removed from your friends. You can send a new request later.")
        okText: I18n.t("Xóa bạn", "Unfriend")
        onAccepted: ZaloClient.removeFriend(ZaloClient.profile.userId)
    }
    ZConfirmDialog {
        id: avatarDeleteConfirm
        objectName: "avatarDeleteConfirmDialog"
        property string pendingPhotoId: ""
        danger: true
        title: I18n.t("Xóa ảnh đại diện này?", "Delete this profile picture?")
        okText: I18n.t("Xóa", "Delete")
        onAccepted: ZaloClient.profile.deleteMyAvatar(avatarDeleteConfirm.pendingPhotoId)
    }
    ZConfirmDialog {
        id: blockConfirm
        objectName: "blockConfirmDialog"
        danger: true
        title: I18n.t("Chặn người này?", "Block this person?")
        message: I18n.t("Người này sẽ không gửi được tin nhắn hay gọi cho bạn. Bạn có thể bỏ chặn bất cứ lúc nào.", "This person will not be able to message or call you. You can unblock them at any time.")
        okText: I18n.t("Chặn", "Block")
        onAccepted: ZaloClient.blockList.block(ZaloClient.profile.userId)
    }
    ZConfirmDialog {
        id: reportConfirm
        danger: true
        title: I18n.t("Báo cáo người này?", "Report this person?")
        message: I18n.t("Báo cáo sẽ được gửi tới Zalo để xem xét. Bạn có thể chặn người này ngay bây giờ.", "The report will be sent to Zalo for review. You can block this person right away.")
        okText: I18n.t("Báo cáo", "Report")
        onAccepted: ZaloClient.reportAbuse(ZaloClient.profile.userId, false, 0, "")
    }
    id: root
    function beginEditing(): void {
        root.syncDrafts(true);
        root.isEditing = true;
    }
    function syncDrafts(force: bool): void {
        if (force || !nameField.activeFocus) nameField.text = ZaloClient.profile.displayName;
        if (force || !statusField.activeFocus) statusField.text = ZaloClient.profile.bio;
        infoRows.syncDrafts(force);
    }
    function saveProfile(): void {
        if (root.profileSaving) return;
        const name = nameField.text;
        const bio = statusField.text;
        const dob = infoRows.birthdayText === "" ? ZaloClient.profile.dob : infoRows.birthdayText;
        const gender = infoRows.genderValue;
        if (name === ZaloClient.profile.displayName && gender === ZaloClient.profile.gender
                && dob === ZaloClient.profile.dob && bio === ZaloClient.profile.bio) {
            root.isEditing = false;
            return;
        }
        root.profileSaving = true;
        ZaloClient.profile.updateMyProfile(name, gender, dob, bio);
    }
    function cancelEditing(): bool {
        if (!root.isEditing) return false;
        root.isEditing = false;
        return true;
    }
    anchors.fill: parent
    visible: ZaloClient.ui.showUserProfileModal
    z: 999

    property bool isEditing: false
    property bool profileSaving: false

    Connections {
        target: ZaloClient.profile
        function onUpdateFinished(ok: bool): void {
            root.profileSaving = false;
            if (ok) root.isEditing = false;
        }
    }
    property bool myQrSharePending: false
    Connections {
        target: ZaloClient.myQr
        function onChanged(): void {
            if (!root.myQrSharePending || ZaloClient.myQr.imageUrl === "") return;
            root.myQrSharePending = false;
            if (ZaloClient.shareMyQr()) ZaloClient.ui.showUserProfileModal = false;
        }
    }
    property bool friendRequestPending: false
    readonly property color profileNameInk: "#FFFFFF"
    readonly property color profileNameHalo: "#000000"

    Connections {
        target: ZaloClient.people
        function onFriendRequestFinished(ok: bool, message: string): void {
            if (!root.friendRequestPending)
                return;
            root.friendRequestPending = false;
            ZaloClient.showNotice(message);
        }
    }

    readonly property AvatarHistoryModel avatarHistoryModel: AvatarHistoryModel {
        rows: ZaloClient.profile.myAvatarHistory
    }

    property list<var> profileImageItems: []
    function showProfileImage(url: string, senderName: string): void {
        root.profileImageItems = [{
            url: url,
            thumb: url,
            senderName: senderName,
            isVideo: false
        }];
        ImageViewerState.show(root.profileImageItems, 0);
    }

    Component.onCompleted: visibleChanged()
    onVisibleChanged: {
        if (!visible) {
            isEditing = false;
        } else {
            root.syncDrafts(true);
            if (ZaloClient.profile.isSelf) ZaloClient.profile.loadMyAvatarHistory();
        }
    }

    Connections {
        target: ZaloClient.profile
        function onChanged(): void {
            if (!root.isEditing) root.syncDrafts(false);
        }
    }

    ZModalScrim {
        onDismissed: ZaloClient.ui.showUserProfileModal = false
    }

    component ProfileIconButton: Rectangle {
        id: iconBtn
        property string iconName: ""
        property string tooltipText: ""
        signal clicked()

        Layout.preferredWidth: Theme.dp(36)
        Layout.preferredHeight: Theme.dp(36)
        radius: Theme.radiusSmall
        color: iconBtnMouse.containsMouse ? ThemeManager.controlFillHoverColor : ThemeManager.controlFillColor
        border.color: ThemeManager.controlBorderColor
        border.width: 1
        Behavior on color { ColorAnimation { duration: 100 } }
        Accessible.role: Accessible.Button
        Accessible.name: iconBtn.tooltipText
        Accessible.onPressAction: iconBtn.clicked()

        ZIcon {
            anchors.centerIn: parent
            name: iconBtn.iconName
            size: 16
            color: ThemeManager.textColor
        }

        MouseArea {
            id: iconBtnMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: iconBtn.clicked()
        }

        ZTip {
            shown: iconBtnMouse.containsMouse && iconBtn.tooltipText !== ""
            openDelay: 400
            text: iconBtn.tooltipText
        }
    }

    ZSurface {
        id: card
        anchors.centerIn: parent
        width: Math.max(0, Math.min(root.width - Theme.dp(32), Math.max(Theme.dp(396), footerRow.implicitWidth + 48)))
        height: Math.max(0, Math.min(root.height - Theme.dp(40),
                avatarBorder.y + avatarBorder.height + bodyScroll.anchors.topMargin + bodyColumn.implicitHeight + bodyScroll.anchors.bottomMargin))
        Behavior on height { NumberAnimation { duration: 200; easing.type: Easing.OutQuad } }
        radius: Theme.radiusLarge
        clip: true

        MouseArea { anchors.fill: parent }

        Item {
            id: coverBackdrop
            anchors.top: card.top
            anchors.left: card.left
            anchors.right: card.right
            anchors.topMargin: card.border.width
            anchors.leftMargin: card.border.width
            anchors.rightMargin: card.border.width
            readonly property real innerRadius: Math.max(0, card.radius - card.border.width)
            property real actionsBottom: 0
            height: Math.max(coverArea.height, coverBackdrop.actionsBottom + Theme.dp(20))
            clip: true

            function refreshActionsBottom(): void {
                const row = ZaloClient.profile.isSelf ? selfActionRow : otherActionRow;
                coverBackdrop.actionsBottom = row.mapToItem(card, 0, row.height).y;
            }

            Component.onCompleted: coverBackdrop.refreshActionsBottom()

            Connections {
                target: selfActionRow
                function onYChanged(): void { coverBackdrop.refreshActionsBottom(); }
                function onHeightChanged(): void { coverBackdrop.refreshActionsBottom(); }
            }

            Connections {
                target: otherActionRow
                function onYChanged(): void { coverBackdrop.refreshActionsBottom(); }
                function onHeightChanged(): void { coverBackdrop.refreshActionsBottom(); }
            }

            Connections {
                target: ZaloClient.profile
                function onChanged(): void { coverBackdrop.refreshActionsBottom(); }
            }

            Rectangle {
                anchors.fill: coverBackdrop
                visible: ZaloClient.profile.cover === ""
                topLeftRadius: coverBackdrop.innerRadius
                topRightRadius: coverBackdrop.innerRadius
                gradient: Gradient {
                    GradientStop { position: 0.0; color: ThemeManager.isDarkMode ? ThemeManager.surfaceColor : Theme.zaloBlue }
                    GradientStop { position: 1.0; color: ThemeManager.isDarkMode ? ThemeManager.cardBackgroundColor : Theme.zaloBlueHover }
                }
            }

            ZRoundedImage {
                anchors.fill: coverBackdrop
                radius: coverBackdrop.innerRadius
                topOnly: true
                errorGlyph: false
                visible: ZaloClient.profile.cover !== ""
                source: ZaloClient.profile.cover
                fillMode: Image.PreserveAspectCrop
            }
        }

        Item {
            id: coverArea
            anchors.top: card.top
            anchors.left: card.left
            anchors.right: card.right
            height: 120
            clip: true

            MouseArea {
                id: mouseAreaTip1
                anchors.fill: parent
                enabled: ZaloClient.profile.cover !== ""
                hoverEnabled: true
                cursorShape: ZaloClient.profile.cover !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: {
                    if (ZaloClient.profile.cover !== "") {
                        root.showProfileImage(ZaloClient.profile.cover, ZaloClient.profile.displayName);
                    }
                }
                ZTip {
                    shown: mouseAreaTip1.containsMouse && ZaloClient.profile.cover !== ""
                    openDelay: 600
                    text: I18n.t("Xem ảnh bìa", "View cover photo")
                }
            }

            ZIconButton {
                id: coverCloseButton
                anchors.top: coverArea.top
                anchors.right: coverArea.right
                anchors.margins: Theme.dp(10)
                width: Theme.dp(30)
                height: Theme.dp(30)
                iconName: "close"
                iconSize: 14
                color: coverCloseButton.hovered ? ThemeManager.inputFillHoverColor : ThemeManager.inputFillColor
                border.color: coverCloseButton.activeFocus ? Theme.zaloBlue : ThemeManager.borderColor
                border.width: coverCloseButton.activeFocus ? 2 : 1
                pressedScale: 1.0
                onClicked: ZaloClient.ui.showUserProfileModal = false
            }
        }

        Rectangle {
            id: avatarBorder
            anchors.left: card.left
            anchors.leftMargin: Theme.dp(20)
            anchors.top: coverArea.bottom
            anchors.topMargin: -Theme.dp(38)
            width: Theme.dp(76)
            height: Theme.dp(76)
            radius: width / 2
            color: ThemeManager.surfaceColor
            border.color: ThemeManager.surfaceColor
            border.width: 3
            z: 2

            ZAvatar {
                anchors.centerIn: parent
                size: 70
                avatarUrl: ZaloClient.profile.avatar
                name: ZaloClient.profile.displayName
                isVerified: ZaloClient.profile.isOfficial || ZaloClient.profile.userId === ZaloClient.myCloudId
                showStatusDot: !ZaloClient.profile.isSelf && !ZaloClient.profile.isOfficial && ZaloClient.profile.userId !== ZaloClient.myCloudId
                isOnline: ZaloClient.profile.userId !== "" && ZaloClient.profile.isOnline
            }

            MouseArea {
                id: mouseAreaTip3
                anchors.fill: parent
                enabled: ZaloClient.profile.avatar !== ""
                hoverEnabled: true
                cursorShape: ZaloClient.profile.avatar !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: {
                    if (ZaloClient.profile.avatar !== "") {
                        root.showProfileImage(ZaloClient.profile.fullAvatar !== "" ? ZaloClient.profile.fullAvatar : ZaloClient.profile.avatar, ZaloClient.profile.displayName);
                    }
                }
                ZTip {
                    shown: mouseAreaTip3.containsMouse && ZaloClient.profile.avatar !== ""
                    openDelay: 600
                    text: I18n.t("Xem ảnh đại diện", "View avatar")
                }
            }

            ZIconButton {
                id: avatarEditButton
                visible: ZaloClient.profile.isSelf && root.isEditing
                anchors.right: avatarBorder.right
                anchors.bottom: avatarBorder.bottom
                width: Theme.dp(28)
                height: Theme.dp(28)
                iconName: "photo_camera"
                iconSize: 15
                color: avatarEditButton.hovered ? ThemeManager.inputFillHoverColor : ThemeManager.inputFillColor
                border.color: avatarEditButton.activeFocus ? Theme.zaloBlue : ThemeManager.surfaceColor
                border.width: 2
                pressedScale: 1.0
                tooltip: I18n.t("Đổi ảnh đại diện", "Change avatar")
                tooltipDelay: 0
                onClicked: avatarDialog.open()
            }
        }

        ZFilePicker {
            id: avatarDialog
            title: I18n.t("Chọn ảnh đại diện", "Choose your avatar")
            nameFilters: [I18n.t("Hình ảnh (*.jpg *.jpeg *.png *.webp)", "Images (*.jpg *.jpeg *.png *.webp)")]
            onAccepted: ZaloClient.profile.changeMyAvatar(TextUtils.urlText(selectedFile))
        }

        ZScrollView {
            id: bodyScroll
            anchors.top: avatarBorder.bottom
            anchors.topMargin: 8
            anchors.left: card.left
            anchors.right: card.right
            anchors.bottom: card.bottom
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            anchors.bottomMargin: 16
            clip: true
            contentWidth: availableWidth

            ColumnLayout {
                id: bodyColumn
                width: bodyScroll.availableWidth
                spacing: 12

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        TextEdit {
                            id: profileNameField
                            visible: !root.isEditing
                            textFormat: TextEdit.PlainText
                            Layout.fillWidth: true
                            readOnly: true
                            selectByMouse: true
                            text: ZaloClient.profile.displayName !== ""
                                  ? ZaloClient.profile.displayName
                                  : I18n.t("Người dùng Zalo", "Zalo User")
                            font.family: Theme.fontFamily
                            font.weight: Font.DemiBold
                            font.pixelSize: Theme.fontTitleLarge
                            color: Theme.clearColor
                            selectionColor: ThemeManager.accentColor
                            selectedTextColor: ThemeManager.selectionTextColor
                            wrapMode: TextEdit.Wrap

                            Item {
                                id: nameHalo
                                readonly property real haloStep: Math.PI / 6
                                anchors.fill: profileNameField
                                z: -1

                                Repeater {
                                    model: 12
                                    delegate: Text {
                                        id: haloCopy
                                        required property int index
                                        readonly property real angle: nameHalo.haloStep * haloCopy.index
                                        x: Math.cos(haloCopy.angle) * 1.4
                                        y: Math.sin(haloCopy.angle) * 1.4
                                        width: nameHalo.width
                                        height: nameHalo.height
                                        textFormat: Text.PlainText
                                        renderType: Text.QtRendering
                                        text: profileNameField.text
                                        font: profileNameField.font
                                        wrapMode: Text.Wrap
                                        color: root.profileNameHalo
                                    }
                                }

                                Text {
                                    anchors.fill: nameHalo
                                    textFormat: Text.PlainText
                                    renderType: Text.QtRendering
                                    text: profileNameField.text
                                    font: profileNameField.font
                                    wrapMode: Text.Wrap
                                    color: root.profileNameInk
                                }
                            }
                        }

                        ZTextField {
                            id: nameField
                            visible: root.isEditing
                            Layout.fillWidth: true
                            placeholderText: I18n.t("Tên hiển thị", "Display name")
                        }

                        Rectangle {
                            Layout.preferredHeight: 22
                            Layout.preferredWidth: badgeTxt.implicitWidth + 12
                            radius: 11
                            color: ZaloClient.profile.isSelf || !ZaloClient.profile.isInactive
                                   ? Theme.zaloBlueLight
                                   : ThemeManager.hoverColor

                            ZText {
                                id: badgeTxt
                                anchors.centerIn: parent
                                text: ZaloClient.profile.isSelf
                                      ? I18n.t("Bạn", "You")
                                      : ZaloClient.profile.isInactive ? I18n.t("Tài khoản đã ngừng hoạt động", "Account no longer active")
                                      : (ZaloClient.profile.isOfficial ? I18n.t("Tài khoản chính thức", "Official account")
                                         : (ZaloClient.profile.isFriend ? I18n.t("Bạn bè", "Friend") : I18n.t("Người lạ", "Stranger")))
                                font.pixelSize: Theme.fontCaption
                                font.weight: Font.DemiBold
                                color: ZaloClient.profile.isSelf || !ZaloClient.profile.isInactive
                                       ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
                            }
                        }
                    }

                    Rectangle {
                        id: statusCard
                        readonly property bool hasStatus: ZaloClient.profile.bio !== ""
                        visible: ZaloClient.profile.isSelf || statusCard.hasStatus
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        implicitHeight: statusRow.implicitHeight + 16
                        radius: 8
                        color: root.isEditing ? ThemeManager.surfaceAlpha90Color : ThemeManager.surfaceAlpha55Color
                        border.width: 1
                        border.color: ThemeManager.textAlpha10Color

                        RowLayout {
                            id: statusRow
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 6
                            anchors.topMargin: 8
                            anchors.bottomMargin: 8
                            spacing: 8

                            ZIcon {
                                Layout.alignment: Qt.AlignTop
                                Layout.topMargin: 2
                                name: "chat"
                                size: 14
                                color: profileBioText.color
                            }

                            TextEdit {
                                id: profileBioText
                                visible: !root.isEditing
                                Layout.fillWidth: true
                                readOnly: true
                                selectByMouse: statusCard.hasStatus
                                textFormat: statusCard.hasStatus ? TextEdit.RichText : TextEdit.PlainText
                                text: statusCard.hasStatus
                                      ? Theme.linkStyle + ZaloClient.linkifyText(ZaloClient.profile.bio)
                                      : I18n.t("Thêm trạng thái để bạn bè biết bạn đang thế nào…",
                                               "Add a status so friends know how you're doing…")
                                onLinkActivated: function(link: string): void { ZaloClient.openLink(link); }
                                HoverHandler { cursorShape: profileBioText.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.IBeamCursor }
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontBody
                                font.italic: !statusCard.hasStatus
                                color: statusCard.hasStatus ? ThemeManager.textColor : ThemeManager.placeholderColor
                                selectionColor: ThemeManager.accentColor
                                selectedTextColor: ThemeManager.selectionTextColor
                                wrapMode: TextEdit.Wrap
                            }

                            ZTextField {
                                id: statusField
                                visible: root.isEditing
                                Layout.fillWidth: true
                                maximumLength: 140
                                placeholderText: I18n.t("Trạng thái của bạn", "Your status")
                            }
                        }
                    }
                }

                ZText {
                    visible: ZaloClient.profile.isSelf && root.isEditing
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                    text: I18n.t("Ảnh bìa chỉ đổi được trong ứng dụng Zalo trên điện thoại.",
                                 "The cover photo can only be changed in the Zalo app on your phone.")
                }

                RowLayout {
                    id: selfActionRow
                    visible: ZaloClient.profile.isSelf
                    Layout.fillWidth: true
                    spacing: Theme.dp(6)

                    ZButton {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.dp(36)
                        variant: "primary"
                        iconName: root.isEditing ? "check" : "edit"
                        text: root.profileSaving ? I18n.t("Đang lưu...", "Saving...")
                              : root.isEditing ? I18n.t("Lưu", "Save") : I18n.t("Chỉnh sửa thông tin", "Edit profile")
                        enabled: !root.profileSaving
                        onClicked: root.isEditing ? root.saveProfile() : root.beginEditing()
                    }

                    ProfileIconButton {
                        objectName: "myQrButton"
                        iconName: "qr_code"
                        tooltipText: I18n.t("Xem mã QR của tôi", "View my QR code")
                        onClicked: myQrPopup.open()
                    }

                    ProfileIconButton {
                        objectName: "myQrShareButton"
                        iconName: "qr_share"
                        tooltipText: I18n.t("Chia sẻ mã QR của tôi", "Share my QR code")
                        onClicked: {
                            if (ZaloClient.myQr.imageUrl !== "") {
                                if (ZaloClient.shareMyQr()) ZaloClient.ui.showUserProfileModal = false;
                            } else {
                                root.myQrSharePending = true;
                                ZaloClient.loadMyQr();
                            }
                        }
                    }

                    ProfileIconButton {
                        objectName: "profileSelfShareContact"
                        visible: ZaloClient.isLoggedIn && ZaloClient.profile.userId !== ""
                        iconName: "contact_card"
                        tooltipText: I18n.t("Chia sẻ danh thiếp của tôi", "Share my contact card")
                        onClicked: {
                            const uid = ZaloClient.profile.userId;
                            const name = ZaloClient.profile.displayName;
                            ZaloClient.ui.showUserProfileModal = false;
                            ZaloClient.openShareCard(uid, name);
                        }
                    }

                    ProfileIconButton {
                        objectName: "profileSelfBankAccounts"
                        visible: ZaloClient.isLoggedIn
                        iconName: "bank"
                        tooltipText: I18n.t("Tài khoản ngân hàng", "Bank accounts")
                        onClicked: {
                            ZaloClient.ui.showUserProfileModal = false;
                            ZaloClient.ui.openBankAccounts("");
                        }
                    }
                }

                RowLayout {
                    id: otherActionRow
                    visible: !ZaloClient.profile.isSelf
                    Layout.fillWidth: true
                    spacing: Theme.dp(6)

                    ZButton {
                        objectName: "profileAddFriend"
                        visible: ZaloClient.isLoggedIn && ZaloClient.profile.userId !== "" && !ZaloClient.profile.isSelf
                                 && !ZaloClient.profile.isFriend && !ZaloClient.profile.isOfficial
                                 && ZaloClient.profile.userId !== ZaloClient.myCloudId
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.dp(36)
                        variant: ZaloClient.profile.friendRequestState === 1 ? "tonal" : "primary"
                        iconName: ZaloClient.profile.friendRequestState === 0 ? "user_add" : "user_check"
                        enabled: !root.friendRequestPending
                        text: ZaloClient.profile.friendRequestState === 2
                              ? I18n.t("Đồng ý kết bạn", "Accept request")
                              : ZaloClient.profile.friendRequestState === 1
                                ? I18n.t("Thu hồi lời mời", "Cancel request")
                                : I18n.t("Kết bạn", "Add friend")
                        onClicked: {
                            const uid = ZaloClient.profile.userId;
                            if (ZaloClient.profile.friendRequestState === 2) {
                                ZaloClient.friendRequests.accept(uid);
                            } else if (ZaloClient.profile.friendRequestState === 1) {
                                ZaloClient.friendRequests.cancelSent(uid);
                            } else {
                                root.friendRequestPending = true;
                                ZaloClient.people.sendFriendRequest(uid,
                                    I18n.t("Xin chào, kết bạn với mình nhé!", "Hi, let's connect on Zalo!"));
                            }
                        }
                    }

                    ZButton {
                        objectName: "profileChatButton"
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.dp(36)
                        variant: "primary"
                        iconName: "chat"
                        text: I18n.t("Nhắn tin", "Chat")
                        onClicked: {
                            ZaloClient.openConversationWithContact(ZaloClient.profile.userId, ZaloClient.profile.displayName, ZaloClient.profile.avatar);
                            ZaloClient.ui.showUserProfileModal = false;
                        }
                    }

                    ProfileIconButton {
                        visible: !ZaloClient.profile.isSelf && ZaloClient.profile.isFriend && !ZaloClient.profile.isOfficial
                                 && ZaloClient.profile.userId !== ZaloClient.myCloudId
                        iconName: "phone"
                        tooltipText: I18n.t("Gọi thoại", "Voice call")
                        onClicked: {
                            ZaloClient.ui.showUserProfileModal = false;
                            ZaloClient.startCallWithUser(ZaloClient.profile.userId, ZaloClient.profile.displayName, ZaloClient.profile.avatar, false);
                        }
                    }

                    ProfileIconButton {
                        visible: !ZaloClient.profile.isSelf && ZaloClient.profile.isFriend && !ZaloClient.profile.isOfficial
                                 && ZaloClient.profile.userId !== ZaloClient.myCloudId
                        iconName: "video"
                        tooltipText: I18n.t("Gọi video", "Video call")
                        onClicked: {
                            ZaloClient.ui.showUserProfileModal = false;
                            ZaloClient.startCallWithUser(ZaloClient.profile.userId, ZaloClient.profile.displayName, ZaloClient.profile.avatar, true);
                        }
                    }

                    ProfileIconButton {
                        objectName: "profileShareContact"
                        visible: ZaloClient.isLoggedIn && ZaloClient.profile.userId !== ""
                        iconName: "contact_card"
                        tooltipText: I18n.t("Chia sẻ danh thiếp", "Share contact card")
                        onClicked: {
                            const uid = ZaloClient.profile.userId;
                            const name = ZaloClient.profile.displayName;
                            ZaloClient.ui.showUserProfileModal = false;
                            ZaloClient.openShareCard(uid, name);
                        }
                    }

                    ProfileIconButton {
                        objectName: "profileAddToGroups"
                        visible: ZaloClient.isLoggedIn && !ZaloClient.profile.isSelf && !ZaloClient.profile.isOfficial
                                 && ZaloClient.profile.userId !== ZaloClient.myCloudId
                        iconName: "add_to_group"
                        tooltipText: I18n.t("Thêm vào nhóm", "Add to groups")
                        onClicked: groupPicker.openFor(ZaloClient.profile.userId, ZaloClient.profile.displayName)
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.dp(20)
                    spacing: 12

                    UserProfileInfoRows {
                        id: infoRows
                        editing: root.isEditing
                    }

                    Item { Layout.preferredHeight: Theme.dp(8) }

                    UserProfileAvatarHistory {
                        editing: root.isEditing
                        historyModel: root.avatarHistoryModel
                        onDeleteRequested: function(photoId: string): void {
                            avatarDeleteConfirm.pendingPhotoId = photoId;
                            avatarDeleteConfirm.open();
                        }
                    }

                    ColumnLayout {
                        visible: !ZaloClient.profile.isSelf
                        Layout.fillWidth: true
                        spacing: 8

                        UserProfileMutualGroups {}

                        Rectangle {
                            antialiasing: true
                            visible: !root.isEditing && !ZaloClient.profile.isSelf
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            Layout.topMargin: Theme.dp(4)
                            color: ThemeManager.dividerColor
                        }

                        UserProfileFooter {
                            id: footerRow
                            isEditing: root.isEditing
                            onReportRequested: reportConfirm.open()
                            onBlockRequested: blockConfirm.open()
                            onUnfriendRequested: unfriendConfirm.open()
                        }
                    }
                }
            }
        }
    }

    ZDialog {
        id: myQrPopup
        objectName: "myQrPopup"
        parent: root
        anchors.centerIn: parent
        width: Math.min(root.width - 32, Theme.dp(360))
        padding: Theme.dp(20)
        contentSpacing: Theme.dp(12)
        title: I18n.t("Mã QR của tôi", "My QR code")
        titlePixelSize: Theme.fontSubtitle
        onOpened: ZaloClient.loadMyQr()

        Image {
            objectName: "myQrImage"
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Theme.dp(300)
            Layout.preferredHeight: Theme.dp(300)
            source: ZaloClient.myQr.imageUrl
            smooth: true
            mipmap: true
            fillMode: Image.PreserveAspectFit
        }

        ZText {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: I18n.t("Bạn bè có thể tìm và kết nối với bạn khi quét mã QR này. Chia sẻ để có nhiều bạn hơn.",
                         "Friends can find and connect with you by scanning this QR code. Share it to get more friends.")
            font.pixelSize: Theme.fontCaption
            color: ThemeManager.secondaryTextColor
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            ZButton {
                objectName: "shareMyQrButton"
                Layout.fillWidth: true
                variant: "tonal"
                iconName: "share"
                text: I18n.t("Chia sẻ", "Share")
                onClicked: {
                    if (!ZaloClient.shareMyQr()) return;
                    myQrPopup.close();
                    ZaloClient.ui.showUserProfileModal = false;
                }
            }

            ZButton {
                objectName: "copyMyQrButton"
                Layout.fillWidth: true
                variant: "tonal"
                iconName: "copy"
                text: I18n.t("Copy ảnh", "Copy image")
                onClicked: ZaloClient.copyMyQrImage()
            }

            ZButton {
                objectName: "saveMyQrButton"
                Layout.fillWidth: true
                variant: "primary"
                iconName: "download"
                text: I18n.t("Tải QR", "Save QR")
                onClicked: ZaloClient.saveMyQrPng()
            }
        }
    }

    AddToGroupsPopup {
        id: groupPicker
    }
}
