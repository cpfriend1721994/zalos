pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: securityTab
    spacing: Theme.dp12

    component StatusPill: ZPill {
        id: statusPill
        property bool active: false
        implicitHeight: Theme.dp24
        color: statusPill.active ? Theme.zaloBlueLight : ThemeManager.hoverColor
        textColor: statusPill.active ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
    }

    component DeviceCard: ZSurface {
        id: deviceCard
        property string glyph: ""
        property string title: ""
        property string meta: ""
        default property alias trailing: deviceLine.data

        Layout.fillWidth: true
        implicitHeight: deviceLine.implicitHeight + Theme.dp16
        radius: Theme.radiusSmall

        RowLayout {
            id: deviceLine
            anchors.left: deviceCard.left
            anchors.right: deviceCard.right
            anchors.verticalCenter: deviceCard.verticalCenter
            anchors.margins: Theme.dp10
            spacing: Theme.dp10

            ZIconBadge {
                size: Theme.dp32
                color: "transparent"
                iconName: deviceCard.glyph
                iconSize: 17
            }

            ZTextPair {
                Layout.fillWidth: true
                title: deviceCard.title
                detail: deviceCard.meta
                detailLines: 0
            }
        }
    }

    component CardHeader: Flow {
        id: cardHeader
        property string iconName: ""
        property string title: ""
        property string hint: ""
        default property alias trailing: headerTrailing.data
        readonly property real textSpace: cardHeader.width - headerBadge.width - cardHeader.spacing
        readonly property bool sideBySide: cardHeader.textSpace - cardHeader.spacing - headerTrailing.implicitWidth >= Theme.dp(170)

        Layout.fillWidth: true
        spacing: Theme.dp12

        Item {
            id: badgeSlot
            width: headerBadge.width
            height: Math.max(headerBadge.height, headerTexts.implicitHeight)

            ZIconBadge {
                id: headerBadge
                anchors.verticalCenter: badgeSlot.verticalCenter
                iconName: cardHeader.iconName
            }
        }

        ZTextPair {
            id: headerTexts
            width: Math.max(0, cardHeader.sideBySide
                            ? cardHeader.textSpace - cardHeader.spacing - headerTrailing.implicitWidth
                            : cardHeader.textSpace)
            spacing: Theme.dp3
            title: cardHeader.title
            titleLines: 0
            detail: cardHeader.hint
            detailPx: Theme.fontCaption
            detailLines: 0
        }

        RowLayout {
            id: headerTrailing
            height: cardHeader.sideBySide ? Math.max(headerBadge.height, headerTexts.implicitHeight) : implicitHeight
            spacing: Theme.dp8
        }
    }

    function openPasscode(mode: string): void {
        (passcodePopupLazy.ensure() as PasscodePopup).start(mode);
    }
    LazyPopup {
        id: passcodePopupLazy
        PasscodePopup {}
    }

    SettingsGroupCard {
        id: sessionCard
        visible: ZaloClient.isLoggedIn
        padding: Theme.dp14

        readonly property bool sessionProtected: ZaloClient.apiClient.sessionProtection === "protected"

        CardHeader {
            iconName: "shield"
            title: I18n.t("Mã hoá phiên đăng nhập", "Sign-in session encryption")
            hint: sessionCard.sessionProtected
                  ? I18n.t("Phiên đăng nhập được mã hoá bằng kho khoá của máy",
                           "The sign-in session is encrypted with this computer's key store")
                  : I18n.t("Máy này chưa có kho khoá, phiên đăng nhập được lưu với quyền chỉ bạn đọc",
                           "This computer has no key store yet, so the sign-in session is saved with owner-only read access")

            StatusPill {
                objectName: "sessionStatusPill"
                active: sessionCard.sessionProtected
                text: sessionCard.sessionProtected
                      ? I18n.t("Đã mã hoá", "Encrypted")
                      : I18n.t("Chưa mã hoá", "Not encrypted")
            }
        }
    }

    SettingsGroupCard {
        id: lockCard
        padding: Theme.dp14
        spacing: Theme.dp12

        readonly property string lockShortcut: ZaloClient.shortcuts.primaryText("app.lock") || "Ctrl+L"

        CardHeader {
            iconName: "lock"
            title: I18n.t("Khóa ứng dụng bằng mã", "App passcode lock")
            hint: I18n.t("Tự khóa khi mở app, nhấn %1 hoặc lúc rảnh; ẩn nội dung thông báo; chỉ khóa giao diện, không mã hóa thêm dữ liệu cục bộ",
                         "Locks on launch, %1, or idle and hides notification previews; locks the UI only, local data is not encrypted further")
                  .arg(lockCard.lockShortcut)

            StatusPill {
                objectName: "passcodeStatusPill"
                visible: ZaloClient.appLock.hasPasscode
                active: true
                text: I18n.t("Đang bật", "Enabled")
            }

            ZButton {
                objectName: "setPasscodeButton"
                Layout.alignment: Qt.AlignVCenter
                visible: !ZaloClient.appLock.hasPasscode
                variant: "secondary"
                text: I18n.t("Đặt mã khóa", "Set passcode")
                onClicked: securityTab.openPasscode("set")
            }
        }

        SettingEntry {
            id: autoLockEntry
            name: "autoLockRow"
        }

        RowLayout {
            Layout.fillWidth: true
            visible: ZaloClient.appLock.hasPasscode
            spacing: Theme.dp8

            ZText {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: autoLockEntry.title
            }

            SettingCombo { entry: autoLockEntry }
        }

        Flow {
            Layout.fillWidth: true
            visible: ZaloClient.appLock.hasPasscode
            spacing: Theme.dp8

            ZButton {
                variant: "tonal"
                iconName: "lock"
                text: I18n.t("Khóa ngay", "Lock now")
                onClicked: {
                    ZaloClient.ui.closeSettings();
                    ZaloClient.appLock.lock();
                }
            }

            ZButton {
                variant: "secondary"
                text: I18n.t("Đổi mã", "Change passcode")
                onClicked: securityTab.openPasscode("change")
            }

            ZButton {
                variant: "danger"
                text: I18n.t("Xóa mã", "Remove passcode")
                onClicked: securityTab.openPasscode("remove")
            }
        }
    }

    SettingsGroupCard {
        padding: Theme.dp14
        spacing: Theme.dp12

        CardHeader {
            iconName: "eye_off"
            title: I18n.t("Trò chuyện ẩn", "Hidden conversations")
            hint: ZaloClient.hiddenChats.hasHiddenPin
                  ? I18n.t("Chuột phải vào hội thoại → Ẩn trò chuyện, mở lại bằng cách nhập mã PIN hoặc tên vào ô tìm kiếm",
                           "Right-click a chat → Hide conversation; reopen by typing your PIN or chat name in Search")
                  : I18n.t("Đặt mã PIN rồi chuột phải vào hội thoại → Ẩn trò chuyện, mở lại bằng mã PIN trong ô tìm kiếm",
                           "Set a PIN, then right-click a chat → Hide conversation; reopen with your PIN in Search")

            StatusPill {
                objectName: "hiddenPinStatusPill"
                visible: ZaloClient.hiddenChats.hasHiddenPin
                active: true
                text: I18n.t("Đã đặt PIN", "PIN set")
            }

            ZButton {
                objectName: "setHiddenPinButton"
                Layout.alignment: Qt.AlignVCenter
                visible: !ZaloClient.hiddenChats.hasHiddenPin
                variant: "secondary"
                text: I18n.t("Đặt mã PIN", "Set PIN")
                onClicked: ZaloClient.requestHiddenFlow("setPin", "", false)
            }
        }

        Flow {
            objectName: "hiddenPinSettings"
            Layout.fillWidth: true
            visible: ZaloClient.hiddenChats.hasHiddenPin
            spacing: Theme.dp8

            ZButton {
                variant: "secondary"
                text: I18n.t("Đổi mã PIN", "Change PIN")
                onClicked: ZaloClient.requestHiddenFlow("changePin", "", false)
            }

            ZButton {
                variant: "danger"
                text: I18n.t("Xóa mã PIN", "Remove PIN")
                onClicked: ZaloClient.requestHiddenFlow("resetPin", "", false)
            }
        }
    }

    SettingsGroupCard {
        visible: ZaloClient.isLoggedIn
        padding: Theme.dp14
        spacing: Theme.dp12
        Component.onCompleted: if (visible) ZaloClient.devices.refresh(false)
        onVisibleChanged: if (visible) ZaloClient.devices.refresh(false)

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp12

            ZIconBadge {
                iconName: "laptop"
            }

            ZTextPair {
                Layout.fillWidth: true
                title: I18n.t("Thiết bị đã liên kết", "Linked devices")
                titleLines: 0
                detail: I18n.t("Theo dõi thiết bị đang dùng tài khoản Zalo của bạn",
                               "Review devices currently linked to your Zalo account")
                detailPx: Theme.fontCaption
                detailLines: 0
            }

            ZIconButton {
                objectName: "refreshLinkedDevicesButton"
                iconName: "refresh"
                iconSize: 18
                enabled: !ZaloClient.devices.loading
                opacity: enabled ? 1.0 : 0.45
                tooltip: I18n.t("Làm mới danh sách", "Refresh list")
                onClicked: ZaloClient.devices.refresh(true)
            }
        }

        DeviceCard {
            objectName: "currentZalosDeviceRow"
            glyph: "zalos"
            title: "Zalos"
            meta: ZaloClient.currentDeviceSummary
                  + (ZaloClient.devices.currentTimeText !== "" ? " · " + ZaloClient.devices.currentTimeText : "")

            ZPill {
                implicitHeight: Theme.dp24
                text: I18n.t("Thiết bị này", "This device")
                textColor: Theme.textOnColor
                color: Theme.zaloBlue
            }
        }

        ZLoadingRow {
            visible: devicesRepeater.count === 0 && ZaloClient.devices.loading
            text: I18n.t("Đang tải danh sách thiết bị…", "Loading devices…")
        }

        ZNote {
            visible: devicesRepeater.count === 0 && !ZaloClient.devices.loading
            text: I18n.t("Chưa có thiết bị liên kết nào khác", "No other linked devices")
        }

        Repeater {
            id: devicesRepeater
            model: VariantRowModel { rows: ZaloClient.devices.otherRows }
            delegate: DeviceCard {
                id: deviceRow
                objectName: "linkedDeviceRow"
                required glyph
                required title
                required meta
                required property bool isCompanion

                StatusPill {
                    visible: !deviceRow.isCompanion
                    active: true
                    text: I18n.t("Thiết bị chính", "Primary")
                }
            }
        }
    }
}
