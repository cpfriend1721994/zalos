pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: generalTab
    spacing: 14
    readonly property string quitShortcut: ZaloClient.shortcuts.primaryText("app.quit") || "Ctrl+Q"

    function chooseLanguage(code: string): void {
        ZaloClient.setAppLanguage(code);
        I18n.setLanguage(code);
    }

    SettingsSectionTitle { text: I18n.t("Cài đặt chung", "General settings") }

    SettingsRow {
        objectName: "languageRow"
        title: I18n.t("Ngôn ngữ", "Language")
        subtitle: I18n.t("Chọn ngôn ngữ hiển thị cho ứng dụng", "Choose the display language for the app")

        Row {
            objectName: "languageOptions"
            spacing: Theme.dp(6)

            SettingsSegmentedOption {
                objectName: "languageOptionVi"
                width: Theme.dp(120)
                label: "Tiếng Việt"
                selected: I18n.currentLanguage === "vi"
                onChosen: generalTab.chooseLanguage("vi")
            }

            SettingsSegmentedOption {
                objectName: "languageOptionEn"
                width: Theme.dp(120)
                label: "English"
                selected: I18n.currentLanguage === "en"
                onChosen: generalTab.chooseLanguage("en")
            }
        }
    }

    SettingsToggleRow {
        title: I18n.t("Khởi động cùng hệ thống", "Start with the system")
        subtitle: I18n.t("Tự mở Zalos khi bạn đăng nhập vào máy tính",
                         "Open Zalos automatically when you sign in to the computer")
        checked: ZaloClient.startWithSystem
        onToggled: (value) => ZaloClient.startWithSystem = value
    }

    SettingsToggleRow {
        visible: ZaloClient.trayAvailable
        title: I18n.t("Khởi động thu nhỏ vào khay hệ thống", "Start minimized to the system tray")
        subtitle: I18n.t("Khi khởi động cùng hệ thống, Zalos chạy nền ở khay hệ thống, không hiện cửa sổ",
                         "When started with the system, Zalos runs in the tray without showing its window")
        checked: ZaloClient.startHiddenInTray
        onToggled: (value) => ZaloClient.startHiddenInTray = value
    }

    SettingsToggleRow {
        visible: ZaloClient.trayAvailable
        title: I18n.t("Đóng cửa sổ thì thu nhỏ vào khay", "Closing the window keeps it in the tray")
        subtitle: I18n.t("Nút đóng chỉ ẩn cửa sổ, Zalos vẫn nhận tin nhắn; thoát hẳn bằng " + generalTab.quitShortcut + " hoặc menu khay hệ thống",
                         "The close button only hides the window and Zalos keeps receiving messages; quit with " + generalTab.quitShortcut + " or the tray menu")
        checked: ZaloClient.closeToTray
        onToggled: (value) => ZaloClient.closeToTray = value
    }

    SettingsToggleRow {
        visible: ZaloClient.trayAvailable
        title: I18n.t("Biểu tượng khay đơn sắc", "Monochrome tray icon")
        subtitle: I18n.t("Vẽ biểu tượng khay hệ thống một màu theo thanh trạng thái: trắng khi giao diện tối, đen khi giao diện sáng",
                         "Draws the system tray icon in one colour that matches the panel: white in dark mode, black in light mode")
        checked: ZaloClient.trayMonochrome
        onToggled: (value) => ZaloClient.trayMonochrome = value
    }

    SettingsRow {
        objectName: "downloadFolderRow"
        title: I18n.t("Thư mục lưu tệp tải về", "Folder for downloaded files")
        subtitle: ZaloClient.downloadDirectory
        ZButton {
            variant: "secondary"
            text: I18n.t("Đổi…", "Change…")
            onClicked: downloadFolderPicker.open()
        }
        ZFilePicker {
            id: downloadFolderPicker
            title: I18n.t("Chọn thư mục lưu tệp", "Choose a folder for downloads")
            fileMode: ZFilePicker.SelectFolder
            currentFile: "file://" + ZaloClient.downloadDirectory
            onAccepted: ZaloClient.setDownloadDirectory(TextUtils.urlText(selectedFile))
        }
    }

    SettingsToggleRow {
        title: I18n.t("Tăng tốc phần cứng (GPU)", "Hardware acceleration (GPU)")
        subtitle: I18n.t("Mặc định tắt để chạy ổn định trên mọi máy. Nếu bật mà card đồ họa gặp lỗi, Zalos sẽ tự chuyển về chế độ thường (cần khởi động lại Zalos)",
                         "Off by default so Zalos runs reliably on every machine. If the graphics card fails after you turn it on, Zalos switches back automatically (requires restarting Zalos)")
        checked: ZaloClient.hardwareAcceleration
        onToggled: (value) => ZaloClient.hardwareAcceleration = value
    }

    SettingsRow {
        objectName: "renderBackendRow"
        readonly property bool wantProbe: ZaloClient.hardwareAcceleration
        onWantProbeChanged: if (wantProbe) ZaloClient.probeVulkanSupport()
        Component.onCompleted: if (wantProbe) ZaloClient.probeVulkanSupport()
        visible: ZaloClient.hardwareAcceleration && ZaloClient.vulkanSupport === 1
        title: I18n.t("Cách vẽ giao diện", "Rendering method")
        subtitle: I18n.t("Tự động là lựa chọn ổn định nhất. Vulkan có thể mượt hơn trên một số card đồ họa; nếu Zalos gặp sự cố khi vẽ bằng Vulkan, lần mở sau sẽ tự quay về OpenGL (cần khởi động lại Zalos)",
                         "Automatic is the most stable choice. Vulkan can be smoother on some graphics cards; if Zalos runs into a problem drawing with Vulkan, it switches back to OpenGL next time (requires restarting Zalos)")
        ZComboBox {
            id: renderBackendBox
            objectName: "renderBackendBox"
            readonly property list<string> keys: ["auto", "opengl", "vulkan"]
            readonly property list<var> labels: [I18n.t("Tự động", "Automatic"), "OpenGL", "Vulkan"]
            model: labels
            currentIndex: Math.max(0, keys.indexOf(ZaloClient.renderBackendChoice))
            onActivated: (index) => ZaloClient.renderBackendChoice = renderBackendBox.keys[index]
        }
    }

    Rectangle {
        visible: ZaloClient.hardwareAccelerationFailed
        Layout.fillWidth: true
        implicitHeight: gpuFailedText.implicitHeight + 16
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor
        border.color: ThemeManager.borderColor
        border.width: 1

        Text {
            textFormat: Text.PlainText
            id: gpuFailedText
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: 12
            wrapMode: Text.WordWrap
            text: I18n.t("Tăng tốc phần cứng không chạy được trên máy này ở lần mở trước nên Zalos đã tự tắt và chuyển về chế độ thường. Bạn có thể bật lại để thử.",
                         "Hardware acceleration did not work on this machine last time, so Zalos turned it off and switched back to normal mode. You can turn it on again to retry.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.textColor
        }
    }

    Rectangle {
        visible: ZaloClient.hardwareAccelerationRestartRequired
        Layout.fillWidth: true
        implicitHeight: gpuRestartRow.implicitHeight + 16
        radius: Theme.radiusMedium
        color: Theme.zaloBlueLight
        border.color: Theme.zaloBlue
        border.width: 1

        RowLayout {
            id: gpuRestartRow
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: 12
            spacing: 10

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: I18n.t("Cần khởi động lại Zalos để áp dụng thay đổi về đồ họa.",
                             "Restart Zalos to apply the graphics change.")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.textColor
            }

            ZButton {
                variant: "primary"
                text: I18n.t("Khởi động lại ngay", "Restart now")
                onClicked: ZaloClient.restartApp()
            }
        }
    }

    Text {
        textFormat: Text.PlainText
        visible: !ZaloClient.trayAvailable
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: I18n.t("Môi trường desktop này không có khay hệ thống nên không thể thu nhỏ Zalos vào khay.",
                     "This desktop has no system tray, so Zalos can't be minimized to it.")
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSmall
        color: ThemeManager.secondaryTextColor
    }
}
