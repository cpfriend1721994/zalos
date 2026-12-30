pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: root
    property string pendingAvatarPhotoId: ""
    function openUnfriendConfirm(): void {
        unfriendConfirmLazy.open();
    }
    function openAvatarDeleteConfirm(photoId: string): void {
        root.pendingAvatarPhotoId = photoId;
        avatarDeleteConfirmLazy.open();
    }
    function openBlockConfirm(): void {
        blockConfirmLazy.open();
    }
    function openReportConfirm(): void {
        reportConfirmLazy.open();
    }
    LazyPopup {
        id: unfriendConfirmLazy
        destroyOnClose: true
        ZConfirmDialog {
            danger: true
            title: I18n.t("Xóa bạn này?", "Unfriend this person?")
            message: I18n.t("Người này sẽ bị xóa khỏi danh sách bạn bè của bạn. Bạn có thể gửi lời mời lại sau.", "This person will be removed from your friends. You can send a new request later.")
            okText: I18n.t("Xóa bạn", "Unfriend")
            onAccepted: ZaloClient.removeFriend(ZaloClient.profile.userId)
        }
    }
    LazyPopup {
        id: avatarDeleteConfirmLazy
        destroyOnClose: true
        ZConfirmDialog {
            objectName: "avatarDeleteConfirmDialog"
            danger: true
            title: I18n.t("Xóa ảnh đại diện này?", "Delete this profile picture?")
            okText: I18n.t("Xóa", "Delete")
            onAccepted: ZaloClient.profile.deleteMyAvatar(root.pendingAvatarPhotoId)
        }
    }
    LazyPopup {
        id: blockConfirmLazy
        destroyOnClose: true
        ZConfirmDialog {
            objectName: "blockConfirmDialog"
            danger: true
            title: I18n.t("Chặn người này?", "Block this person?")
            message: I18n.t("Người này sẽ không gửi được tin nhắn hay gọi cho bạn. Bạn có thể bỏ chặn bất cứ lúc nào.", "This person will not be able to message or call you. You can unblock them at any time.")
            okText: I18n.t("Chặn", "Block")
            onAccepted: ZaloClient.blockList.block(ZaloClient.profile.userId)
        }
    }
    LazyPopup {
        id: reportConfirmLazy
        destroyOnClose: true
        ZConfirmDialog {
            danger: true
            title: I18n.t("Báo cáo người này?", "Report this person?")
            message: I18n.t("Báo cáo sẽ được gửi tới Zalo để xem xét. Bạn có thể chặn người này ngay bây giờ.", "The report will be sent to Zalo for review. You can block this person right away.")
            okText: I18n.t("Báo cáo", "Report")
            onAccepted: ZaloClient.reportAbuse(ZaloClient.profile.userId, false, 0, "")
        }
    }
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
        if (!ZaloClient.profile.hasEdits(nameField.text, infoRows.genderValue, infoRows.birthdayText, statusField.text)) {
            root.isEditing = false;
            return;
        }
        root.profileSaving = true;
        ZaloClient.profile.saveEdits(nameField.text, infoRows.genderValue, infoRows.birthdayText, statusField.text);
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
        target: ZaloClient.profile.myQr
        function onChanged(): void {
            if (!root.myQrSharePending || ZaloClient.profile.myQr.imageUrl === "") return;
            root.myQrSharePending = false;
            if (ZaloClient.profile.shareMyQr()) ZaloClient.ui.showUserProfileModal = false;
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

    component ProfileIconButton: ZIconButton {
        Layout.preferredWidth: Theme.dp(36)
        Layout.preferredHeight: Theme.dp(36)
        radius: Theme.radiusSmall
        color: ThemeManager.controlFillColor
        hoverColor: ThemeManager.controlFillHoverColor
        fadeDuration: 100
        borderColor: ThemeManager.controlBorderColor
        borderWidth: 1
        iconSize: 16
        pressedScale: 1.0
        activeFocusOnTab: false
        tooltipDelay: 400
    }

    Component {
        id: selfActions
        RowLayout {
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
                tooltip: I18n.t("Xem mã QR của tôi", "View my QR code")
                onClicked: root.openMyQr()
            }

            ProfileIconButton {
                objectName: "myQrShareButton"
                iconName: "qr_share"
                tooltip: I18n.t("Chia sẻ mã QR của tôi", "Share my QR code")
                onClicked: {
                    if (ZaloClient.profile.myQr.imageUrl !== "") {
                        if (ZaloClient.profile.shareMyQr()) ZaloClient.ui.showUserProfileModal = false;
                    } else {
                        root.myQrSharePending = true;
                        ZaloClient.profile.loadMyQr();
                    }
                }
            }

            ProfileIconButton {
                objectName: "profileSelfShareContact"
                visible: ZaloClient.isLoggedIn && ZaloClient.profile.userId !== ""
                iconName: "contact_card"
                tooltip: I18n.t("Chia sẻ danh thiếp của tôi", "Share my contact card")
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
                tooltip: I18n.t("Tài khoản ngân hàng", "Bank accounts")
                onClicked: {
                    ZaloClient.ui.showUserProfileModal = false;
                    ZaloClient.ui.openBankAccounts("");
                }
            }
        }
    }

    Component {
        id: otherActions
        RowLayout {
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
                tooltip: I18n.t("Gọi thoại", "Voice call")
                onClicked: {
                    ZaloClient.ui.showUserProfileModal = false;
                    ZaloClient.startCallWithUser(ZaloClient.profile.userId, ZaloClient.profile.displayName, ZaloClient.profile.avatar, false);
                }
            }

            ProfileIconButton {
                visible: !ZaloClient.profile.isSelf && ZaloClient.profile.isFriend && !ZaloClient.profile.isOfficial
                         && ZaloClient.profile.userId !== ZaloClient.myCloudId
                iconName: "video"
                tooltip: I18n.t("Gọi video", "Video call")
                onClicked: {
                    ZaloClient.ui.showUserProfileModal = false;
                    ZaloClient.startCallWithUser(ZaloClient.profile.userId, ZaloClient.profile.displayName, ZaloClient.profile.avatar, true);
                }
            }

            ProfileIconButton {
                objectName: "profileShareContact"
                visible: ZaloClient.isLoggedIn && ZaloClient.profile.userId !== ""
                iconName: "contact_card"
                tooltip: I18n.t("Chia sẻ danh thiếp", "Share contact card")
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
                tooltip: I18n.t("Thêm vào nhóm", "Add to groups")
                onClicked: root.openGroupPicker(ZaloClient.profile.userId, ZaloClient.profile.displayName)
            }
        }
    }

    ZSurface {
        id: card
        anchors.centerIn: parent
        width: Math.max(0, Math.min(root.width - Theme.dp(32), Math.max(Theme.dp(396), footerLoader.implicitWidth + 48)))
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
                coverBackdrop.actionsBottom = actionRow.mapToItem(card, 0, actionRow.height).y;
            }

            Component.onCompleted: coverBackdrop.refreshActionsBottom()

            Connections {
                target: actionRow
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
                ZLazyTip {
                    host: mouseAreaTip1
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
                borderColor: ThemeManager.borderColor
                borderWidth: 1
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
                ZLazyTip {
                    host: mouseAreaTip3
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
                borderColor: ThemeManager.surfaceColor
                borderWidth: 2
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
                                anchors.fill: profileNameField
                                z: -1

                                Text {
                                    anchors.fill: nameHalo
                                    textFormat: Text.PlainText
                                    renderType: Text.QtRendering
                                    text: profileNameField.text
                                    font: profileNameField.font
                                    wrapMode: Text.Wrap
                                    style: Text.Outline
                                    styleColor: root.profileNameHalo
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
                                      ? Theme.linkStyle + ZaloClient.links.linkifyText(ZaloClient.profile.bio)
                                      : I18n.t("Thêm trạng thái để bạn bè biết bạn đang thế nào…",
                                               "Add a status so friends know how you're doing…")
                                onLinkActivated: function(link: string): void { ZaloClient.links.openLink(link); }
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

                Loader {
                    id: actionRow
                    Layout.fillWidth: true
                    sourceComponent: ZaloClient.profile.isSelf ? selfActions : otherActions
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
                            root.openAvatarDeleteConfirm(photoId);
                        }
                    }

                    ColumnLayout {
                        visible: !ZaloClient.profile.isSelf
                        Layout.fillWidth: true
                        spacing: 8

                        Loader {
                            active: !ZaloClient.profile.isSelf
                            Layout.fillWidth: true
                            sourceComponent: ColumnLayout {
                                spacing: 8
                                UserProfileMutualGroups {}
                                ZDivider {
                                    Layout.topMargin: Theme.dp(4)
                                    color: ThemeManager.dividerColor
                                }
                            }
                        }

                        Loader {
                            id: footerLoader
                            active: !ZaloClient.profile.isSelf
                            Layout.fillWidth: true
                            sourceComponent: UserProfileFooter {
                                onReportRequested: root.openReportConfirm()
                                onBlockRequested: root.openBlockConfirm()
                                onUnfriendRequested: root.openUnfriendConfirm()
                            }
                        }
                    }
                }
            }
        }
    }

    function openMyQr(): void {
        myQrPopupLazy.open();
    }
    LazyPopup {
        id: myQrPopupLazy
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
            onOpened: ZaloClient.profile.loadMyQr()

            Image {
                objectName: "myQrImage"
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: Theme.dp(300)
                Layout.preferredHeight: Theme.dp(300)
                sourceSize.width: Theme.dp(300)
                sourceSize.height: Theme.dp(300)
                source: ZaloClient.profile.myQr.imageUrl
                asynchronous: true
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
                        if (!ZaloClient.profile.shareMyQr()) return;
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
                    onClicked: ZaloClient.profile.copyMyQrImage()
                }

                ZButton {
                    objectName: "saveMyQrButton"
                    Layout.fillWidth: true
                    variant: "primary"
                    iconName: "download"
                    text: I18n.t("Tải QR", "Save QR")
                    onClicked: ZaloClient.profile.saveMyQrPng()
                }
            }
        }
    }

    property string pendingGroupUid: ""
    property string pendingGroupName: ""
    function openGroupPicker(uid: string, name: string): void {
        root.pendingGroupUid = uid;
        root.pendingGroupName = name;
        groupPickerLoader.active = true;
        if (groupPickerLoader.item) (groupPickerLoader.item as AddToGroupsPopup).openFor(uid, name);
    }
    Loader {
        id: groupPickerLoader
        active: false
        source: active ? Qt.resolvedUrl("AddToGroupsPopup.qml") : ""
        onLoaded: (item as AddToGroupsPopup).openFor(root.pendingGroupUid, root.pendingGroupName)
    }
    Connections {
        target: groupPickerLoader.item
        ignoreUnknownSignals: true
        function onClosed(): void { groupPickerLoader.active = false; }
    }
}
