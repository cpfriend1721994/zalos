pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Item {
    ZConfirmDialog {
        id: unfriendConfirm
        maxWidth: Theme.dp(360)
        danger: true
        title: I18n.t("Xóa bạn này?", "Unfriend this person?")
        okText: I18n.t("Xóa bạn", "Unfriend")
        onAccepted: ZaloClient.removeFriend(ZaloClient.profileUserId)
        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Người này sẽ bị xóa khỏi danh sách bạn bè của bạn. Bạn có thể gửi lời mời lại sau.", "This person will be removed from your friends. You can send a new request later.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
        }
    }
    ZConfirmDialog {
        id: avatarDeleteConfirm
        objectName: "avatarDeleteConfirmDialog"
        property string pendingPhotoId: ""
        maxWidth: Theme.dp(360)
        danger: true
        title: I18n.t("Xóa ảnh đại diện này?", "Delete this profile picture?")
        okText: I18n.t("Xóa", "Delete")
        onAccepted: ZaloClient.deleteMyAvatar(avatarDeleteConfirm.pendingPhotoId)
    }
    ZConfirmDialog {
        id: blockConfirm
        objectName: "blockConfirmDialog"
        maxWidth: Theme.dp(360)
        danger: true
        title: I18n.t("Chặn người này?", "Block this person?")
        okText: I18n.t("Chặn", "Block")
        onAccepted: ZaloClient.blockUser(ZaloClient.profileUserId)
        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Người này sẽ không gửi được tin nhắn hay gọi cho bạn. Bạn có thể bỏ chặn bất cứ lúc nào.", "This person will not be able to message or call you. You can unblock them at any time.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
        }
    }
    ZConfirmDialog {
        id: reportConfirm
        maxWidth: Theme.dp(360)
        danger: true
        title: I18n.t("Báo cáo người này?", "Report this person?")
        okText: I18n.t("Báo cáo", "Report")
        onAccepted: ZaloClient.reportAbuse(ZaloClient.profileUserId, false, 0, "")
        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Báo cáo sẽ được gửi tới Zalo để xem xét. Bạn có thể chặn người này ngay bây giờ.", "The report will be sent to Zalo for review. You can block this person right away.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
        }
    }
    id: root
    function cancelEditing(): bool {
        if (!statusCard.editingStatus) return false;
        statusCard.editingStatus = false;
        return true;
    }
    anchors.fill: parent
    visible: ZaloClient.ui.showUserProfileModal
    z: 999

    property bool isEditing: false
    property bool profileSaving: false

    Connections {
        target: ZaloClient
        function onProfileUpdateFinished(ok: bool): void {
            root.profileSaving = false;
            if (ok) root.isEditing = false;
        }
    }
    property int editGender: ZaloClient.profileGender
    property bool friendRequestPending: false
    property string friendRequestTarget: ""
    property string friendRequestSentTo: ""

    Connections {
        target: ZaloClient
        function onFriendRequestFinished(ok: bool, message: string): void {
            if (!root.friendRequestPending)
                return;
            root.friendRequestPending = false;
            if (ok)
                root.friendRequestSentTo = root.friendRequestTarget;
            ZaloClient.showNotice(message);
        }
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

    function formatPhone(raw: string): string {
        let digits = "";
        const rawLen = raw.length;
        for (let i = 0; i < rawLen; i++) {
            const c = TextUtils.substring(raw, i, i + 1);
            if (c >= "0" && c <= "9") digits += c;
        }
        const digitsLen = digits.length;
        if (digitsLen === 0) return raw;
        const head = TextUtils.substring(digits, 0, 2);
        const firstDigit = TextUtils.substring(digits, 0, 1);
        let national = digits;
        let prefix = "";
        if (head === "84") {
            prefix = "+84 ";
            national = TextUtils.substring(digits, 2, digitsLen);
        } else if (firstDigit === "0") {
            national = TextUtils.substring(digits, 1, digitsLen);
            prefix = "0";
        }
        const nationalLen = national.length;
        let grouped = "";
        for (let j = 0; j < nationalLen; j++) {
            if (j > 0 && (nationalLen - j) % 3 === 0) grouped += " ";
            grouped += TextUtils.substring(national, j, j + 1);
        }
        return prefix + grouped;
    }

    Component.onCompleted: visibleChanged()
    onVisibleChanged: {
        if (!visible) {
            isEditing = false;
        } else {
            editGender = ZaloClient.profileGender;
            if (nameEdit) nameEdit.text = ZaloClient.profileDisplayName;
            if (dobEdit) dobEdit.text = ZaloClient.profileDob;
            if (bioEdit) bioEdit.text = ZaloClient.profileBio;
            if (ZaloClient.profileIsSelf) ZaloClient.loadMyAvatarHistory();
        }
    }

    Connections {
        target: ZaloClient
        function onCurrentProfileChanged() {
            if (!root.isEditing) {
                root.editGender = ZaloClient.profileGender;
                if (nameEdit) nameEdit.text = ZaloClient.profileDisplayName;
                if (dobEdit) dobEdit.text = ZaloClient.profileDob;
                if (bioEdit) bioEdit.text = ZaloClient.profileBio;
            }
        }
    }

    ZModalScrim {
        shown: root.visible
        fadeDuration: 160
        onDismissed: ZaloClient.closeUserProfile()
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
            shown: iconBtnMouse.containsMouse && iconBtn.tooltipText.length > 0
            openDelay: 300
            text: iconBtn.tooltipText
        }
    }

    component ProfileFooterButton: Rectangle {
        id: footerBtn
        property string iconName: ""
        property string label: ""
        property string tooltipText: ""
        property color textColor: ThemeManager.textColor
        property color iconColor: ThemeManager.secondaryTextColor
        property color hoverBg: ThemeManager.inputFillHoverColor
        signal clicked()
        readonly property real contentWidth: Theme.dp(14) + Theme.dp(5) + footerLabel.implicitWidth + Theme.dp(20)

        Layout.fillWidth: true
        Layout.minimumWidth: footerBtn.contentWidth
        Layout.preferredWidth: footerBtn.contentWidth
        Layout.preferredHeight: Theme.dp(32)
        radius: Theme.radiusSmall
        color: footerBtnMouse.containsMouse ? footerBtn.hoverBg : ThemeManager.inputFillColor
        Behavior on color { ColorAnimation { duration: 100 } }
        Accessible.role: Accessible.Button
        Accessible.name: footerBtn.tooltipText.length > 0 ? footerBtn.tooltipText : footerBtn.label
        Accessible.onPressAction: footerBtn.clicked()

        Row {
            anchors.centerIn: parent
            spacing: Theme.dp(5)
            ZIcon {
                anchors.verticalCenter: parent.verticalCenter
                name: footerBtn.iconName
                size: 14
                color: footerBtn.iconColor
            }
            Text {
                id: footerLabel
                textFormat: Text.PlainText
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, footerBtn.width - Theme.dp(14) - Theme.dp(5) - Theme.dp(16))
                elide: Text.ElideRight
                text: footerBtn.label
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                font.weight: Font.Medium
                color: footerBtn.textColor
            }
        }

        MouseArea {
            id: footerBtnMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: footerBtn.clicked()
        }

        ZTip {
            shown: footerBtnMouse.containsMouse && footerBtn.tooltipText.length > 0
            openDelay: 400
            text: footerBtn.tooltipText
        }
    }

    Rectangle {
        id: card
        anchors.centerIn: parent
        width: Math.max(0, Math.min(parent.width - Theme.dp(32), Math.max(Theme.dp(396), footerRow.implicitWidth + 48)))
        height: Math.max(0, Math.min(parent.height - Theme.dp(40),
                avatarBorder.y + avatarBorder.height + bodyScroll.anchors.topMargin + bodyColumn.implicitHeight + bodyScroll.anchors.bottomMargin))
        Behavior on height { NumberAnimation { duration: 200; easing.type: Easing.OutQuad } }
        scale: root.visible ? 1.0 : 0.92
        opacity: root.visible ? 1.0 : 0.0
        Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutBack } }
        Behavior on opacity { NumberAnimation { duration: 150 } }
        radius: Theme.radiusLarge
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
        clip: true

        MouseArea { anchors.fill: parent }

        Item {
            id: coverArea
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 120
            clip: true

            Rectangle {
                width: parent.width
                height: parent.height + card.radius
                radius: card.radius
                gradient: Gradient {
                    GradientStop { position: 0.0; color: ThemeManager.isDarkMode ? ThemeManager.surfaceColor : Theme.zaloBlue }
                    GradientStop { position: 1.0; color: ThemeManager.isDarkMode ? ThemeManager.cardBackgroundColor : Theme.zaloBlueHover }
                }
            }

            ZRoundedImage {
                width: parent.width
                height: parent.height + card.radius
                radius: card.radius
                visible: (ZaloClient.profileCover || "").length > 0
                source: ZaloClient.profileCover
                sourceSize.width: Math.max(1, Math.min(4096, Math.round(width * Screen.devicePixelRatio)))
                fillMode: Image.PreserveAspectCrop
            }

            MouseArea {
                id: mouseAreaTip1
                anchors.fill: parent
                enabled: (ZaloClient.profileCover || "").length > 0
                hoverEnabled: true
                cursorShape: (ZaloClient.profileCover || "").length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: {
                    if ((ZaloClient.profileCover || "").length > 0) {
                        root.showProfileImage(ZaloClient.profileCover, ZaloClient.profileDisplayName);
                    }
                }
                ZTip {
                    shown: mouseAreaTip1.containsMouse && (ZaloClient.profileCover || "").length > 0
                    openDelay: 600
                    text: I18n.t("Xem ảnh bìa", "View cover photo")
                }
            }

            Rectangle {
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: Theme.dp(10)
                width: Theme.dp(30)
                height: Theme.dp(30)
                radius: width / 2
                color: closeMouse.containsMouse ? ThemeManager.inputFillHoverColor : ThemeManager.inputFillColor
                border.color: ThemeManager.borderColor
                border.width: 1

                ZIcon {
                    anchors.centerIn: parent
                    name: "close"
                    size: 14
                    color: ThemeManager.textColor
                }

                MouseArea {
                    id: closeMouse
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    hoverEnabled: true
                    onClicked: ZaloClient.closeUserProfile()
                }
            }
        }

        Rectangle {
            visible: ZaloClient.profileIsSelf
            anchors.right: coverArea.right
            anchors.bottom: coverArea.bottom
            anchors.margins: Theme.dp(10)
            z: 3
            width: Theme.dp(28)
            height: Theme.dp(28)
            radius: width / 2
            color: coverInfoMouse.containsMouse ? "#8C000000" : "#66000000"
            ZIcon { anchors.centerIn: parent; name: "photo_camera"; size: 15; color: "#FFFFFF" }
            MouseArea {
                id: coverInfoMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: coverTip.show(3000)
                ZTip {
                    id: coverTip
                    shown: coverInfoMouse.containsMouse
                    text: I18n.t("Ảnh bìa chỉ đổi được trong ứng dụng Zalo trên điện thoại",
                                     "The cover photo can only be changed in the Zalo phone app")
                }
            }
        }

        Rectangle {
            id: avatarBorder
            anchors.left: parent.left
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
                avatarUrl: ZaloClient.profileAvatar
                name: ZaloClient.profileDisplayName
                isVerified: ZaloClient.profileIsOfficial || ZaloClient.profileUserId === ZaloClient.myCloudId
                showStatusDot: !ZaloClient.profileIsSelf && !ZaloClient.profileIsOfficial && ZaloClient.profileUserId !== ZaloClient.myCloudId
                isOnline: ZaloClient.profileUserId !== "" && ZaloClient.profileIsOnline
            }

            MouseArea {
                id: mouseAreaTip3
                anchors.fill: parent
                enabled: (ZaloClient.profileAvatar || "").length > 0
                hoverEnabled: true
                cursorShape: (ZaloClient.profileAvatar || "").length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: {
                    if ((ZaloClient.profileAvatar || "").length > 0) {
                        root.showProfileImage(ZaloClient.profileFullAvatar || ZaloClient.profileAvatar, ZaloClient.profileDisplayName);
                    }
                }
                ZTip {
                    shown: mouseAreaTip3.containsMouse && (ZaloClient.profileAvatar || "").length > 0
                    openDelay: 600
                    text: I18n.t("Xem ảnh đại diện", "View avatar")
                }
            }

            Rectangle {
                visible: ZaloClient.profileIsSelf
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                width: Theme.dp(28)
                height: Theme.dp(28)
                radius: width / 2
                color: avatarEditMouse.containsMouse ? ThemeManager.inputFillHoverColor : ThemeManager.inputFillColor
                border.color: ThemeManager.surfaceColor
                border.width: 2
                ZIcon { anchors.centerIn: parent; name: "photo_camera"; size: 15; color: ThemeManager.textColor }
                MouseArea {
                    id: avatarEditMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: avatarDialog.open()
                    ZTip {
                        shown: avatarEditMouse.containsMouse
                        text: I18n.t("Đổi ảnh đại diện", "Change avatar")
                    }
                }
            }
        }

        ZFilePicker {
            id: avatarDialog
            title: I18n.t("Chọn ảnh đại diện", "Choose your avatar")
            nameFilters: [I18n.t("Hình ảnh (*.jpg *.jpeg *.png *.webp)", "Images (*.jpg *.jpeg *.png *.webp)")]
            onAccepted: ZaloClient.changeMyAvatar(TextUtils.urlText(selectedFile))
        }

        ZScrollView {
            id: bodyScroll
            anchors.top: avatarBorder.bottom
            anchors.topMargin: 8
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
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
                            textFormat: TextEdit.PlainText
                            Layout.fillWidth: true
                            readOnly: true
                            selectByMouse: true
                            text: ZaloClient.profileDisplayName.length > 0
                                  ? ZaloClient.profileDisplayName
                                  : I18n.t("Người dùng Zalo", "Zalo User")
                            font.family: Theme.fontFamily
                            font.weight: Font.DemiBold
                            font.pixelSize: Theme.fontTitleLarge
                            color: ThemeManager.textColor
                            selectionColor: Theme.zaloBlueLight
                            wrapMode: TextEdit.Wrap
                        }

                        Rectangle {
                            Layout.preferredHeight: 22
                            Layout.preferredWidth: badgeTxt.implicitWidth + 12
                            radius: 11
                            color: ZaloClient.profileIsSelf
                                   ? Theme.zaloBlueLight
                                   : ThemeManager.hoverColor

                            Text {
                                textFormat: Text.PlainText
                                id: badgeTxt
                                anchors.centerIn: parent
                                text: ZaloClient.profileIsSelf
                                      ? I18n.t("Bạn", "You")
                                      : ZaloClient.profileIsInactive ? I18n.t("Tài khoản đã ngừng hoạt động", "Account no longer active")
                                      : (ZaloClient.profileIsOfficial ? I18n.t("Tài khoản chính thức", "Official account")
                                         : (ZaloClient.profileIsFriend ? I18n.t("Bạn bè", "Friend") : I18n.t("Người lạ", "Stranger")))
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontCaption
                                font.weight: Font.DemiBold
                                color: ZaloClient.profileIsSelf ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
                            }
                        }
                    }

                    TextEdit {
                        textFormat: TextEdit.PlainText
                        visible: ZaloClient.profileZaloName.length > 0 && ZaloClient.profileZaloName !== ZaloClient.profileDisplayName
                        Layout.fillWidth: true
                        readOnly: true
                        selectByMouse: true
                        text: I18n.t("Tên Zalo: ", "Zalo Name: ") + ZaloClient.profileZaloName
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                        selectionColor: Theme.zaloBlueLight
                        wrapMode: TextEdit.Wrap
                    }

                    Rectangle {
                        id: statusCard
                        property bool editingStatus: false
                        readonly property bool hasStatus: ZaloClient.profileBio.length > 0
                        visible: !root.isEditing && (ZaloClient.profileIsSelf || statusCard.hasStatus)
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        implicitHeight: statusRow.implicitHeight + 16
                        radius: 8
                        color: ThemeManager.inputFillColor

                        function startEdit(): void {
                            statusField.text = ZaloClient.profileBio;
                            statusCard.editingStatus = true;
                            statusField.forceActiveFocus();
                        }
                        function save(): void {
                            ZaloClient.updateMyStatus(statusField.text);
                            statusCard.editingStatus = false;
                        }

                        Connections {
                            target: ZaloClient
                            function onCurrentProfileChanged() { statusCard.editingStatus = false; }
                        }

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
                                color: Theme.zaloBlue
                            }

                            TextEdit {
                                id: profileBioText
                                visible: !statusCard.editingStatus
                                Layout.fillWidth: true
                                readOnly: true
                                selectByMouse: statusCard.hasStatus
                                textFormat: statusCard.hasStatus ? TextEdit.RichText : TextEdit.PlainText
                                text: statusCard.hasStatus
                                      ? Theme.linkStyle + ZaloClient.linkifyText(ZaloClient.profileBio)
                                      : I18n.t("Thêm trạng thái để bạn bè biết bạn đang thế nào…",
                                               "Add a status so friends know how you're doing…")
                                onLinkActivated: function(link) { ZaloClient.openLink(link); }
                                HoverHandler { cursorShape: profileBioText.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.IBeamCursor }
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontBody
                                font.italic: !statusCard.hasStatus
                                color: statusCard.hasStatus ? ThemeManager.textColor : ThemeManager.placeholderColor
                                selectionColor: Theme.zaloBlueLight
                                wrapMode: TextEdit.Wrap

                                MouseArea {
                                    anchors.fill: parent
                                    enabled: ZaloClient.profileIsSelf && !statusCard.hasStatus
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: statusCard.startEdit()
                                }
                            }

                            ZTextField {
                                id: statusField
                                visible: statusCard.editingStatus
                                Layout.fillWidth: true
                                maximumLength: 140
                                placeholderText: I18n.t("Trạng thái của bạn", "Your status")
                                onAccepted: statusCard.save()
                                Keys.onEscapePressed: statusCard.editingStatus = false
                            }

                            Rectangle {
                                visible: ZaloClient.profileIsSelf && !statusCard.editingStatus
                                Layout.alignment: Qt.AlignTop
                                Layout.preferredWidth: Theme.dp(24)
                                Layout.preferredHeight: Theme.dp(24)
                                radius: width / 2
                                color: statusEditMouse.containsMouse ? ThemeManager.inputFillHoverColor : ThemeManager.inputFillColor
                                ZIcon { anchors.centerIn: parent; name: "edit"; size: 13; color: ThemeManager.secondaryTextColor }
                                MouseArea {
                                    id: statusEditMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: statusCard.startEdit()
                                    ZTip {
                                        shown: statusEditMouse.containsMouse
                                        text: I18n.t("Sửa trạng thái", "Edit status")
                                    }
                                }
                            }

                            Rectangle {
                                visible: statusCard.editingStatus
                                Layout.preferredWidth: Theme.dp(28)
                                Layout.preferredHeight: Theme.dp(28)
                                radius: width / 2
                                color: statusSaveMouse.containsMouse ? Theme.zaloBlueHover : Theme.zaloBlue
                                ZIcon { anchors.centerIn: parent; name: "check"; size: 14; color: "#FFFFFF" }
                                MouseArea {
                                    id: statusSaveMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: statusCard.save()
                                }
                            }

                            Rectangle {
                                visible: statusCard.editingStatus
                                Layout.preferredWidth: Theme.dp(28)
                                Layout.preferredHeight: Theme.dp(28)
                                radius: width / 2
                                color: statusCancelMouse.containsMouse ? ThemeManager.inputFillHoverColor : ThemeManager.inputFillColor
                                ZIcon { anchors.centerIn: parent; name: "close"; size: 12; color: ThemeManager.secondaryTextColor }
                                MouseArea {
                                    id: statusCancelMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: statusCard.editingStatus = false
                                }
                            }
                        }
                    }
                }

                RowLayout {
                    visible: !root.isEditing && ZaloClient.profileIsSelf
                    Layout.fillWidth: true
                    spacing: Theme.dp(6)

                    ZButton {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.dp(36)
                        variant: "tonal"
                        iconName: "edit"
                        text: I18n.t("Chỉnh sửa thông tin", "Edit profile")
                        onClicked: {
                            nameEdit.text = ZaloClient.profileDisplayName;
                            dobEdit.text = ZaloClient.profileDob;
                            bioEdit.text = ZaloClient.profileBio;
                            root.editGender = ZaloClient.profileGender;
                            root.isEditing = true;
                        }
                    }

                    ProfileIconButton {
                        objectName: "myQrButton"
                        iconName: "qr_code"
                        tooltipText: I18n.t("Mã QR của tôi", "My QR code")
                        onClicked: myQrPopup.open()
                    }

                    ProfileIconButton {
                        objectName: "profileSelfShareContact"
                        visible: ZaloClient.isLoggedIn && ZaloClient.profileUserId.length > 0
                        iconName: "contact_card"
                        tooltipText: I18n.t("Chia sẻ danh thiếp của tôi", "Share my contact card")
                        onClicked: {
                            const uid = ZaloClient.profileUserId;
                            const name = ZaloClient.profileDisplayName;
                            ZaloClient.closeUserProfile();
                            ZaloClient.openShareCard(uid, name);
                        }
                    }
                }

                RowLayout {
                    visible: !root.isEditing && !ZaloClient.profileIsSelf
                    Layout.fillWidth: true
                    spacing: Theme.dp(6)

                    ZButton {
                        objectName: "profileAddFriend"
                        visible: ZaloClient.isLoggedIn && ZaloClient.profileUserId.length > 0 && !ZaloClient.profileIsSelf
                                 && !ZaloClient.profileIsFriend && !ZaloClient.profileIsOfficial
                                 && ZaloClient.profileUserId !== ZaloClient.myCloudId
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.dp(36)
                        variant: "tonal"
                        iconName: root.friendRequestSentTo === ZaloClient.profileUserId ? "user_check" : "user_add"
                        enabled: !root.friendRequestPending && root.friendRequestSentTo !== ZaloClient.profileUserId
                        text: root.friendRequestSentTo === ZaloClient.profileUserId
                              ? I18n.t("Đã gửi lời mời", "Request sent")
                              : I18n.t("Kết bạn", "Add friend")
                        onClicked: {
                            root.friendRequestTarget = ZaloClient.profileUserId;
                            root.friendRequestPending = true;
                            ZaloClient.sendFriendRequest(ZaloClient.profileUserId,
                                I18n.t("Xin chào, kết bạn với mình nhé!", "Hi, let's connect on Zalo!"));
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
                            ZaloClient.openConversationWithContact(ZaloClient.profileUserId, ZaloClient.profileDisplayName, ZaloClient.profileAvatar);
                            ZaloClient.closeUserProfile();
                        }
                    }

                    ProfileIconButton {
                        visible: !ZaloClient.profileIsSelf && ZaloClient.profileIsFriend && !ZaloClient.profileIsOfficial
                                 && ZaloClient.profileUserId !== ZaloClient.myCloudId
                        iconName: "phone"
                        tooltipText: I18n.t("Gọi thoại", "Voice call")
                        onClicked: {
                            ZaloClient.closeUserProfile();
                            ZaloClient.startVoiceCall();
                        }
                    }

                    ProfileIconButton {
                        visible: !ZaloClient.profileIsSelf && ZaloClient.profileIsFriend && !ZaloClient.profileIsOfficial
                                 && ZaloClient.profileUserId !== ZaloClient.myCloudId
                        iconName: "video"
                        tooltipText: I18n.t("Gọi video", "Video call")
                        onClicked: {
                            ZaloClient.closeUserProfile();
                            ZaloClient.startVideoCall();
                        }
                    }

                    ProfileIconButton {
                        objectName: "profileShareContact"
                        visible: ZaloClient.isLoggedIn && ZaloClient.profileUserId.length > 0
                        iconName: "contact_card"
                        tooltipText: I18n.t("Chia sẻ danh thiếp", "Share contact card")
                        onClicked: {
                            const uid = ZaloClient.profileUserId;
                            const name = ZaloClient.profileDisplayName;
                            ZaloClient.closeUserProfile();
                            ZaloClient.openShareCard(uid, name);
                        }
                    }

                    ProfileIconButton {
                        objectName: "profileAddToGroups"
                        visible: ZaloClient.isLoggedIn && !ZaloClient.profileIsSelf && !ZaloClient.profileIsOfficial
                                 && ZaloClient.profileUserId !== ZaloClient.myCloudId
                        iconName: "group_add"
                        tooltipText: I18n.t("Thêm vào nhóm", "Add to groups")
                        onClicked: groupPicker.open()
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: ThemeManager.borderColor
                }

                ColumnLayout {
                    visible: !root.isEditing
                    Layout.fillWidth: true
                    spacing: 12

                    Text {
                        text: I18n.t("Thông tin cá nhân", "Personal Information")
                        font.family: Theme.fontFamily
                        font.weight: Font.DemiBold
                        font.pixelSize: Theme.fontBody
                        color: ThemeManager.textColor
                    }

                    RowLayout {
                        id: profileLoadingRow
                        visible: ZaloClient.profileLoading
                        Layout.fillWidth: true
                        Layout.topMargin: Theme.dp(6)
                        Layout.bottomMargin: Theme.dp(6)
                        spacing: Theme.dp(8)
                        ZBusyIndicator {
                            width: Theme.dp(18)
                            height: Theme.dp(18)
                            running: profileLoadingRow.visible
                        }
                        Text {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            text: I18n.t("Đang tải thông tin cá nhân…", "Loading profile details…")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            color: ThemeManager.secondaryTextColor
                        }
                    }

                    RowLayout {
                        visible: !ZaloClient.profileLoading
                        Layout.fillWidth: true
                        spacing: 10

                        ZIcon { name: "phone"; size: 16; color: ThemeManager.secondaryTextColor }

                        Text {
                            text: I18n.t("Điện thoại", "Phone")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            color: ThemeManager.secondaryTextColor
                            Layout.preferredWidth: Theme.dp(80)
                        }

                        TextEdit {
                            textFormat: TextEdit.PlainText
                            Layout.fillWidth: true
                            readOnly: true
                            selectByMouse: true
                            text: (ZaloClient.profilePhone || "").length > 0
                                  ? root.formatPhone(ZaloClient.profilePhone)
                                  : I18n.t("Không công khai", "Private")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            color: ThemeManager.textColor
                            selectionColor: Theme.zaloBlueLight
                            wrapMode: TextEdit.Wrap
                        }
                    }

                    RowLayout {
                        visible: !ZaloClient.profileLoading
                        Layout.fillWidth: true
                        spacing: 10

                        ZIcon { name: "user"; size: 16; color: ThemeManager.secondaryTextColor }

                        Text {
                            text: I18n.t("Giới tính", "Gender")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            color: ThemeManager.secondaryTextColor
                            Layout.preferredWidth: Theme.dp(80)
                        }

                        TextEdit {
                            textFormat: TextEdit.PlainText
                            Layout.fillWidth: true
                            readOnly: true
                            selectByMouse: true
                            text: ZaloClient.profileGender === 1
                                  ? I18n.t("Nữ", "Female")
                                  : I18n.t("Nam", "Male")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            color: ThemeManager.textColor
                            selectionColor: Theme.zaloBlueLight
                            wrapMode: TextEdit.Wrap
                        }
                    }

                    RowLayout {
                        visible: !ZaloClient.profileLoading
                        Layout.fillWidth: true
                        spacing: 10

                        ZIcon { name: "cake"; size: 16; color: ThemeManager.secondaryTextColor }

                        Text {
                            text: I18n.t("Ngày sinh", "Birthday")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            color: ThemeManager.secondaryTextColor
                            Layout.preferredWidth: Theme.dp(80)
                        }

                        TextEdit {
                            textFormat: TextEdit.PlainText
                            Layout.fillWidth: true
                            readOnly: true
                            selectByMouse: true
                            text: (ZaloClient.profileDob || "").length > 0
                                  ? ZaloClient.profileDob
                                  : I18n.t("Chưa cập nhật", "Not updated")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            color: ThemeManager.textColor
                            selectionColor: Theme.zaloBlueLight
                            wrapMode: TextEdit.Wrap
                        }
                    }

                    Item { Layout.preferredHeight: Theme.dp(8) }

                    ColumnLayout {
                        visible: ZaloClient.profileIsSelf && ZaloClient.myAvatarHistory.length > 0
                        Layout.fillWidth: true
                        spacing: Theme.dp(8)

                        Text {
                            visible: ZaloClient.myAvatarHistory.length > 0
                            text: I18n.t("Ảnh đại diện trước đây", "Previous avatars")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            color: ThemeManager.secondaryTextColor
                            Layout.topMargin: 4
                        }

                        ListView {
                            visible: ZaloClient.myAvatarHistory.length > 0
                            Layout.fillWidth: true
                            Layout.preferredHeight: Theme.dp(64)
                            orientation: ListView.Horizontal
                            spacing: Theme.dp(8)
                            clip: true
                            model: ZaloClient.myAvatarHistory
                            delegate: Item {
                                id: avatarCell
                                required property var modelData
                                readonly property string photoThumb: JsonField.str(avatarCell.modelData, "thumb")
                                readonly property string photoUrl: JsonField.str(avatarCell.modelData, "url")
                                readonly property string photoIdStr: JsonField.str(avatarCell.modelData, "photoId")
                                width: Theme.dp(60)
                                height: Theme.dp(60)
                                ZRoundedImage {
                                    anchors.fill: parent
                                    radius: Theme.dp(8)
                                    source: avatarCell.photoThumb.length > 0 ? avatarCell.photoThumb : avatarCell.photoUrl
                                }
                                MouseArea {
                                    id: mouseAreaTip6
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: ZaloClient.reuseMyAvatar(avatarCell.photoIdStr)
                                    ZTip {
                                        shown: mouseAreaTip6.containsMouse
                                        text: I18n.t("Dùng lại ảnh này", "Use this avatar again")
                                    }
                                }
                                Rectangle {
                                    anchors.top: parent.top
                                    anchors.right: parent.right
                                    width: Theme.dp(18)
                                    height: Theme.dp(18)
                                    radius: width / 2
                                    color: "#99000000"
                                    ZIcon { anchors.centerIn: parent; name: "close"; size: 10; color: "#FFFFFF" }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            avatarDeleteConfirm.pendingPhotoId = avatarCell.photoIdStr;
                                            avatarDeleteConfirm.open();
                                        }
                                    }
                                }
                            }
                        }
                    }

                    ColumnLayout {
                        visible: !ZaloClient.profileIsSelf
                        Layout.fillWidth: true
                        spacing: 8

                        ColumnLayout {
                            id: mutualGroupsBox
                            objectName: "mutualGroupsBox"
                            visible: ZaloClient.profileRelatedGroups.length > 0 && !ZaloClient.profileIsSelf
                            Layout.fillWidth: true
                            spacing: 6
                            property bool mutualExpanded: false
                            readonly property int totalCount: ZaloClient.profileRelatedGroups.length
                            readonly property int collapsedRows: 3
                            readonly property int expandedRows: 5
                            readonly property int rowHeight: Theme.dp(36)
                            readonly property int rowGap: Theme.dp(4)
                            readonly property var shownGroups: (mutualExpanded || totalCount <= collapsedRows)
                                                               ? ZaloClient.profileRelatedGroups
                                                               : ZaloClient.profileRelatedGroups.slice(0, collapsedRows)
                            onVisibleChanged: if (!visible) mutualExpanded = false
                            Connections {
                                target: ZaloClient
                                function onCurrentProfileChanged(): void {
                                    mutualGroupsBox.mutualExpanded = false;
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    textFormat: Text.PlainText
                                    Layout.fillWidth: true
                                    text: I18n.t("Nhóm chung", "Mutual groups") + " (" + mutualGroupsBox.totalCount + ")"
                                    font.family: Theme.fontFamily
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fontSmall
                                    color: ThemeManager.secondaryTextColor
                                }
                                Text {
                                    textFormat: Text.PlainText
                                    visible: mutualGroupsBox.totalCount > 3
                                    text: mutualGroupsBox.mutualExpanded
                                          ? I18n.t("Thu gọn", "Collapse")
                                          : I18n.t("Xem thêm (+%1)", "Show all (+%1)").arg(mutualGroupsBox.totalCount - 3)
                                    font.family: Theme.fontFamily
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fontSmall
                                    color: Theme.zaloBlue
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: mutualGroupsBox.mutualExpanded = !mutualGroupsBox.mutualExpanded
                                    }
                                }
                            }

                            ListView {
                                id: mutGrpList
                                objectName: "mutualGroupsList"
                                Layout.fillWidth: true
                                readonly property int visibleRows: Math.min(mutualGroupsBox.totalCount,
                                                                            mutualGroupsBox.mutualExpanded ? mutualGroupsBox.expandedRows : mutualGroupsBox.collapsedRows)
                                Layout.preferredHeight: visibleRows > 0
                                                        ? visibleRows * mutualGroupsBox.rowHeight + (visibleRows - 1) * mutualGroupsBox.rowGap
                                                        : 0
                                clip: true
                                spacing: mutualGroupsBox.rowGap
                                boundsBehavior: Flickable.StopAtBounds
                                interactive: mutualGroupsBox.mutualExpanded && mutualGroupsBox.totalCount > 3
                                model: mutualGroupsBox.shownGroups
                                T.ScrollBar.vertical: ZScrollBar {
                                    policy: mutualGroupsBox.mutualExpanded && mutualGroupsBox.totalCount > 3
                                            ? T.ScrollBar.AsNeeded : T.ScrollBar.AlwaysOff
                                }
                                delegate: Rectangle {
                                    id: mutGrpRow
                                    objectName: "mutualGroupRow"
                                    required property var modelData
                                    width: mutGrpList.width - (mutualGroupsBox.mutualExpanded && mutualGroupsBox.totalCount > 3 ? Theme.dp(8) : 0)
                                    height: Theme.dp(36)
                                    radius: Theme.dp(6)
                                    color: mutGrpMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.inputFillColor

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: Theme.dp(10)
                                        anchors.rightMargin: Theme.dp(10)
                                        spacing: Theme.dp(8)
                                        ZAvatar {
                                            size: 24
                                            avatarUrl: JsonField.str(mutGrpRow.modelData, "avatar")
                                            name: JsonField.str(mutGrpRow.modelData, "name")
                                            isGroup: true
                                            memberCount: JsonField.num(mutGrpRow.modelData, "memberCount")
                                            memberAvatars: ZaloClient.groupComposite(JsonField.str(mutGrpRow.modelData, "id"), JsonField.num(mutGrpRow.modelData, "memberCount"))
                                        }
                                        Text {
                                            textFormat: Text.PlainText
                                            Layout.fillWidth: true
                                            text: JsonField.str(mutGrpRow.modelData, "name") || JsonField.str(mutGrpRow.modelData, "id")
                                            elide: Text.ElideRight
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fontSmall
                                            color: ThemeManager.textColor
                                        }
                                    }

                                    MouseArea {
                                        id: mutGrpMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            ZaloClient.closeUserProfile();
                                            ZaloClient.selectConversation(JsonField.str(mutGrpRow.modelData, "id"), JsonField.str(mutGrpRow.modelData, "name"), JsonField.str(mutGrpRow.modelData, "avatar"));
                                        }
                                    }
                                }
                            }
                        }

                        Rectangle {
                            visible: !root.isEditing && !ZaloClient.profileIsSelf
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            Layout.topMargin: Theme.dp(4)
                            color: ThemeManager.dividerColor
                        }

                        RowLayout {
                            id: footerRow
                            visible: !root.isEditing && !ZaloClient.profileIsSelf
                            Layout.fillWidth: true
                            spacing: Theme.dp(6)

                            ProfileFooterButton {
                                objectName: "profileReportAbuse"
                                visible: ZaloClient.isLoggedIn && !ZaloClient.profileIsSelf && !ZaloClient.profileIsOfficial
                                         && ZaloClient.profileUserId !== ZaloClient.myCloudId
                                iconName: "flag"
                                label: I18n.t("Báo cáo", "Report")
                                tooltipText: I18n.t("Báo cáo vi phạm", "Report abuse")
                                onClicked: reportConfirm.open()
                            }

                            ProfileFooterButton {
                                objectName: "profileBlockUser"
                                iconName: ZaloClient.profileIsBlocked ? "check" : "block"
                                iconColor: ZaloClient.profileIsBlocked ? Theme.onlineGreen : ThemeManager.secondaryTextColor
                                textColor: ZaloClient.profileIsBlocked ? Theme.onlineGreen : ThemeManager.textColor
                                label: ZaloClient.profileIsBlocked ? I18n.t("Bỏ chặn", "Unblock") : I18n.t("Chặn", "Block")
                                tooltipText: ZaloClient.profileIsBlocked
                                             ? I18n.t("Bỏ chặn người này", "Unblock user")
                                             : I18n.t("Chặn người này", "Block user")
                                onClicked: {
                                    if (ZaloClient.profileIsBlocked) {
                                        ZaloClient.unblockUser(ZaloClient.profileUserId);
                                    } else {
                                        blockConfirm.open();
                                    }
                                }
                            }

                            ProfileFooterButton {
                                objectName: "profileFeedBlock"
                                visible: ZaloClient.isLoggedIn && ZaloClient.profileIsFriend && !ZaloClient.profileIsSelf
                                         && ZaloClient.profileUserId !== ZaloClient.myCloudId
                                iconName: ZaloClient.profileFeedBlocked ? "check" : "block"
                                iconColor: ZaloClient.profileFeedBlocked ? Theme.onlineGreen : ThemeManager.secondaryTextColor
                                label: ZaloClient.profileFeedBlocked
                                       ? I18n.t("Hiện nhật ký", "Show diary")
                                       : I18n.t("Ẩn nhật ký", "Hide diary")
                                tooltipText: ZaloClient.profileFeedBlocked
                                             ? I18n.t("Cho người này xem lại nhật ký của bạn", "Let this person view your diary again")
                                             : I18n.t("Không cho người này xem nhật ký của bạn", "Stop this person from viewing your diary")
                                onClicked: ZaloClient.setProfileFeedBlocked(!ZaloClient.profileFeedBlocked)
                            }

                            ProfileFooterButton {
                                objectName: "profileRemoveFriend"
                                visible: !ZaloClient.profileIsSelf && ZaloClient.profileIsFriend
                                iconName: "group_remove"
                                iconColor: Theme.badgeRed
                                textColor: Theme.badgeRed
                                hoverBg: ThemeManager.errorBackgroundColor
                                label: I18n.t("Xóa bạn", "Unfriend")
                                tooltipText: I18n.t("Xóa khỏi danh sách bạn bè", "Remove friend")
                                onClicked: unfriendConfirm.open()
                            }
                        }
                    }
                }

                ColumnLayout {
                    visible: root.isEditing
                    Layout.fillWidth: true
                    spacing: 10

                    Text {
                        text: I18n.t("Chỉnh sửa thông tin tài khoản", "Edit Profile")
                        font.family: Theme.fontFamily
                        font.weight: Font.DemiBold
                        font.pixelSize: Theme.fontBody
                        color: ThemeManager.textColor
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Text {
                            textFormat: Text.PlainText
                            text: I18n.t("Tên hiển thị", "Display name")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            color: ThemeManager.secondaryTextColor
                        }
                        ZTextField {
                            id: nameEdit
                            Layout.fillWidth: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Text {
                            text: I18n.t("Giới tính", "Gender")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            color: ThemeManager.secondaryTextColor
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: Theme.dp(34)
                                radius: Theme.radiusSmall
                                color: root.editGender === 0 ? Theme.zaloBlueLight : ThemeManager.inputFillColor
                                border.color: root.editGender === 0 ? Theme.zaloBlue : ThemeManager.controlBorderColor
                                border.width: 1

                                Text {
                                    anchors.centerIn: parent
                                    text: I18n.t("Nam", "Male")
                                    font.family: Theme.fontFamily
                                    font.weight: (root.editGender === 0) ? Font.DemiBold : Font.Normal
                                    font.pixelSize: Theme.fontBody
                                    color: root.editGender === 0 ? Theme.zaloBlueTonalText : ThemeManager.textColor
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.editGender = 0
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: Theme.dp(34)
                                radius: Theme.radiusSmall
                                color: root.editGender === 1 ? Theme.zaloBlueLight : ThemeManager.inputFillColor
                                border.color: root.editGender === 1 ? Theme.zaloBlue : ThemeManager.controlBorderColor
                                border.width: 1

                                Text {
                                    anchors.centerIn: parent
                                    text: I18n.t("Nữ", "Female")
                                    font.family: Theme.fontFamily
                                    font.weight: (root.editGender === 1) ? Font.DemiBold : Font.Normal
                                    font.pixelSize: Theme.fontBody
                                    color: root.editGender === 1 ? Theme.zaloBlueTonalText : ThemeManager.textColor
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.editGender = 1
                                }
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Text {
                            text: I18n.t("Ngày sinh (dd/MM/yyyy)", "Birthday (dd/MM/yyyy)")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            color: ThemeManager.secondaryTextColor
                        }
                        ZTextField {
                            id: dobEdit
                            Layout.fillWidth: true
                            placeholderText: "dd/MM/yyyy"
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Text {
                            text: I18n.t("Tiểu sử / Giới thiệu", "Bio / Status")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            color: ThemeManager.secondaryTextColor
                        }
                        ZTextField {
                            id: bioEdit
                            Layout.fillWidth: true
                            placeholderText: I18n.t("Nhập trạng thái hoặc câu nói yêu thích…", "Enter bio or status…")
                        }
                    }

                    Item { Layout.preferredHeight: 6 }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        ZButton {
                            Layout.fillWidth: true
                            variant: "secondary"
                            text: I18n.t("Hủy", "Cancel")
                            onClicked: root.isEditing = false
                        }

                        ZButton {
                            Layout.fillWidth: true
                            variant: "primary"
                            enabled: !root.profileSaving
                            text: root.profileSaving ? I18n.t("Đang lưu...", "Saving...") : I18n.t("Lưu thay đổi", "Save")
                            onClicked: {
                                root.profileSaving = true;
                                ZaloClient.updateMyProfile(nameEdit.text, root.editGender, dobEdit.text, bioEdit.text);
                            }
                        }
                    }
                }
            }
        }
    }

    ZPopup {
        id: myQrPopup
        objectName: "myQrPopup"
        parent: root
        anchors.centerIn: parent
        width: Math.min(root.width - 32, Theme.dp(360))
        modal: true
        padding: Theme.dp(20)
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
        onOpened: ZaloClient.loadMyQr()

        background: Rectangle {
            radius: Theme.dp(16)
            color: ThemeManager.surfaceColor
            border.color: ThemeManager.borderColor
            border.width: 1
        }

        contentItem: ColumnLayout {
            spacing: Theme.dp(12)

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(8)

                Text {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    text: I18n.t("Mã QR của tôi", "My QR code")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSubtitle
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }

                ZIconButton {
                    objectName: "myQrCloseButton"
                    iconName: "close"
                    iconSize: 18
                    tooltip: I18n.t("Đóng", "Close")
                    onClicked: myQrPopup.close()
                }
            }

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

            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: I18n.t("Bạn bè có thể tìm và kết nối với bạn khi quét mã QR này. Chia sẻ để có nhiều bạn hơn.",
                             "Friends can find and connect with you by scanning this QR code. Share it to get more friends.")
                font.family: Theme.fontFamily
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
                        ZaloClient.closeUserProfile();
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
    }

    ZPopup {
        id: groupPicker
        parent: root
        anchors.centerIn: parent
        width: Math.min(root.width - 32, 380)
        height: Math.min(root.height - 40, 520)
        modal: true
        padding: 16
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
        property list<var> groups: []
        property int groupCount: 0
        property var picked: ({})
        property int pickedCount: 0
        function matchingGroups(query: string): var {
            const q = TextUtils.lower(TextUtils.trimmed(query));
            if (q === "") return groupPicker.groups;
            const all = groupPicker.groups;
            const count = all.length;
            const matches = [];
            let n = 0;
            for (let i = 0; i < count; ++i) {
                const name = JsonField.str(all[i], "name");
                if (TextUtils.lower(name).indexOf(q) >= 0) {
                    matches[n] = all[i];
                    n++;
                }
            }
            return matches;
        }
        onAboutToShow: {
            groups = ZaloClient.groupsForInvite(ZaloClient.profileUserId);
            groupCount = groups.length;
            picked = ({});
            pickedCount = 0;
            groupSearch.text = "";
        }
        background: Rectangle {
            color: ThemeManager.surfaceColor
            radius: 12
            border.color: ThemeManager.borderColor
        }
        contentItem: ColumnLayout {
            spacing: 10
            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                text: I18n.t("Thêm %1 vào nhóm", "Add %1 to groups").arg(ZaloClient.profileDisplayName)
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSubtitle
                font.weight: Font.DemiBold
                color: ThemeManager.textColor
            }
            ZTextField {
                id: groupSearch
                objectName: "groupPickerSearch"
                Layout.fillWidth: true
                placeholderText: I18n.t("Tìm nhóm", "Search groups")
                rightPadding: groupSearchClear.visible ? groupSearchClear.width + 8 : 10
                Keys.onEscapePressed: event => {
                    if (groupSearch.text.length > 0) {
                        groupSearch.text = "";
                        event.accepted = true;
                    } else {
                        event.accepted = false;
                    }
                }
                ZIconButton {
                    id: groupSearchClear
                    objectName: "groupPickerSearchClear"
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.dp(4)
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.dp(28)
                    height: Theme.dp(28)
                    visible: groupSearch.text.length > 0
                    iconName: "close"
                    iconSize: 12
                    tooltip: I18n.t("Xóa tìm kiếm", "Clear search")
                    onClicked: {
                        groupSearch.text = "";
                        groupSearch.forceActiveFocus();
                    }
                }
            }
            ListView {
                id: groupList
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 2
                model: groupPicker.matchingGroups(groupSearch.text)
                delegate: Rectangle {
                    id: groupRow
                    required property var modelData
                    readonly property string groupId: JsonField.str(groupRow.modelData, "id")
                    readonly property string groupName: JsonField.str(groupRow.modelData, "name")
                    readonly property string groupAvatar: JsonField.str(groupRow.modelData, "avatar")
                    readonly property bool groupIsMember: JsonField.flag(groupRow.modelData, "isMember")
                    readonly property bool chosen: JsonField.flag(groupPicker.picked, groupRow.groupId)
                    width: groupList.width
                    height: Theme.dp(44)
                    radius: Theme.dp(6)
                    color: groupRowMouse.containsMouse && !groupRow.groupIsMember ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    opacity: groupRow.groupIsMember ? 0.6 : 1.0
                    function flip(): void {
                        if (groupRow.groupIsMember) return;
                        const current = groupPicker.picked;
                        const groupKey = groupRow.groupId;
                        const next = TextUtils.toggledKey(current, groupKey);
                        groupPicker.picked = next;
                        groupPicker.pickedCount = TextUtils.keyCount(next);
                    }
                    MouseArea {
                        id: groupRowMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: groupRow.groupIsMember ? Qt.ArrowCursor : Qt.PointingHandCursor
                        onClicked: groupRow.flip()
                    }
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 6
                        anchors.rightMargin: 6
                        spacing: 10
                        ZCheckBox {
                            round: true
                            enabled: !groupRow.groupIsMember
                            checked: groupRow.groupIsMember || groupRow.chosen
                            onToggled: groupRow.flip()
                        }
                        ZAvatar {
                            size: 32
                            avatarUrl: groupRow.groupAvatar
                            name: groupRow.groupName
                            isGroup: true
                            memberCount: JsonField.num(groupRow.modelData, "memberCount")
                            memberAvatars: ZaloClient.groupComposite(groupRow.groupId, JsonField.num(groupRow.modelData, "memberCount"))
                            showStatusDot: false
                        }
                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: groupRow.groupName
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            color: ThemeManager.textColor
                        }
                        Text {
                            visible: groupRow.groupIsMember
                            text: I18n.t("Đã tham gia", "Member")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontCaption
                            color: ThemeManager.secondaryTextColor
                        }
                    }
                }
                ZEmptyState {
                    anchors.centerIn: parent
                    width: parent.width - Theme.dp(24)
                    visible: groupList.count === 0
                    iconName: groupPicker.groupCount === 0 ? "group_add" : "search"
                    title: groupPicker.groupCount === 0 ? I18n.t("Chưa có nhóm nào", "No groups yet")
                                                            : I18n.t("Không tìm thấy nhóm", "No matching groups")
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }
                ZButton {
                    variant: "secondary"
                    text: I18n.t("Hủy", "Cancel")
                    onClicked: groupPicker.close()
                }
                ZButton {
                    enabled: groupPicker.pickedCount > 0
                    text: groupPicker.pickedCount > 0 ? I18n.t("Thêm (%1)", "Add (%1)").arg(groupPicker.pickedCount)
                                                      : I18n.t("Thêm", "Add")
                    onClicked: {
                        ZaloClient.groupAdmin.inviteToGroups(ZaloClient.profileUserId, TextUtils.keysOf(groupPicker.picked));
                        groupPicker.close();
                    }
                }
            }
        }
    }
}
