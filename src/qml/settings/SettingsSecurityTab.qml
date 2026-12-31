pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: securityTab
    spacing: Theme.dp(12)

    component StatusPill: ZPill {
        id: statusPill
        property bool active: false
        implicitHeight: Theme.dp(24)
        color: statusPill.active ? Theme.zaloBlueLight : ThemeManager.hoverColor
        textColor: statusPill.active ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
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
        spacing: Theme.dp(12)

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

        ColumnLayout {
            id: headerTexts
            width: Math.max(0, cardHeader.sideBySide
                            ? cardHeader.textSpace - cardHeader.spacing - headerTrailing.implicitWidth
                            : cardHeader.textSpace)
            spacing: Theme.dp(3)

            ZText {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: cardHeader.title
                font.weight: Font.DemiBold
            }

            ZNote {
                text: cardHeader.hint
            }
        }

        RowLayout {
            id: headerTrailing
            height: cardHeader.sideBySide ? Math.max(headerBadge.height, headerTexts.implicitHeight) : implicitHeight
            spacing: Theme.dp(8)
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
        padding: Theme.dp(14)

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
        padding: Theme.dp(14)
        spacing: Theme.dp(12)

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
                variant: "accent"
                text: I18n.t("Đặt mã khóa", "Set passcode")
                onClicked: securityTab.openPasscode("set")
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: ZaloClient.appLock.hasPasscode
            spacing: Theme.dp(8)

            ZText {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: I18n.t("Tự khóa khi không dùng", "Auto-lock when idle")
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
                onActivated: function(index: int): void { ZaloClient.appLock.autoLockMinutes = autoLockBox.minutes[index]; }
            }
        }

        Flow {
            Layout.fillWidth: true
            visible: ZaloClient.appLock.hasPasscode
            spacing: Theme.dp(8)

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
        padding: Theme.dp(14)
        spacing: Theme.dp(12)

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
                variant: "accent"
                text: I18n.t("Đặt mã PIN", "Set PIN")
                onClicked: ZaloClient.requestHiddenFlow("setPin", "", false)
            }
        }

        Flow {
            objectName: "hiddenPinSettings"
            Layout.fillWidth: true
            visible: ZaloClient.hiddenChats.hasHiddenPin
            spacing: Theme.dp(8)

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
        padding: Theme.dp(14)
        spacing: Theme.dp(12)
        Component.onCompleted: if (visible) ZaloClient.devices.refresh(false)
        onVisibleChanged: if (visible) ZaloClient.devices.refresh(false)

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(12)

            ZIconBadge {
                iconName: "laptop"
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(2)

                ZText {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: I18n.t("Thiết bị đã liên kết", "Linked devices")
                    font.weight: Font.DemiBold
                }

                ZNote {
                    text: I18n.t("Theo dõi thiết bị đang dùng tài khoản Zalo của bạn",
                                 "Review devices currently linked to your Zalo account")
                }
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

        ZSurface {
            id: currentDeviceCard
            objectName: "currentZalosDeviceRow"
            Layout.fillWidth: true
            implicitHeight: currentDevRow.implicitHeight + Theme.dp(16)
            radius: Theme.radiusSmall

            RowLayout {
                id: currentDevRow
                anchors.left: currentDeviceCard.left
                anchors.right: currentDeviceCard.right
                anchors.verticalCenter: currentDeviceCard.verticalCenter
                anchors.margins: Theme.dp(10)
                spacing: Theme.dp(10)

                Item {
                    Layout.alignment: Qt.AlignVCenter
                    Layout.preferredWidth: Theme.dp(32)
                    Layout.preferredHeight: Theme.dp(32)

                    ZIcon {
                        anchors.centerIn: parent
                        name: "zalos"
                        size: 17
                        color: Theme.zaloBlueTonalText
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.dp(3)

                    ZText {
                        Layout.fillWidth: true
                        text: "Zalos"
                        font.weight: Font.DemiBold
                    }

                    ZCaption {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: ZaloClient.currentDeviceSummary
                              + (ZaloClient.devices.currentTimeText !== "" ? " · " + ZaloClient.devices.currentTimeText : "")
                    }
                }

                ZPill {
                    implicitHeight: Theme.dp(24)
                    text: I18n.t("Thiết bị này", "This device")
                    textColor: Theme.textOnColor
                    color: Theme.zaloBlue
                }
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
            delegate: ZSurface {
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
                    return devRow.deviceName !== "" ? base + " · " + devRow.deviceName : base;
                }

                readonly property string statusText: {
                    if (devRow.statusKind === "stale") return I18n.t("Chưa đồng bộ", "Inactive");
                    if (devRow.statusKind === "deactivated") return I18n.t("Đã vô hiệu", "Deactivated");
                    return I18n.t("Đang liên kết", "Linked");
                }

                readonly property string metaLine: {
                    let parts = devRow.statusText;
                    if (devRow.timeText !== "") parts += " · " + I18n.t("Cập nhật %1", "Updated %1").arg(devRow.timeText);
                    else if (devRow.expireText !== "") parts += " · " + I18n.t("Hết hạn %1", "Expires %1").arg(devRow.expireText);
                    return parts;
                }

                Layout.fillWidth: true
                implicitHeight: devRowLayout.implicitHeight + Theme.dp(16)
                radius: Theme.radiusSmall

                RowLayout {
                    id: devRowLayout
                    anchors.left: devRow.left
                    anchors.right: devRow.right
                    anchors.verticalCenter: devRow.verticalCenter
                    anchors.margins: Theme.dp(10)
                    spacing: Theme.dp(10)

                    Item {
                        Layout.alignment: Qt.AlignVCenter
                        Layout.preferredWidth: Theme.dp(32)
                        Layout.preferredHeight: Theme.dp(32)

                        ZIcon {
                            anchors.centerIn: parent
                            name: (!devRow.isCompanion || devRow.platformKind === "mobile")
                                  ? "smartphone"
                                  : (devRow.platformKind === "web" ? "globe"
                                  : (devRow.platformKind === "pc" ? "zalos" : "laptop"))
                            size: 17
                            color: Theme.zaloBlueTonalText
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.dp(2)

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: Theme.dp(6)

                            ZText {
                                Layout.fillWidth: true
                                text: devRow.deviceTitle
                                elide: Text.ElideRight
                                font.weight: Font.DemiBold
                                font.pixelSize: Theme.fontSmall
                            }

                            StatusPill {
                                visible: !devRow.isCompanion
                                active: true
                                text: I18n.t("Thiết bị chính", "Primary")
                            }
                        }

                        ZCaption {
                            Layout.fillWidth: true
                            text: devRow.metaLine
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }
    }
}
