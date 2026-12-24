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
        subtitle: I18n.t("Ngôn ngữ hiển thị của ứng dụng", "App display language")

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
        subtitle: I18n.t("Tự mở Zalos khi đăng nhập máy tính",
                         "Open Zalos automatically at sign-in")
        checked: ZaloClient.autostart.enabled
        onToggled: function(value: bool): void { ZaloClient.autostart.enabled = value; }
    }

    SettingsToggleRow {
        visible: ZaloClient.trayAvailable
        title: I18n.t("Khởi động thu nhỏ vào khay hệ thống", "Start minimized to the system tray")
        subtitle: I18n.t("Chạy nền ở khay hệ thống, không hiện cửa sổ khi tự khởi động",
                         "Run in the tray without showing the window on auto-start")
        checked: ZaloClient.settings.startHiddenInTray
        onToggled: function(value: bool): void { ZaloClient.settings.startHiddenInTray = value; }
    }

    SettingsToggleRow {
        visible: ZaloClient.trayAvailable
        title: I18n.t("Đóng cửa sổ thì thu nhỏ vào khay", "Closing the window keeps it in the tray")
        subtitle: I18n.t("Ẩn cửa sổ thay vì thoát; thoát hẳn bằng " + generalTab.quitShortcut + " hoặc khay hệ thống",
                         "Hide window instead of quitting; quit via " + generalTab.quitShortcut + " or tray menu")
        checked: ZaloClient.settings.closeToTray
        onToggled: function(value: bool): void { ZaloClient.settings.closeToTray = value; }
    }

    SettingsToggleRow {
        visible: ZaloClient.trayAvailable
        title: I18n.t("Biểu tượng khay đơn sắc", "Monochrome tray icon")
        subtitle: I18n.t("Biểu tượng khay một màu theo thanh trạng thái (trắng/đen)",
                         "Single-color tray icon matching the panel (white/black)")
        checked: ZaloClient.settings.trayMonochrome
        onToggled: function(value: bool): void { ZaloClient.settings.trayMonochrome = value; }
    }

    SettingsRow {
        objectName: "downloadFolderRow"
        title: I18n.t("Thư mục lưu tệp tải về", "Folder for downloaded files")
        subtitle: ZaloClient.files.directory
        ZButton {
            variant: "secondary"
            text: I18n.t("Đổi…", "Change…")
            onClicked: downloadFolderPicker.open()
        }
        ZButton {
            objectName: "openDownloadsButton"
            variant: "secondary"
            text: I18n.t("Mở thư mục", "Open folder")
            onClicked: {
                if (!ZaloClient.storage.openDownloadsFolder())
                    ZaloClient.showNotice(I18n.t("Không mở được thư mục tải về.", "Couldn't open the downloads folder."));
            }
        }
        ZFilePicker {
            id: downloadFolderPicker
            title: I18n.t("Chọn thư mục lưu tệp", "Choose a folder for downloads")
            fileMode: ZFilePicker.SelectFolder
            currentFile: "file://" + ZaloClient.files.directory
            onAccepted: ZaloClient.files.setDirectory(TextUtils.urlText(selectedFile))
        }
    }

    SettingsRow {
        objectName: "recordingsFolderRow"
        title: I18n.t("Ghi âm cuộc gọi", "Call recordings")
        subtitle: I18n.t("Mở thư mục để nghe lại hoặc xóa", "Open the folder to listen or delete")
        ZButton {
            variant: "secondary"
            text: I18n.t("Mở thư mục", "Open folder")
            onClicked: {
                if (!ZaloClient.calls.openRecordingsFolder())
                    ZaloClient.showNotice(I18n.t("Không mở được thư mục ghi âm.", "Couldn't open the recordings folder."));
            }
        }
    }

    SettingsToggleRow {
        title: I18n.t("Tăng tốc phần cứng (GPU)", "Hardware acceleration (GPU)")
        subtitle: I18n.t("Tự quay về chế độ thường nếu card đồ họa gặp lỗi",
                         "Falls back to normal mode automatically if graphics fail")
        checked: ZaloClient.render.hardwareAcceleration
        onToggled: function(value: bool): void { ZaloClient.render.hardwareAcceleration = value; }
    }

    SettingsRow {
        id: renderBackendRow
        objectName: "renderBackendRow"
        readonly property bool wantProbe: ZaloClient.render.hardwareAcceleration
        onWantProbeChanged: if (renderBackendRow.wantProbe) ZaloClient.render.probeVulkanSupport()
        Component.onCompleted: if (renderBackendRow.wantProbe) ZaloClient.render.probeVulkanSupport()
        readonly property string vulkanTip: {
            if (ZaloClient.render.vulkanSupport === 1) return "";
            if (ZaloClient.render.vulkanSupport === 0) return I18n.t("Đang kiểm tra Vulkan…", "Checking for Vulkan…");
            switch (ZaloClient.render.vulkanIssue) {
            case 1: return I18n.t("Máy thiếu thư viện Vulkan (libvulkan.so.1), hãy cài gói vulkan-loader hoặc libvulkan1 rồi mở lại Cài đặt",
                                  "The Vulkan library (libvulkan.so.1) is missing; install vulkan-loader or libvulkan1, then reopen Settings");
            case 2: return I18n.t("Máy thiếu driver Vulkan cho card đồ họa, hãy cài driver (ví dụ gói mesa-vulkan-drivers) rồi mở lại Cài đặt",
                                  "The Vulkan driver for your graphics card is missing; install it (for example mesa-vulkan-drivers), then reopen Settings");
            case 3: return I18n.t("Card đồ họa của máy không hỗ trợ Vulkan", "Your graphics card doesn't support Vulkan");
            case 5: return I18n.t("Bản Zalos này không hỗ trợ Vulkan", "This build of Zalos doesn't support Vulkan");
            default: return I18n.t("Không kiểm tra được Vulkan trên máy này, hãy mở lại Cài đặt để thử lại",
                                   "Couldn't check for Vulkan on this computer; reopen Settings to try again");
            }
        }
        visible: ZaloClient.render.hardwareAcceleration
        title: I18n.t("Cách vẽ giao diện", "Rendering method")
        subtitle: I18n.t("OpenGL hợp với hầu hết máy", "OpenGL suits most computers")
        Row {
            objectName: "renderBackendOptions"
            spacing: Theme.dp(6)

            SettingsSegmentedOption {
                objectName: "renderOpenGlOption"
                width: Theme.dp(100)
                label: "OpenGL"
                selected: ZaloClient.render.backendChoice !== "vulkan"
                onChosen: ZaloClient.render.backendChoice = "opengl"
            }

            SettingsSegmentedOption {
                objectName: "renderVulkanOption"
                width: Theme.dp(100)
                label: "Vulkan"
                available: ZaloClient.render.vulkanSupport === 1
                tip: renderBackendRow.vulkanTip
                selected: ZaloClient.render.backendChoice === "vulkan"
                onChosen: ZaloClient.render.backendChoice = "vulkan"
            }
        }
    }

    Rectangle {
        visible: ZaloClient.render.accelerationFailed
        Layout.fillWidth: true
        id: gpuFailedCard
        implicitHeight: gpuFailedText.implicitHeight + 16
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor

        ZText {
            id: gpuFailedText
            anchors.left: gpuFailedCard.left
            anchors.right: gpuFailedCard.right
            anchors.verticalCenter: gpuFailedCard.verticalCenter
            anchors.margins: 12
            wrapMode: Text.WordWrap
            text: I18n.t("Tăng tốc phần cứng gặp lỗi ở lần mở trước nên đã tự tắt, bạn có thể bật lại để thử",
                         "Hardware acceleration failed last launch and was turned off; you can re-enable it to retry")
            font.pixelSize: Theme.fontSmall
        }
    }

    Rectangle {
        id: gpuRestartCard
        visible: ZaloClient.render.restartRequired
        Layout.fillWidth: true
        implicitHeight: gpuRestartRow.implicitHeight + 16
        radius: Theme.radiusMedium
        color: Theme.zaloBlueLight
        border.color: Theme.zaloBlue
        border.width: 1

        RowLayout {
            id: gpuRestartRow
            anchors.left: gpuRestartCard.left
            anchors.right: gpuRestartCard.right
            anchors.verticalCenter: gpuRestartCard.verticalCenter
            anchors.margins: 12
            spacing: 10

            ZText {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: I18n.t("Cần khởi động lại Zalos để áp dụng thay đổi về đồ họa",
                             "Restart Zalos to apply the graphics change")
                font.pixelSize: Theme.fontSmall
            }

            ZButton {
                variant: "primary"
                text: I18n.t("Khởi động lại ngay", "Restart now")
                onClicked: ZaloClient.restartApp()
            }
        }
    }

    ZText {
        visible: !ZaloClient.trayAvailable
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: I18n.t("Hệ thống không có khay hệ thống nên không thể thu nhỏ vào khay",
                     "No system tray available on this desktop")
        font.pixelSize: Theme.fontSmall
        color: ThemeManager.secondaryTextColor
    }
}
