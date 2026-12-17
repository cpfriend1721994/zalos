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
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Người này sẽ bị xóa khỏi danh sách bạn bè của bạn. Bạn có thể gửi lời mời lại sau.", "This person will be removed from your friends. You can send a new request later.")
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
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Người này sẽ không gửi được tin nhắn hay gọi cho bạn. Bạn có thể bỏ chặn bất cứ lúc nào.", "This person will not be able to message or call you. You can unblock them at any time.")
        }
    }
    ZConfirmDialog {
        id: reportConfirm
        maxWidth: Theme.dp(360)
        danger: true
        title: I18n.t("Báo cáo người này?", "Report this person?")
        okText: I18n.t("Báo cáo", "Report")
        onAccepted: ZaloClient.reportAbuse(ZaloClient.profileUserId, false, 0, "")
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Báo cáo sẽ được gửi tới Zalo để xem xét. Bạn có thể chặn người này ngay bây giờ.", "The report will be sent to Zalo for review. You can block this person right away.")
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
    property bool myQrSharePending: false
    Connections {
        target: ZaloClient.myQr
        function onChanged(): void {
            if (!root.myQrSharePending || ZaloClient.myQr.imageUrl === "") return;
            root.myQrSharePending = false;
            if (ZaloClient.shareMyQr()) ZaloClient.closeUserProfile();
        }
    }
    property bool friendRequestPending: false
    readonly property color profileNameInk: ThemeManager.textColor
    readonly property bool nameOnCover: ZaloClient.profileCover !== ""
    function linearChannel(c: real): real {
        return c <= 0.03928 ? c / 12.92 : Math.pow((c + 0.055) / 1.055, 2.4);
    }
    function coverHaloFor(ink: color): color {
        const lum = 0.2126 * root.linearChannel(ink.r)
                  + 0.7152 * root.linearChannel(ink.g)
                  + 0.0722 * root.linearChannel(ink.b);
        return lum > 0.3 ? Qt.rgba(0, 0, 0, 115 / 255) : Qt.rgba(1, 1, 1, 140 / 255);
    }
    readonly property color profileNameHalo: root.coverHaloFor(root.profileNameInk)

    Connections {
        target: ZaloClient
        function onFriendRequestFinished(ok: bool, message: string): void {
            if (!root.friendRequestPending)
                return;
            root.friendRequestPending = false;
            ZaloClient.showNotice(message);
        }
    }

    readonly property AvatarHistoryModel avatarHistoryModel: AvatarHistoryModel {
        rows: ZaloClient.myAvatarHistory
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
            editGender = ZaloClient.profileGender;
            if (nameEdit) nameEdit.text = ZaloClient.profileDisplayName;
            if (dobEdit) dobEdit.text = ZaloClient.profileDob;
            if (bioEdit) bioEdit.text = ZaloClient.profileBio;
            if (ZaloClient.profileIsSelf) ZaloClient.loadMyAvatarHistory();
        }
    }

    Connections {
        target: ZaloClient
        function onCurrentProfileChanged(): void {
            if (!root.isEditing) {
                root.editGender = ZaloClient.profileGender;
                if (nameEdit) nameEdit.text = ZaloClient.profileDisplayName;
                if (dobEdit) dobEdit.text = ZaloClient.profileDob;
                if (bioEdit) bioEdit.text = ZaloClient.profileBio;
            }
        }
    }

    ZModalScrim {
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
            shown: iconBtnMouse.containsMouse && iconBtn.tooltipText !== ""
            openDelay: 400
            text: iconBtn.tooltipText
        }

        ZTip {
            shown: iconBtnMouse.containsMouse && iconBtn.tooltipText !== ""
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
        Accessible.name: footerBtn.tooltipText !== "" ? footerBtn.tooltipText : footerBtn.label
        Accessible.onPressAction: footerBtn.clicked()

        Row {
            id: buttonRow
            anchors.centerIn: parent
            spacing: Theme.dp(5)
            ZIcon {
                anchors.verticalCenter: buttonRow.verticalCenter
                name: footerBtn.iconName
                size: 14
                color: footerBtn.iconColor
            }
            ZText {
                id: footerLabel
                anchors.verticalCenter: buttonRow.verticalCenter
                width: Math.min(implicitWidth, footerBtn.width - Theme.dp(14) - Theme.dp(5) - Theme.dp(16))
                elide: Text.ElideRight
                text: footerBtn.label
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
            shown: footerBtnMouse.containsMouse && footerBtn.tooltipText !== ""
            openDelay: 400
            text: footerBtn.tooltipText
        }
    }

    Rectangle {
        id: card
        anchors.centerIn: parent
        width: Math.max(0, Math.min(root.width - Theme.dp(32), Math.max(Theme.dp(396), footerRow.implicitWidth + 48)))
        height: Math.max(0, Math.min(root.height - Theme.dp(40),
                avatarBorder.y + avatarBorder.height + bodyScroll.anchors.topMargin + bodyColumn.implicitHeight + bodyScroll.anchors.bottomMargin))
        Behavior on height { NumberAnimation { duration: 200; easing.type: Easing.OutQuad } }
        radius: Theme.radiusLarge
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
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
                const row = ZaloClient.profileIsSelf ? selfActionRow : otherActionRow;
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
                target: ZaloClient
                function onCurrentProfileChanged(): void { coverBackdrop.refreshActionsBottom(); }
            }

            Rectangle {
                anchors.fill: coverBackdrop
                visible: ZaloClient.profileCover === ""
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
                visible: ZaloClient.profileCover !== ""
                source: ZaloClient.profileCover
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
                enabled: ZaloClient.profileCover !== ""
                hoverEnabled: true
                cursorShape: ZaloClient.profileCover !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: {
                    if (ZaloClient.profileCover !== "") {
                        root.showProfileImage(ZaloClient.profileCover, ZaloClient.profileDisplayName);
                    }
                }
                ZTip {
                    shown: mouseAreaTip1.containsMouse && ZaloClient.profileCover !== ""
                    openDelay: 600
                    text: I18n.t("Xem ảnh bìa", "View cover photo")
                }
            }

            Rectangle {
                anchors.top: coverArea.top
                anchors.right: coverArea.right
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
                avatarUrl: ZaloClient.profileAvatar
                name: ZaloClient.profileDisplayName
                isVerified: ZaloClient.profileIsOfficial || ZaloClient.profileUserId === ZaloClient.myCloudId
                showStatusDot: !ZaloClient.profileIsSelf && !ZaloClient.profileIsOfficial && ZaloClient.profileUserId !== ZaloClient.myCloudId
                isOnline: ZaloClient.profileUserId !== "" && ZaloClient.profileIsOnline
            }

            MouseArea {
                id: mouseAreaTip3
                anchors.fill: parent
                enabled: ZaloClient.profileAvatar !== ""
                hoverEnabled: true
                cursorShape: ZaloClient.profileAvatar !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: {
                    if (ZaloClient.profileAvatar !== "") {
                        root.showProfileImage(ZaloClient.profileFullAvatar !== "" ? ZaloClient.profileFullAvatar : ZaloClient.profileAvatar, ZaloClient.profileDisplayName);
                    }
                }
                ZTip {
                    shown: mouseAreaTip3.containsMouse && ZaloClient.profileAvatar !== ""
                    openDelay: 600
                    text: I18n.t("Xem ảnh đại diện", "View avatar")
                }
            }

            Rectangle {
                visible: ZaloClient.profileIsSelf
                anchors.right: avatarBorder.right
                anchors.bottom: avatarBorder.bottom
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
                            textFormat: TextEdit.PlainText
                            Layout.fillWidth: true
                            readOnly: true
                            selectByMouse: true
                            text: ZaloClient.profileDisplayName !== ""
                                  ? ZaloClient.profileDisplayName
                                  : I18n.t("Người dùng Zalo", "Zalo User")
                            font.family: Theme.fontFamily
                            font.weight: Font.DemiBold
                            font.pixelSize: Theme.fontTitleLarge
                            color: root.nameOnCover ? Theme.clearColor : root.profileNameInk
                            selectionColor: ThemeManager.accentColor
                            selectedTextColor: ThemeManager.selectionTextColor
                            wrapMode: TextEdit.Wrap

                            Item {
                                id: nameHalo
                                readonly property real haloStep: Math.PI / 6
                                anchors.fill: profileNameField
                                z: -1
                                visible: root.nameOnCover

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
                                        opacity: 0.42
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

                        Rectangle {
                            Layout.preferredHeight: 22
                            Layout.preferredWidth: badgeTxt.implicitWidth + 12
                            radius: 11
                            color: ZaloClient.profileIsSelf || !ZaloClient.profileIsInactive
                                   ? Theme.zaloBlueLight
                                   : ThemeManager.hoverColor

                            ZText {
                                id: badgeTxt
                                anchors.centerIn: parent
                                text: ZaloClient.profileIsSelf
                                      ? I18n.t("Bạn", "You")
                                      : ZaloClient.profileIsInactive ? I18n.t("Tài khoản đã ngừng hoạt động", "Account no longer active")
                                      : (ZaloClient.profileIsOfficial ? I18n.t("Tài khoản chính thức", "Official account")
                                         : (ZaloClient.profileIsFriend ? I18n.t("Bạn bè", "Friend") : I18n.t("Người lạ", "Stranger")))
                                font.pixelSize: Theme.fontCaption
                                font.weight: Font.DemiBold
                                color: ZaloClient.profileIsSelf || !ZaloClient.profileIsInactive
                                       ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
                            }
                        }
                    }

                    Rectangle {
                        id: statusCard
                        property bool editingStatus: false
                        readonly property bool hasStatus: ZaloClient.profileBio !== ""
                        visible: !root.isEditing && (ZaloClient.profileIsSelf || statusCard.hasStatus)
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        implicitHeight: statusRow.implicitHeight + 16
                        radius: 8
                        color: statusCard.editingStatus ? ThemeManager.surfaceAlpha90Color : ThemeManager.surfaceAlpha55Color
                        border.width: 1
                        border.color: ThemeManager.textAlpha10Color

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
                            function onCurrentProfileChanged(): void { statusCard.editingStatus = false; }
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
                                onLinkActivated: function(link: string): void { ZaloClient.openLink(link); }
                                HoverHandler { cursorShape: profileBioText.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.IBeamCursor }
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontBody
                                font.italic: !statusCard.hasStatus
                                color: statusCard.hasStatus ? ThemeManager.textColor : ThemeManager.placeholderColor
                                selectionColor: ThemeManager.accentColor
                                selectedTextColor: ThemeManager.selectionTextColor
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
                                color: statusEditMouse.containsMouse ? ThemeManager.surfaceAlpha95Color : ThemeManager.surfaceAlpha60Color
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
                    id: selfActionRow
                    visible: !root.isEditing && ZaloClient.profileIsSelf
                    Layout.fillWidth: true
                    spacing: Theme.dp(6)

                    ZButton {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.dp(36)
                        variant: "primary"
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
                        tooltipText: I18n.t("Xem mã QR của tôi", "View my QR code")
                        onClicked: myQrPopup.open()
                    }

                    ProfileIconButton {
                        objectName: "myQrShareButton"
                        iconName: "qr_share"
                        tooltipText: I18n.t("Chia sẻ mã QR của tôi", "Share my QR code")
                        onClicked: {
                            if (ZaloClient.myQr.imageUrl !== "") {
                                if (ZaloClient.shareMyQr()) ZaloClient.closeUserProfile();
                            } else {
                                root.myQrSharePending = true;
                                ZaloClient.loadMyQr();
                            }
                        }
                    }

                    ProfileIconButton {
                        objectName: "profileSelfShareContact"
                        visible: ZaloClient.isLoggedIn && ZaloClient.profileUserId !== ""
                        iconName: "contact_card"
                        tooltipText: I18n.t("Chia sẻ danh thiếp của tôi", "Share my contact card")
                        onClicked: {
                            const uid = ZaloClient.profileUserId;
                            const name = ZaloClient.profileDisplayName;
                            ZaloClient.closeUserProfile();
                            ZaloClient.openShareCard(uid, name);
                        }
                    }

                    ProfileIconButton {
                        objectName: "profileSelfBankAccounts"
                        visible: ZaloClient.isLoggedIn
                        iconName: "bank"
                        tooltipText: I18n.t("Tài khoản ngân hàng", "Bank accounts")
                        onClicked: {
                            ZaloClient.closeUserProfile();
                            ZaloClient.ui.openBankAccounts("");
                        }
                    }
                }

                RowLayout {
                    id: otherActionRow
                    visible: !root.isEditing && !ZaloClient.profileIsSelf
                    Layout.fillWidth: true
                    spacing: Theme.dp(6)

                    ZButton {
                        objectName: "profileAddFriend"
                        visible: ZaloClient.isLoggedIn && ZaloClient.profileUserId !== "" && !ZaloClient.profileIsSelf
                                 && !ZaloClient.profileIsFriend && !ZaloClient.profileIsOfficial
                                 && ZaloClient.profileUserId !== ZaloClient.myCloudId
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.dp(36)
                        variant: ZaloClient.profileFriendRequestState === 1 ? "tonal" : "primary"
                        iconName: ZaloClient.profileFriendRequestState === 0 ? "user_add" : "user_check"
                        enabled: !root.friendRequestPending
                        text: ZaloClient.profileFriendRequestState === 2
                              ? I18n.t("Đồng ý kết bạn", "Accept request")
                              : ZaloClient.profileFriendRequestState === 1
                                ? I18n.t("Thu hồi lời mời", "Cancel request")
                                : I18n.t("Kết bạn", "Add friend")
                        onClicked: {
                            const uid = ZaloClient.profileUserId;
                            if (ZaloClient.profileFriendRequestState === 2) {
                                ZaloClient.acceptFriendRequest(uid);
                            } else if (ZaloClient.profileFriendRequestState === 1) {
                                ZaloClient.cancelSentFriendRequest(uid);
                            } else {
                                root.friendRequestPending = true;
                                ZaloClient.sendFriendRequest(uid,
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
                        visible: ZaloClient.isLoggedIn && ZaloClient.profileUserId !== ""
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
                        iconName: "add_to_group"
                        tooltipText: I18n.t("Thêm vào nhóm", "Add to groups")
                        onClicked: groupPicker.openFor(ZaloClient.profileUserId, ZaloClient.profileDisplayName)
                    }
                }

                ColumnLayout {
                    visible: !root.isEditing
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.dp(20)
                    spacing: 12

                    ZText {
                        text: I18n.t("Thông tin cá nhân", "Personal Information")
                        font.weight: Font.DemiBold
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
                        ZText {
                            Layout.fillWidth: true
                            text: I18n.t("Đang tải thông tin cá nhân…", "Loading profile details…")
                            color: ThemeManager.secondaryTextColor
                        }
                    }

                    RowLayout {
                        objectName: "profileZaloNameRow"
                        visible: !ZaloClient.profileLoading && ZaloClient.profileZaloName !== ""
                                 && ZaloClient.profileZaloName !== ZaloClient.profileDisplayName
                        Layout.fillWidth: true
                        spacing: 10

                        ZIcon { name: "contact_card"; size: 16; color: ThemeManager.secondaryTextColor }

                        ZText {
                            text: I18n.t("Tên Zalo", "Zalo name")
                            color: ThemeManager.secondaryTextColor
                            Layout.preferredWidth: Theme.dp(80)
                        }

                        TextEdit {
                            textFormat: TextEdit.PlainText
                            Layout.fillWidth: true
                            readOnly: true
                            selectByMouse: true
                            text: ZaloClient.profileZaloName
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            color: ThemeManager.textColor
                            selectionColor: ThemeManager.accentColor
                            selectedTextColor: ThemeManager.selectionTextColor
                            wrapMode: TextEdit.Wrap
                        }
                    }

                    RowLayout {
                        visible: !ZaloClient.profileLoading
                        Layout.fillWidth: true
                        spacing: 10

                        ZIcon { name: "phone"; size: 16; color: ThemeManager.secondaryTextColor }

                        ZText {
                            text: I18n.t("Điện thoại", "Phone")
                            color: ThemeManager.secondaryTextColor
                            Layout.preferredWidth: Theme.dp(80)
                        }

                        TextEdit {
                            textFormat: TextEdit.PlainText
                            Layout.fillWidth: true
                            readOnly: true
                            selectByMouse: true
                            text: ZaloClient.profilePhone !== ""
                                  ? ZaloClient.social.formatPhone(ZaloClient.profilePhone)
                                  : I18n.t("Không công khai", "Private")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            color: ThemeManager.textColor
                            selectionColor: ThemeManager.accentColor
                            selectedTextColor: ThemeManager.selectionTextColor
                            wrapMode: TextEdit.Wrap
                        }

                        Item {
                            visible: ZaloClient.profilePhone !== ""
                            Layout.preferredWidth: Theme.dp(24)
                            Layout.preferredHeight: Theme.dp(24)

                            ZIcon {
                                anchors.centerIn: parent
                                name: "copy"
                                size: 14
                                color: ThemeManager.secondaryTextColor
                            }

                            MouseArea {
                                id: profilePhoneCopyMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    ZaloClient.copyText(ZaloClient.profilePhone);
                                    ZaloClient.showNotice(I18n.t("Đã sao chép số điện thoại", "Phone number copied"));
                                }
                            }

                            ZTip {
                                shown: profilePhoneCopyMouse.containsMouse
                                openDelay: 400
                                text: I18n.t("Sao chép số điện thoại", "Copy phone number")
                            }
                        }
                    }

                    RowLayout {
                        visible: !ZaloClient.profileLoading
                        Layout.fillWidth: true
                        spacing: 10

                        ZIcon { name: "user"; size: 16; color: ThemeManager.secondaryTextColor }

                        ZText {
                            text: I18n.t("Giới tính", "Gender")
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
                            selectionColor: ThemeManager.accentColor
                            selectedTextColor: ThemeManager.selectionTextColor
                            wrapMode: TextEdit.Wrap
                        }
                    }

                    RowLayout {
                        visible: !ZaloClient.profileLoading
                        Layout.fillWidth: true
                        spacing: 10

                        ZIcon { name: "cake"; size: 16; color: ThemeManager.secondaryTextColor }

                        ZText {
                            text: I18n.t("Ngày sinh", "Birthday")
                            color: ThemeManager.secondaryTextColor
                            Layout.preferredWidth: Theme.dp(80)
                        }

                        TextEdit {
                            textFormat: TextEdit.PlainText
                            Layout.fillWidth: true
                            readOnly: true
                            selectByMouse: true
                            text: ZaloClient.profileDob !== ""
                                  ? ZaloClient.profileDob
                                  : I18n.t("Chưa cập nhật", "Not updated")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            color: ThemeManager.textColor
                            selectionColor: ThemeManager.accentColor
                            selectedTextColor: ThemeManager.selectionTextColor
                            wrapMode: TextEdit.Wrap
                        }
                    }

                    Item { Layout.preferredHeight: Theme.dp(8) }

                    ColumnLayout {
                        visible: ZaloClient.profileIsSelf && root.avatarHistoryModel.count > 0
                        Layout.fillWidth: true
                        spacing: Theme.dp(8)

                        ZText {
                            visible: root.avatarHistoryModel.count > 0
                            text: I18n.t("Ảnh đại diện trước đây", "Previous avatars")
                            font.pixelSize: Theme.fontSmall
                            color: ThemeManager.secondaryTextColor
                            Layout.topMargin: 4
                        }

                        ListView {
                            visible: root.avatarHistoryModel.count > 0
                            Layout.fillWidth: true
                            Layout.preferredHeight: Theme.dp(64)
                            orientation: ListView.Horizontal
                            spacing: Theme.dp(8)
                            clip: true
                            model: root.avatarHistoryModel
                            delegate: Item {
                                id: avatarCell
                                required property string thumb
                                required property string url
                                required property string photoId
                                width: Theme.dp(60)
                                height: Theme.dp(60)
                                ZRoundedImage {
                                    anchors.fill: parent
                                    radius: Theme.dp(8)
                                    source: avatarCell.thumb !== "" ? avatarCell.thumb : avatarCell.url
                                }
                                MouseArea {
                                    id: mouseAreaTip6
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: ZaloClient.reuseMyAvatar(avatarCell.photoId)
                                    ZTip {
                                        shown: mouseAreaTip6.containsMouse
                                        text: I18n.t("Dùng lại ảnh này", "Use this avatar again")
                                    }
                                }
                                Rectangle {
                                    anchors.top: avatarCell.top
                                    anchors.right: avatarCell.right
                                    width: Theme.dp(18)
                                    height: Theme.dp(18)
                                    radius: width / 2
                                    color: "#99000000"
                                    ZIcon { anchors.centerIn: parent; name: "close"; size: 10; color: "#FFFFFF" }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            avatarDeleteConfirm.pendingPhotoId = avatarCell.photoId;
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
                            visible: mutualGroupsBox.groupModel.count > 0 && !ZaloClient.profileIsSelf
                            Layout.fillWidth: true
                            spacing: 6
                            property bool mutualExpanded: false
                            readonly property int totalCount: mutualGroupsBox.groupModel.count
                            readonly property int collapsedRows: 3
                            readonly property int expandedRows: 5
                            readonly property int rowHeight: Theme.dp(36)
                            readonly property int rowGap: Theme.dp(4)
                            readonly property ProfileGroupModel groupModel: ProfileGroupModel {
                                rows: ZaloClient.profileRelatedGroups
                                maxRows: mutualGroupsBox.mutualExpanded ? 0 : mutualGroupsBox.collapsedRows
                            }
                            onVisibleChanged: if (!visible) mutualExpanded = false
                            Connections {
                                target: ZaloClient
                                function onCurrentProfileChanged(): void {
                                    mutualGroupsBox.mutualExpanded = false;
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                ZText {
                                    Layout.fillWidth: true
                                    text: I18n.t("Nhóm chung", "Mutual groups") + " (" + mutualGroupsBox.totalCount + ")"
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fontSmall
                                    color: ThemeManager.secondaryTextColor
                                }
                                ZText {
                                    visible: mutualGroupsBox.totalCount > 3
                                    text: mutualGroupsBox.mutualExpanded
                                          ? I18n.t("Thu gọn", "Collapse")
                                          : I18n.t("Xem thêm (+%1)", "Show all (+%1)").arg(mutualGroupsBox.totalCount - 3)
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
                                model: mutualGroupsBox.groupModel.limited
                                T.ScrollBar.vertical: ZScrollBar {
                                    policy: mutualGroupsBox.mutualExpanded && mutualGroupsBox.totalCount > 3
                                            ? T.ScrollBar.AsNeeded : T.ScrollBar.AlwaysOff
                                }
                                delegate: Rectangle {
                                    id: mutGrpRow
                                    objectName: "mutualGroupRow"
                                    required property string groupId
                                    required property string groupName
                                    required property string groupAvatar
                                    required property int groupMemberCount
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
                                            avatarUrl: mutGrpRow.groupAvatar
                                            name: mutGrpRow.groupName
                                            isGroup: true
                                            memberCount: mutGrpRow.groupMemberCount
                                            memberAvatars: ZaloClient.groupComposite(mutGrpRow.groupId, mutGrpRow.groupMemberCount)
                                        }
                                        ZText {
                                            Layout.fillWidth: true
                                            text: mutGrpRow.groupName !== "" ? mutGrpRow.groupName : mutGrpRow.groupId
                                            elide: Text.ElideRight
                                            font.pixelSize: Theme.fontSmall
                                        }
                                    }

                                    MouseArea {
                                        id: mutGrpMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            ZaloClient.closeUserProfile();
                                            ZaloClient.selectConversation(mutGrpRow.groupId, mutGrpRow.groupName, mutGrpRow.groupAvatar);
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

                    ZText {
                        text: I18n.t("Chỉnh sửa thông tin tài khoản", "Edit Profile")
                        font.weight: Font.DemiBold
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        ZText {
                            text: I18n.t("Tên hiển thị", "Display name")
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
                        ZText {
                            text: I18n.t("Giới tính", "Gender")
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

                                ZText {
                                    anchors.centerIn: parent
                                    text: I18n.t("Nam", "Male")
                                    font.weight: (root.editGender === 0) ? Font.DemiBold : Font.Normal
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

                                ZText {
                                    anchors.centerIn: parent
                                    text: I18n.t("Nữ", "Female")
                                    font.weight: (root.editGender === 1) ? Font.DemiBold : Font.Normal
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
                        ZText {
                            text: I18n.t("Ngày sinh (dd/MM/yyyy)", "Birthday (dd/MM/yyyy)")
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
                        ZText {
                            text: I18n.t("Tiểu sử / Giới thiệu", "Bio / Status")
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

    AddToGroupsPopup {
        id: groupPicker
    }
}
