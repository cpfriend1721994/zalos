pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: securityTab
    spacing: Theme.dp(14)

    property string currentDeviceServerTime: ""

    ListModel {
        id: otherDevicesModel
        Component.onCompleted: securityTab.syncLinkedDevices()
    }

    function syncLinkedDevices(): void {
        otherDevicesModel.clear();
        let currentTime = "";
        const devices = ZaloClient.linkedDevices;
        for (let i = 0; i < devices.length; ++i) {
            const dev = devices[i];
            if (dev.isCurrent) {
                currentTime = String(dev.timeText || "");
                continue;
            }
            otherDevicesModel.append({
                isCompanion: !!dev.isCompanion,
                platformKind: String(dev.platformKind || "unknown"),
                statusKind: String(dev.statusKind || "active"),
                deviceName: String(dev.deviceName || ""),
                timeText: String(dev.timeText || ""),
                expireText: String(dev.expireText || "")
            });
        }
        securityTab.currentDeviceServerTime = currentTime;
    }

    Connections {
        target: ZaloClient
        function onLinkedDevicesChanged() {
            securityTab.syncLinkedDevices();
        }
    }

    component StatusPill: Rectangle {
        id: pill
        property bool active: false
        property string label: ""
        Layout.preferredWidth: pillText.implicitWidth + Theme.dp(16)
        Layout.preferredHeight: Theme.dp(24)
        radius: Theme.radiusRound
        color: pill.active ? Theme.zaloBlueLight : ThemeManager.hoverColor

        Text {
            id: pillText
            textFormat: Text.PlainText
            anchors.centerIn: parent
            text: pill.label
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            font.weight: Font.DemiBold
            color: pill.active ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
        }
    }

    component SectionBadge: Rectangle {
        id: badge
        property string iconName: "shield"
        property bool accent: false
        Layout.preferredWidth: Theme.dp(36)
        Layout.preferredHeight: Theme.dp(36)
        Layout.alignment: Qt.AlignTop
        radius: Theme.radiusMedium
        color: badge.accent ? Theme.zaloBlueLight : ThemeManager.hoverColor

        ZIcon {
            anchors.centerIn: parent
            name: badge.iconName
            size: 18
            color: badge.accent ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
        }
    }

    SettingsSectionTitle { text: I18n.t("Bảo mật & thiết bị", "Security & devices") }

    Rectangle {
        id: lockCard
        Layout.fillWidth: true
        implicitHeight: lockCol.implicitHeight + Theme.dp(28)
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor
        border.color: ThemeManager.borderColor
        border.width: 1

        property string passcodeAction: ""
        property string feedback: ""
        property bool feedbackOk: false
        readonly property string lockShortcut: ZaloClient.shortcuts.primaryText("app.lock") || "Ctrl+L"

        function resetInputs(): void {
            currentPasscode.text = "";
            newPasscode.text = "";
            confirmPasscode.text = "";
        }

        ColumnLayout {
            id: lockCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: Theme.dp(14)
            spacing: Theme.dp(12)

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(12)

                SectionBadge {
                    iconName: "lock"
                    accent: ZaloClient.appLock.hasPasscode
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.dp(3)

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.dp(8)

                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: I18n.t("Khóa ứng dụng bằng mã", "App passcode lock")
                            font.family: Theme.fontFamily
                            font.weight: Font.DemiBold
                            font.pixelSize: Theme.fontBody
                            color: ThemeManager.textColor
                        }

                        StatusPill {
                            active: ZaloClient.appLock.hasPasscode
                            label: ZaloClient.appLock.hasPasscode
                                   ? I18n.t("Đang bật", "Enabled")
                                   : I18n.t("Chưa bật", "Off")
                        }
                    }

                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: I18n.t("Tự khóa cửa sổ lúc mở, khi nhấn %1 hoặc lúc không dùng; ẩn nội dung thông báo khi đang khóa.",
                                     "Locks the window on launch, on %1, or when idle; hides notification content while locked.")
                              .arg(lockCard.lockShortcut)
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                visible: ZaloClient.appLock.hasPasscode && lockCard.passcodeAction === ""
                spacing: Theme.dp(8)

                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: I18n.t("Tự khóa khi không dùng", "Auto-lock when idle")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    color: ThemeManager.textColor
                }

                ZComboBox {
                    id: autoLockBox
                    readonly property list<int> minutes: [0, 1, 5, 15, 60]
                    readonly property list<var> labels: [
                        I18n.t("Tắt", "Off"),
                        I18n.t("1 phút", "1 minute"),
                        I18n.t("5 phút", "5 minutes"),
                        I18n.t("15 phút", "15 minutes"),
                        I18n.t("1 giờ", "1 hour")
                    ]
                    model: labels
                    currentIndex: Math.max(0, minutes.indexOf(ZaloClient.appLock.autoLockMinutes))
                    onActivated: (index) => ZaloClient.appLock.autoLockMinutes = autoLockBox.minutes[index]
                }
            }

            Flow {
                Layout.fillWidth: true
                visible: lockCard.passcodeAction === ""
                spacing: Theme.dp(8)

                ZButton {
                    visible: !ZaloClient.appLock.hasPasscode
                    variant: "primary"
                    iconName: "lock"
                    text: I18n.t("Đặt mã khóa", "Set passcode")
                    onClicked: {
                        lockCard.feedback = "";
                        lockCard.passcodeAction = "set";
                    }
                }

                ZButton {
                    visible: ZaloClient.appLock.hasPasscode
                    variant: "tonal"
                    iconName: "lock"
                    text: I18n.t("Khóa ngay", "Lock now")
                    onClicked: {
                        ZaloClient.ui.closeSettings();
                        ZaloClient.appLock.lock();
                    }
                }

                ZButton {
                    visible: ZaloClient.appLock.hasPasscode
                    variant: "secondary"
                    text: I18n.t("Đổi mã", "Change passcode")
                    onClicked: {
                        lockCard.feedback = "";
                        lockCard.passcodeAction = "change";
                    }
                }

                ZButton {
                    visible: ZaloClient.appLock.hasPasscode
                    variant: "danger"
                    text: I18n.t("Xóa mã", "Remove passcode")
                    onClicked: {
                        lockCard.feedback = "";
                        lockCard.passcodeAction = "remove";
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                visible: lockCard.passcodeAction !== ""
                spacing: Theme.dp(8)

                ZTextField {
                    id: currentPasscode
                    Layout.fillWidth: true
                    visible: lockCard.passcodeAction === "change" || lockCard.passcodeAction === "remove"
                    echoMode: TextInput.Password
                    placeholderText: I18n.t("Mã hiện tại", "Current passcode")
                }

                ZTextField {
                    id: newPasscode
                    Layout.fillWidth: true
                    visible: lockCard.passcodeAction === "set" || lockCard.passcodeAction === "change"
                    echoMode: TextInput.Password
                    placeholderText: I18n.t("Mã mới", "New passcode")
                }

                ZTextField {
                    id: confirmPasscode
                    objectName: "confirmPasscodeInput"
                    Layout.fillWidth: true
                    visible: (lockCard.passcodeAction === "set" || lockCard.passcodeAction === "change") && newPasscode.text.length > 0
                    echoMode: TextInput.Password
                    placeholderText: I18n.t("Nhập lại mã mới", "Re-enter new passcode")
                    onAccepted: if (savePasscodeButton.enabled) savePasscodeButton.clicked()
                }

                Text {
                    Layout.fillWidth: true
                    visible: lockCard.passcodeAction !== "remove"
                    textFormat: Text.PlainText
                    wrapMode: Text.WordWrap
                    text: newPasscode.text.length > 0 && confirmPasscode.text.length > 0 && confirmPasscode.text !== newPasscode.text
                          ? I18n.t("Hai lần nhập chưa khớp.", "The two entries do not match.")
                          : I18n.t("Ít nhất 4 ký tự.", "At least 4 characters.")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    color: newPasscode.text.length > 0 && confirmPasscode.text.length > 0 && confirmPasscode.text !== newPasscode.text
                           ? Theme.badgeRed : ThemeManager.secondaryTextColor
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.dp(8)

                    ZButton {
                        id: savePasscodeButton
                        visible: lockCard.passcodeAction !== "remove"
                        variant: "primary"
                        text: lockCard.passcodeAction === "change" ? I18n.t("Lưu mã mới", "Save new passcode") : I18n.t("Đặt mã", "Set passcode")
                        enabled: (lockCard.passcodeAction !== "change" || currentPasscode.text.length > 0)
                                 && newPasscode.text.length >= 4
                                 && confirmPasscode.text === newPasscode.text
                        onClicked: {
                            const ok = ZaloClient.appLock.setPasscode(currentPasscode.text, newPasscode.text);
                            lockCard.feedbackOk = ok;
                            lockCard.feedback = ok ? I18n.t("Đã lưu mã khóa.", "Passcode saved.")
                                                   : I18n.t("Mã hiện tại không đúng.", "The current passcode is wrong.");
                            lockCard.resetInputs();
                            if (ok) lockCard.passcodeAction = "";
                        }
                    }

                    ZButton {
                        visible: lockCard.passcodeAction === "remove"
                        variant: "danger"
                        text: I18n.t("Xác nhận xóa mã", "Confirm removal")
                        enabled: currentPasscode.text.length > 0
                        onClicked: {
                            const ok = ZaloClient.appLock.removePasscode(currentPasscode.text);
                            lockCard.feedbackOk = ok;
                            lockCard.feedback = ok ? I18n.t("Đã xóa mã khóa.", "Passcode removed.")
                                                   : I18n.t("Mã hiện tại không đúng.", "The current passcode is wrong.");
                            lockCard.resetInputs();
                            if (ok) lockCard.passcodeAction = "";
                        }
                    }

                    ZButton {
                        variant: "secondary"
                        text: I18n.t("Hủy", "Cancel")
                        onClicked: {
                            lockCard.resetInputs();
                            lockCard.passcodeAction = "";
                        }
                    }

                    Item { Layout.fillWidth: true }
                }
            }

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                visible: lockCard.feedback.length > 0
                text: lockCard.feedback
                color: lockCard.feedbackOk ? Theme.onlineGreen : Theme.badgeRed
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
            }

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: I18n.t("Lưu ý: mã chỉ khóa giao diện trên máy này, tin nhắn lưu cục bộ không được mã hóa thêm.",
                             "Note: the passcode only locks the app window; messages saved on this computer are not additionally encrypted.")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
                color: ThemeManager.secondaryTextColor
            }
        }
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: hiddenCol.implicitHeight + Theme.dp(28)
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor
        border.color: ThemeManager.borderColor
        border.width: 1

        ColumnLayout {
            id: hiddenCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: Theme.dp(14)
            spacing: Theme.dp(12)

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(12)

                SectionBadge {
                    iconName: "eye_off"
                    accent: ZaloClient.hiddenChats.hasHiddenPin
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.dp(3)

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.dp(8)

                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: I18n.t("Trò chuyện ẩn", "Hidden conversations")
                            font.family: Theme.fontFamily
                            font.weight: Font.DemiBold
                            font.pixelSize: Theme.fontBody
                            color: ThemeManager.textColor
                        }

                        StatusPill {
                            active: ZaloClient.hiddenChats.hasHiddenPin
                            label: ZaloClient.hiddenChats.hasHiddenPin
                                   ? I18n.t("Đã đặt PIN", "PIN set")
                                   : I18n.t("Chưa đặt", "Not set")
                        }
                    }

                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: ZaloClient.hiddenChats.hasHiddenPin
                              ? I18n.t("Nhập mã PIN hoặc tên trò chuyện vào ô tìm kiếm để mở lại; mã PIN đồng bộ với Zalo trên điện thoại.",
                                       "Type the PIN or conversation name in Search to reopen hidden chats; the PIN syncs with Zalo on your phone.")
                              : I18n.t("Đặt mã PIN để giấu những cuộc trò chuyện riêng tư khỏi danh sách tin nhắn chính.",
                                       "Set a PIN to hide private conversations from your main chat list.")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                    }
                }
            }

            Flow {
                objectName: "hiddenPinSettings"
                Layout.fillWidth: true
                spacing: Theme.dp(8)

                ZButton {
                    visible: !ZaloClient.hiddenChats.hasHiddenPin
                    variant: "primary"
                    text: I18n.t("Đặt mã PIN", "Set PIN")
                    onClicked: ZaloClient.requestHiddenFlow("setPin", "", false)
                }

                ZButton {
                    visible: ZaloClient.hiddenChats.hasHiddenPin
                    variant: "secondary"
                    text: I18n.t("Đổi mã PIN", "Change PIN")
                    onClicked: ZaloClient.requestHiddenFlow("changePin", "", false)
                }

                ZButton {
                    visible: ZaloClient.hiddenChats.hasHiddenPin
                    variant: "danger"
                    text: I18n.t("Xóa mã PIN", "Remove PIN")
                    onClicked: ZaloClient.requestHiddenFlow("resetPin", "", false)
                }
            }
        }
    }

    Rectangle {
        visible: ZaloClient.isLoggedIn
        Layout.fillWidth: true
        implicitHeight: devicesCol.implicitHeight + Theme.dp(28)
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor
        border.color: ThemeManager.borderColor
        border.width: 1
        Component.onCompleted: if (visible) ZaloClient.refreshLinkedDevices(false)
        onVisibleChanged: if (visible) ZaloClient.refreshLinkedDevices(false)

        ColumnLayout {
            id: devicesCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: Theme.dp(14)
            spacing: Theme.dp(12)

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(12)

                SectionBadge {
                    iconName: "laptop"
                    accent: true
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.dp(2)

                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: I18n.t("Thiết bị đã liên kết", "Linked devices")
                        font.family: Theme.fontFamily
                        font.weight: Font.DemiBold
                        font.pixelSize: Theme.fontBody
                        color: ThemeManager.textColor
                    }

                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: I18n.t("Theo dõi thiết bị đang dùng tài khoản Zalo của bạn.",
                                     "Review devices currently linked to your Zalo account.")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                    }
                }

                ZIconButton {
                    objectName: "refreshLinkedDevicesButton"
                    iconName: "refresh"
                    iconSize: 18
                    enabled: !ZaloClient.linkedDevicesLoading
                    opacity: enabled ? 1.0 : 0.45
                    tooltip: I18n.t("Làm mới danh sách", "Refresh list")
                    onClicked: ZaloClient.refreshLinkedDevices(true)
                }
            }

            Rectangle {
                objectName: "currentZalosDeviceRow"
                Layout.fillWidth: true
                implicitHeight: currentDevRow.implicitHeight + Theme.dp(20)
                radius: Theme.radiusMedium
                color: Theme.zaloBlueLight
                border.color: Theme.zaloBlue
                border.width: 1

                RowLayout {
                    id: currentDevRow
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: Theme.dp(12)
                    spacing: Theme.dp(10)

                    Rectangle {
                        Layout.preferredWidth: Theme.dp(36)
                        Layout.preferredHeight: Theme.dp(36)
                        radius: Theme.radiusSmall
                        color: Theme.logoPlate

                        Image {
                            anchors.centerIn: parent
                            width: Theme.dp(24)
                            height: Theme.dp(24)
                            source: "qrc:/Zalos/assets/icons/zalos.svg"
                            sourceSize.width: Math.ceil(Theme.dp(24) * Screen.devicePixelRatio)
                            sourceSize.height: Math.ceil(Theme.dp(24) * Screen.devicePixelRatio)
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.dp(3)

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: Theme.dp(6)

                            Text {
                                textFormat: Text.PlainText
                                text: "Zalos"
                                font.family: Theme.fontFamily
                                font.weight: Font.DemiBold
                                font.pixelSize: Theme.fontBody
                                color: ThemeManager.textColor
                            }

                            Rectangle {
                                Layout.preferredWidth: thisDeviceText.implicitWidth + Theme.dp(12)
                                Layout.preferredHeight: Theme.dp(18)
                                radius: Theme.radiusRound
                                color: Theme.zaloBlue

                                Text {
                                    id: thisDeviceText
                                    textFormat: Text.PlainText
                                    anchors.centerIn: parent
                                    text: I18n.t("Thiết bị này", "This device")
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontMicro
                                    font.weight: Font.DemiBold
                                    color: Theme.textOnColor
                                }
                            }

                            Item { Layout.fillWidth: true }
                        }

                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: ZaloClient.currentDeviceSummary
                                  + (securityTab.currentDeviceServerTime.length > 0 ? " · " + securityTab.currentDeviceServerTime : "")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontCaption
                            color: ThemeManager.secondaryTextColor
                        }
                    }

                    ZButton {
                        objectName: "signOutCurrentDeviceButton"
                        variant: "danger"
                        text: I18n.t("Đăng xuất", "Sign out")
                        onClicked: ZaloClient.ui.requestLogoutConfirm()
                    }
                }
            }

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                text: I18n.t("Các thiết bị khác trong tài khoản", "Other devices on this account")
                font.family: Theme.fontFamily
                font.weight: Font.DemiBold
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.textColor
            }

            Text {
                textFormat: Text.PlainText
                visible: otherDevicesModel.count === 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: ZaloClient.linkedDevicesLoading
                      ? I18n.t("Đang tải danh sách thiết bị…", "Loading devices…")
                      : I18n.t("Chưa có dữ liệu thiết bị khác từ máy chủ.", "No other linked device data returned.")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }

            Repeater {
                model: otherDevicesModel
                delegate: Rectangle {
                    id: devRow
                    objectName: "linkedDeviceRow"
                    required property bool isCompanion
                    required property string platformKind
                    required property string statusKind
                    required property string deviceName
                    required property string timeText
                    required property string expireText

                    readonly property string deviceTitle: {
                        let base = "";
                        if (!devRow.isCompanion) {
                            base = I18n.t("Điện thoại chính", "Primary phone");
                        } else if (devRow.platformKind === "pc") {
                            base = "Zalo PC";
                        } else if (devRow.platformKind === "web") {
                            base = "Zalo Web";
                        } else if (devRow.platformKind === "mobile") {
                            base = I18n.t("Zalo di động", "Zalo Mobile");
                        } else {
                            base = I18n.t("Thiết bị đi kèm", "Linked device");
                        }
                        return devRow.deviceName.length > 0 ? base + " · " + devRow.deviceName : base;
                    }

                    readonly property string statusText: {
                        if (devRow.statusKind === "stale") return I18n.t("Chưa đồng bộ", "Inactive");
                        if (devRow.statusKind === "deactivated") return I18n.t("Đã vô hiệu", "Deactivated");
                        return I18n.t("Đang liên kết", "Linked");
                    }

                    readonly property string metaLine: {
                        let parts = devRow.statusText;
                        if (devRow.timeText.length > 0) parts += " · " + I18n.t("Cập nhật %1", "Updated %1").arg(devRow.timeText);
                        else if (devRow.expireText.length > 0) parts += " · " + I18n.t("Hết hạn %1", "Expires %1").arg(devRow.expireText);
                        return parts;
                    }

                    Layout.fillWidth: true
                    implicitHeight: devRowLayout.implicitHeight + Theme.dp(16)
                    radius: Theme.radiusSmall
                    color: ThemeManager.surfaceColor
                    border.color: ThemeManager.borderColor
                    border.width: 1

                    RowLayout {
                        id: devRowLayout
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: Theme.dp(10)
                        spacing: Theme.dp(10)

                        Rectangle {
                            Layout.preferredWidth: Theme.dp(32)
                            Layout.preferredHeight: Theme.dp(32)
                            radius: Theme.radiusSmall
                            color: ThemeManager.hoverColor

                            ZIcon {
                                anchors.centerIn: parent
                                name: (!devRow.isCompanion || devRow.platformKind === "mobile")
                                      ? "smartphone"
                                      : (devRow.platformKind === "web" ? "globe" : "laptop")
                                size: 17
                                color: ThemeManager.secondaryTextColor
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: Theme.dp(2)

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.dp(6)

                                Text {
                                    textFormat: Text.PlainText
                                    Layout.fillWidth: true
                                    text: devRow.deviceTitle
                                    elide: Text.ElideRight
                                    font.family: Theme.fontFamily
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fontSmall
                                    color: ThemeManager.textColor
                                }

                                StatusPill {
                                    visible: !devRow.isCompanion
                                    active: true
                                    label: I18n.t("Thiết bị chính", "Primary")
                                }
                            }

                            Text {
                                textFormat: Text.PlainText
                                Layout.fillWidth: true
                                text: devRow.metaLine
                                elide: Text.ElideRight
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontCaption
                                color: ThemeManager.secondaryTextColor
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: deviceNoteRow.implicitHeight + Theme.dp(16)
                radius: Theme.radiusSmall
                color: ThemeManager.infoBackgroundColor

                RowLayout {
                    id: deviceNoteRow
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: Theme.dp(10)
                    spacing: Theme.dp(8)

                    ZIcon {
                        Layout.alignment: Qt.AlignTop
                        name: "info"
                        size: 16
                        color: Theme.zaloBlueTonalText
                    }

                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: I18n.t("Zalo chỉ cho phép ngắt liên kết thiết bị khác từ điện thoại chính. Mở Zalo trên điện thoại › Cá nhân › Cài đặt › Tài khoản và bảo mật › Thiết bị đăng nhập.",
                                     "Zalo only allows unlinking other devices from your primary phone. Open Zalo on your phone › Me › Settings › Account & security › Logged-in devices.")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        color: ThemeManager.textColor
                    }
                }
            }
        }
    }
}
