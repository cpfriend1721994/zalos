pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    spacing: Theme.dp(12)

    component MetaRow: RowLayout {
        id: metaRow
        property string label: ""
        property string value: ""
        property color valueColor: ThemeManager.textColor
        Layout.fillWidth: true

        ZText {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            wrapMode: Text.WordWrap
            text: metaRow.label
            color: ThemeManager.secondaryTextColor
        }
        ZText {
            text: metaRow.value
            font.weight: Font.DemiBold
            color: metaRow.valueColor
        }
    }

    SettingsGroupCard {
        padding: Theme.dp(16)

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(14)

            Image {
                Layout.preferredWidth: 48
                Layout.preferredHeight: 48
                source: "qrc:/Zalos/assets/icons/zalos.svg"
                sourceSize.width: Math.ceil(48 * Screen.devicePixelRatio)
                sourceSize.height: Math.ceil(48 * Screen.devicePixelRatio)
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(3)

                ZTitle {
                    text: "Zalos v" + ZaloClient.appVersion
                }

                ZNote {
                    text: I18n.t("Ứng dụng Zalo không chính thức cho Linux, viết bằng C++/Qt6 (mã nguồn mở MIT)",
                                 "An unofficial Zalo client for Linux, built with C++/Qt6 (MIT open source)")
                }
            }
        }
    }

    SettingsGroupCard {
        leftPadding: Theme.dp(16)
        rightPadding: Theme.dp(16)
        verticalPadding: Theme.dp(14)
        spacing: Theme.dp(10)

        MetaRow {
            label: I18n.t("Tăng tốc phần cứng (GPU)", "Hardware acceleration (GPU)")
            value: ZaloClient.render.hardwareAcceleration ? I18n.t("Đang bật", "Enabled") : I18n.t("Đang tắt", "Disabled")
            valueColor: ZaloClient.render.hardwareAcceleration ? Theme.linkColor : ThemeManager.textColor
        }
        MetaRow {
            label: I18n.t("Bộ kết xuất đồ họa", "Graphics renderer")
            value: ZaloClient.rendererBackend
        }
        MetaRow {
            label: I18n.t("Phiên bản Qt & nền tảng", "Qt version & platform")
            value: "Qt " + ZaloClient.qtRuntimeVersion + " (" + ZaloClient.platformName + ")"
        }
        MetaRow {
            label: I18n.t("Chủ đề giao diện", "Theme mode")
            value: ThemeManager.themeMode === 1
                   ? I18n.t("Tối", "Dark")
                   : (ThemeManager.themeMode === 2 ? I18n.t("Theo hệ thống", "System") : I18n.t("Sáng", "Light"))
        }
    }

    SettingsGroupCard {
        objectName: "updatesGroup"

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
                onActivated: function(index: int): void { ZaloClient.updates.setUpdateCheckHours(updateFreqBox.hours[index]); }
            }
        }

        SettingsToggleRow {
            objectName: "autoInstallRow"
            visible: ZaloClient.updates.inAppUpdateSupported
            title: I18n.t("Tự động tải và cài bản mới", "Download and install updates automatically")
            subtitle: I18n.t("Tự tải, kiểm tra và cài đặt khi có bản mới",
                             "Automatically download, verify, and install new releases")
            checked: ZaloClient.updates.autoInstallUpdates
            onToggled: function(value: bool): void { ZaloClient.updates.setAutoInstallUpdates(value); }
        }
    }

    ColumnLayout {
        visible: ZaloClient.updates.canInAppUpdate
                 || ZaloClient.updates.updateInstalledRestartRequired
                 || ZaloClient.updates.updatingApp
                 || ZaloClient.updates.updateStatus !== ""
                 || ZaloClient.updates.updateManagedByStore
                 || (ZaloClient.updates.updateAvailable && (ZaloClient.updates.updateUrl !== "" || ZaloClient.updates.packageKind === "nix"))
        Layout.fillWidth: true
        spacing: Theme.dp(10)

        Flow {
            Layout.fillWidth: true
            spacing: Theme.dp(10)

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
                visible: ZaloClient.updates.updateAvailable && ZaloClient.updates.updateUrl !== "" && !ZaloClient.updates.updateInstalledRestartRequired
                variant: ZaloClient.updates.canInAppUpdate ? "secondary" : "tonal"
                iconName: ZaloClient.updates.canInAppUpdate ? "open_external" : "download"
                text: ZaloClient.updates.canInAppUpdate
                      ? I18n.t("Trang phát hành", "Release page")
                      : I18n.t("Tải bản mới", "Download update")
                onClicked: ZaloClient.links.openExternalUrl(ZaloClient.updates.updateUrl)
            }
        }

        Rectangle {
            id: updateProgressTrack
            visible: ZaloClient.updates.updatingApp
            Layout.fillWidth: true
            Layout.preferredHeight: 6
            radius: height / 2
            color: ThemeManager.hoverColor

            Rectangle {
                anchors.left: updateProgressTrack.left
                anchors.top: updateProgressTrack.top
                anchors.bottom: updateProgressTrack.bottom
                width: updateProgressTrack.width * Math.max(0.0, Math.min(1.0, ZaloClient.updates.updateProgress))
                radius: height / 2
                color: Theme.zaloBlue
            }
        }

        ZText {
            visible: ZaloClient.updates.updateStatus !== ""
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: ZaloClient.updates.updateStatus
            font.pixelSize: Theme.fontSmall
            font.weight: ZaloClient.updates.updateAvailable ? Font.DemiBold : Font.Normal
            color: ZaloClient.updates.updateAvailable ? Theme.linkColor : ThemeManager.secondaryTextColor
        }

        ZNote {
            objectName: "updateStoreNote"
            visible: ZaloClient.updates.updateManagedByStore
            text: I18n.t("Bản cài từ Snap Store hoặc Flathub sẽ tự cập nhật qua cửa hàng",
                         "Snap Store and Flathub builds update via the store")
        }

        ZCaption {
            visible: ZaloClient.updates.updateAvailable && ZaloClient.updates.packageKind === "nix"
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: I18n.t("Cập nhật bản Nix bằng nix flake update",
                         "Update Nix builds with nix flake update")
        }
    }

    Flow {
        Layout.fillWidth: true
        spacing: Theme.dp(10)

        ZButton {
            variant: "secondary"
            iconName: "open_external"
            text: I18n.t("Nhật ký thay đổi", "Changelog")
            onClicked: ZaloClient.links.openExternalUrl("https://github.com/cpfriend1721994/zalos/releases")
        }

        ZButton {
            variant: "secondary"
            iconName: "globe"
            text: "GitHub"
            onClicked: ZaloClient.links.openExternalUrl("https://github.com/cpfriend1721994/zalos")
        }

        ZButton {
            variant: "secondary"
            iconName: "help"
            text: I18n.t("Báo lỗi", "Report issue")
            onClicked: ZaloClient.links.openExternalUrl("https://github.com/cpfriend1721994/zalos/issues")
        }
    }
}
