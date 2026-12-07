pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: aboutTab
    spacing: 16

    SettingsSectionTitle { text: I18n.t("Về ứng dụng", "About Zalos") }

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
                    color: ZaloClient.hardwareAcceleration ? Theme.linkColor : ThemeManager.textColor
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

    SettingsRow {
        objectName: "updateCheckRow"
        title: I18n.t("Tự động kiểm tra cập nhật", "Check for updates automatically")
        subtitle: ZaloClient.updates.lastUpdateCheckText
        ZComboBox {
            id: updateFreqBox
            readonly property list<int> hours: [0, 1, 24, 168]
            readonly property list<var> labels: [I18n.t("Tắt", "Off"), I18n.t("Mỗi lần mở Zalos", "Every launch"),
                    I18n.t("Hằng ngày", "Daily"), I18n.t("Hằng tuần", "Weekly")]
            model: labels
            currentIndex: Math.max(0, hours.indexOf(ZaloClient.updates.updateCheckHours))
            onActivated: (index) => ZaloClient.updates.setUpdateCheckHours(updateFreqBox.hours[index])
        }
    }

    SettingsToggleRow {
        objectName: "autoInstallRow"
        visible: ZaloClient.updates.inAppUpdateSupported
        title: I18n.t("Tự động tải và cài bản mới", "Download and install updates automatically")
        subtitle: I18n.t("Khi tìm thấy bản mới, Zalos tự tải, kiểm tra và cài đặt; cần khởi động lại để dùng bản mới",
                         "When a new version is found, Zalos downloads, verifies and installs it; restart to use it")
        checked: ZaloClient.updates.autoInstallUpdates
        onToggled: (value) => ZaloClient.updates.setAutoInstallUpdates(value)
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 10

        Flow {
            Layout.fillWidth: true
            spacing: 10

            ZButton {
                visible: ZaloClient.updates.canInAppUpdate && !ZaloClient.updates.updateInstalledRestartRequired
                enabled: !ZaloClient.updates.updatingApp
                variant: "tonal"
                iconName: "download"
                text: ZaloClient.updates.packageKind === "deb"
                      ? I18n.t("Tải & cài đặt (.deb)", "Download & install (.deb)")
                      : (ZaloClient.updates.packageKind === "rpm"
                         ? I18n.t("Tải & cài đặt (.rpm)", "Download & install (.rpm)")
                         : I18n.t("Tải & cập nhật", "Download & update"))
                onClicked: ZaloClient.updates.installAvailableUpdate()
            }

            ZButton {
                visible: ZaloClient.updates.updateInstalledRestartRequired
                variant: "primary"
                iconName: "refresh"
                text: I18n.t("Khởi động lại ngay", "Restart now")
                onClicked: ZaloClient.restartApp()
            }

            ZButton {
                visible: ZaloClient.updates.updateAvailable && ZaloClient.updates.updateUrl.length > 0 && !ZaloClient.updates.updateInstalledRestartRequired
                variant: ZaloClient.updates.canInAppUpdate ? "secondary" : "tonal"
                iconName: ZaloClient.updates.canInAppUpdate ? "open_external" : "download"
                text: ZaloClient.updates.canInAppUpdate
                      ? I18n.t("Trang phát hành", "Release page")
                      : I18n.t("Tải bản mới", "Download update")
                onClicked: ZaloClient.openExternalUrl(ZaloClient.updates.updateUrl)
            }
        }

        Rectangle {
            visible: ZaloClient.updates.updatingApp
            Layout.fillWidth: true
            Layout.preferredHeight: 6
            radius: 3
            color: ThemeManager.hoverColor

            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: parent.width * Math.max(0.0, Math.min(1.0, ZaloClient.updates.updateProgress))
                radius: 3
                color: Theme.zaloBlue
            }
        }

        Text {
            textFormat: Text.PlainText
            visible: ZaloClient.updates.updateStatus.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: ZaloClient.updates.updateStatus
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            font.weight: ZaloClient.updates.updateAvailable ? Font.DemiBold : Font.Normal
            color: ZaloClient.updates.updateAvailable ? Theme.linkColor : ThemeManager.secondaryTextColor
        }

        Text {
            textFormat: Text.PlainText
            objectName: "updateStoreNote"
            visible: ZaloClient.updates.updateManagedByStore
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
            visible: ZaloClient.updates.updateAvailable && ZaloClient.updates.packageKind === "nix"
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
}
