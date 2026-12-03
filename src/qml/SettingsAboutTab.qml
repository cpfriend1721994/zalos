pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: aboutTab
    spacing: 16

    component SectionTitle: Text {
        Layout.fillWidth: true
        font.family: Theme.fontFamily
        font.weight: Font.DemiBold
        font.pixelSize: Theme.fontSubtitle
        color: ThemeManager.textColor
        wrapMode: Text.WordWrap
    }

    component SettingRow: Rectangle {
        id: settingRow
        property string title: ""
        property string subtitle: ""
        property bool outlined: false
        default property alias trailing: trailingSlot.data

        Layout.fillWidth: true
        implicitHeight: Math.max(Theme.dp(48), settingLayout.implicitHeight + Theme.dp(20))
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor
        border.color: outlined ? ThemeManager.borderColor : "transparent"
        border.width: outlined ? 1 : 0

        Flow {
            id: settingLayout
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: Theme.dp(16)
            anchors.rightMargin: Theme.dp(12)
            spacing: Theme.dp(12)

            ColumnLayout {
                width: Math.max(Theme.dp(150), settingLayout.width - trailingSlot.width - settingLayout.spacing)
                spacing: Theme.dp(2)
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    text: settingRow.title
                    font.family: Theme.fontFamily
                    font.weight: (settingRow.subtitle.length > 0) ? Font.DemiBold : Font.Normal
                    font.pixelSize: Theme.fontBody
                    color: ThemeManager.textColor
                    wrapMode: Text.WordWrap
                }
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    visible: settingRow.subtitle.length > 0
                    text: settingRow.subtitle
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                    wrapMode: Text.WordWrap
                    elide: Text.ElideMiddle
                }
            }

            RowLayout {
                id: trailingSlot
                spacing: 8
            }
        }
    }

    component ToggleRow: Rectangle {
        id: toggleRow
        property string title: ""
        property string subtitle: ""
        property bool checked: false
        signal toggled(bool value)

        Layout.fillWidth: true
        implicitHeight: Math.max(Theme.dp(48), toggleLayout.implicitHeight + Theme.dp(20))
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor

        RowLayout {
            id: toggleLayout
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: Theme.dp(16)
            anchors.rightMargin: Theme.dp(12)
            spacing: Theme.dp(12)

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(2)

                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    text: toggleRow.title
                    font.family: Theme.fontFamily
                    font.weight: (toggleRow.subtitle.length > 0) ? Font.DemiBold : Font.Normal
                    font.pixelSize: Theme.fontBody
                    color: ThemeManager.textColor
                    wrapMode: Text.WordWrap
                }

                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    visible: toggleRow.subtitle.length > 0
                    text: toggleRow.subtitle
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                    wrapMode: Text.WordWrap
                }
            }

            ZSwitch {
                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                Layout.leftMargin: 12
                checked: toggleRow.checked
                onToggled: function(value) { toggleRow.toggled(value); }
            }
        }
    }

    SectionTitle { text: I18n.t("Về ứng dụng", "About Zalos") }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: aboutHeaderRow.implicitHeight + 28
        radius: 12
        color: ThemeManager.cardBackgroundColor
        border.color: ThemeManager.borderColor
        border.width: 1

        RowLayout {
            id: aboutHeaderRow
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: 14
            spacing: 14

            Image {
                Layout.preferredWidth: 48
                Layout.preferredHeight: 48
                source: "qrc:/Zalos/assets/icons/zalos.svg"
                sourceSize.width: Math.ceil(48 * Screen.devicePixelRatio)
                sourceSize.height: Math.ceil(48 * Screen.devicePixelRatio)
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3

                Text {
                    textFormat: Text.PlainText
                    text: "Zalos v" + ZaloClient.appVersion
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }

                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: I18n.t("Ứng dụng Zalo không chính thức cho Linux, viết bằng C++/Qt6 (mã nguồn mở MIT).",
                                 "An unofficial Zalo client for Linux, built with C++/Qt6 (MIT open source).")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                    color: ThemeManager.secondaryTextColor
                }
            }
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: aboutMetaCol.implicitHeight + 24
        radius: 10
        color: ThemeManager.cardBackgroundColor
        border.color: ThemeManager.borderColor
        border.width: 1

        ColumnLayout {
            id: aboutMetaCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: 14
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    wrapMode: Text.WordWrap
                    text: I18n.t("Tăng tốc phần cứng (GPU)", "Hardware acceleration (GPU)")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    color: ThemeManager.secondaryTextColor
                }
                Text {
                    textFormat: Text.PlainText
                    text: ZaloClient.hardwareAcceleration
                          ? I18n.t("Đang bật", "Enabled")
                          : I18n.t("Đang tắt", "Disabled")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    font.weight: Font.DemiBold
                    color: ZaloClient.hardwareAcceleration ? Theme.zaloBlue : ThemeManager.textColor
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: I18n.t("Bộ kết xuất đồ họa", "Graphics renderer")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    color: ThemeManager.secondaryTextColor
                }
                Text {
                    textFormat: Text.PlainText
                    text: ZaloClient.rendererBackend
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: I18n.t("Phiên bản Qt & nền tảng", "Qt version & platform")
                    wrapMode: Text.WordWrap
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    color: ThemeManager.secondaryTextColor
                }
                Text {
                    textFormat: Text.PlainText
                    text: "Qt " + ZaloClient.qtRuntimeVersion + " (" + ZaloClient.platformName + ")"
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: I18n.t("Chủ đề giao diện", "Theme mode")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    color: ThemeManager.secondaryTextColor
                }
                Text {
                    textFormat: Text.PlainText
                    text: ThemeManager.themeMode === 1
                          ? I18n.t("Tối", "Dark")
                          : (ThemeManager.themeMode === 2
                             ? I18n.t("Theo hệ thống", "System")
                             : I18n.t("Sáng", "Light"))
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }
            }
        }
    }

    SettingRow {
        objectName: "updateCheckRow"
        title: I18n.t("Tự động kiểm tra cập nhật", "Check for updates automatically")
        subtitle: ZaloClient.lastUpdateCheckText
        ZComboBox {
            id: updateFreqBox
            readonly property list<int> hours: [0, 1, 24, 168]
            model: [I18n.t("Tắt", "Off"), I18n.t("Mỗi lần mở Zalos", "Every launch"),
                    I18n.t("Hằng ngày", "Daily"), I18n.t("Hằng tuần", "Weekly")]
            currentIndex: Math.max(0, hours.indexOf(ZaloClient.updateCheckHours))
            onActivated: (index) => ZaloClient.setUpdateCheckHours(updateFreqBox.hours[index])
        }
    }

    ToggleRow {
        objectName: "autoInstallRow"
        visible: ZaloClient.inAppUpdateSupported
        title: I18n.t("Tự động tải và cài bản mới", "Download and install updates automatically")
        subtitle: I18n.t("Khi tìm thấy bản mới, Zalos tự tải, kiểm tra và cài đặt; cần khởi động lại để dùng bản mới",
                         "When a new version is found, Zalos downloads, verifies and installs it; restart to use it")
        checked: ZaloClient.autoInstallUpdates
        onToggled: (value) => ZaloClient.setAutoInstallUpdates(value)
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 10

        Flow {
            Layout.fillWidth: true
            spacing: 10

            ZButton {
                visible: ZaloClient.canInAppUpdate && !ZaloClient.updateInstalledRestartRequired
                enabled: !ZaloClient.updatingApp
                variant: "tonal"
                iconName: "download"
                text: ZaloClient.packageKind === "deb"
                      ? I18n.t("Tải & cài đặt (.deb)", "Download & install (.deb)")
                      : (ZaloClient.packageKind === "rpm"
                         ? I18n.t("Tải & cài đặt (.rpm)", "Download & install (.rpm)")
                         : I18n.t("Tải & cập nhật", "Download & update"))
                onClicked: ZaloClient.installAvailableUpdate()
            }

            ZButton {
                visible: ZaloClient.updateInstalledRestartRequired
                variant: "primary"
                iconName: "refresh"
                text: I18n.t("Khởi động lại ngay", "Restart now")
                onClicked: ZaloClient.restartApp()
            }

            ZButton {
                visible: ZaloClient.updateAvailable && ZaloClient.updateUrl.length > 0 && !ZaloClient.updateInstalledRestartRequired
                variant: ZaloClient.canInAppUpdate ? "secondary" : "tonal"
                iconName: ZaloClient.canInAppUpdate ? "open_external" : "download"
                text: ZaloClient.canInAppUpdate
                      ? I18n.t("Trang phát hành", "Release page")
                      : I18n.t("Tải bản mới", "Download update")
                onClicked: ZaloClient.openExternalUrl(ZaloClient.updateUrl)
            }
        }

        Rectangle {
            visible: ZaloClient.updatingApp
            Layout.fillWidth: true
            Layout.preferredHeight: 6
            radius: 3
            color: ThemeManager.hoverColor

            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: parent.width * Math.max(0.0, Math.min(1.0, ZaloClient.updateProgress))
                radius: 3
                color: Theme.zaloBlue
            }
        }

        Text {
            textFormat: Text.PlainText
            visible: ZaloClient.updateStatus.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: ZaloClient.updateStatus
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            font.weight: ZaloClient.updateAvailable ? Font.DemiBold : Font.Normal
            color: ZaloClient.updateAvailable ? Theme.zaloBlue : ThemeManager.secondaryTextColor
        }

        Text {
            textFormat: Text.PlainText
            objectName: "updateStoreNote"
            visible: ZaloClient.updateManagedByStore
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: I18n.t("Zalos cài từ Snap Store hoặc Flathub được cửa hàng tự cập nhật.",
                         "Zalos installed from Snap Store or Flathub is updated by the store.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
        }

        Text {
            textFormat: Text.PlainText
            visible: ZaloClient.updateAvailable && ZaloClient.packageKind === "nix"
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: I18n.t("Bản Nix chạy từ /nix/store chỉ đọc — hãy cập nhật bằng nix flake update.",
                         "Nix runs from read-only /nix/store — update with nix flake update.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            color: ThemeManager.secondaryTextColor
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    Flow {
        Layout.fillWidth: true
        spacing: 10

        ZButton {
            variant: "secondary"
            iconName: "open_external"
            text: I18n.t("Nhật ký thay đổi", "Changelog")
            onClicked: ZaloClient.openExternalUrl("https://github.com/cpfriend1721994/zalos/releases")
        }

        ZButton {
            variant: "secondary"
            iconName: "globe"
            text: "GitHub"
            onClicked: ZaloClient.openExternalUrl("https://github.com/cpfriend1721994/zalos")
        }

        ZButton {
            variant: "secondary"
            iconName: "help"
            text: I18n.t("Báo lỗi", "Report issue")
            onClicked: ZaloClient.openExternalUrl("https://github.com/cpfriend1721994/zalos/issues")
        }
    }

    ColumnLayout {
        visible: ZaloClient.isLoggedIn
        Layout.fillWidth: true
        spacing: 8
        Component.onCompleted: if (visible) ZaloClient.refreshLinkedDevices()
        onVisibleChanged: if (visible) ZaloClient.refreshLinkedDevices()

        Text {
            Layout.fillWidth: true
            text: I18n.t("Thiết bị liên kết", "Linked devices")
            font.family: Theme.fontFamily
            font.weight: Font.DemiBold
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
        }

        Text {
            textFormat: Text.PlainText
            visible: ZaloClient.linkedDevices.length === 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: ZaloClient.linkedDevicesLoading
                  ? I18n.t("Đang tải danh sách thiết bị…", "Loading devices…")
                  : I18n.t("Chưa có dữ liệu thiết bị liên kết.", "No linked device data returned.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
        }

        Repeater {
            model: ZaloClient.linkedDevices
            delegate: Rectangle {
                id: devRow
                required property var modelData
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(38)
                radius: Theme.radiusMedium
                color: ThemeManager.cardBackgroundColor
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        text: devRow.modelData.id || I18n.t("Thiết bị Zalo", "Zalo device")
                        elide: Text.ElideRight
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.textColor
                    }
                    Text {
                        textFormat: Text.PlainText
                        text: devRow.modelData.timeText || ""
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        color: ThemeManager.secondaryTextColor
                    }
                }
            }
        }
    }
}
