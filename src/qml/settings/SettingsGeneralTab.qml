pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: generalTab
    spacing: 12

    function chooseLanguage(code: string): void {
        ZaloClient.setAppLanguage(code);
        I18n.setLanguage(code);
    }

    SettingsSectionTitle {
        objectName: "settingsPageTitle"
        text: I18n.t("Cài đặt chung", "General")
    }

    SettingsGroupCard {
        objectName: "generalAppGroup"

        SettingsRow {
            objectName: "languageRow"
            grouped: true
            title: I18n.t("Ngôn ngữ", "Language")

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
            objectName: "autostartToggle"
            grouped: true
            title: I18n.t("Khởi động cùng hệ thống", "Start with the system")
            checked: ZaloClient.autostart.enabled
            onToggled: function(value: bool): void { ZaloClient.autostart.enabled = value; }
        }
        SettingsToggleRow {
            objectName: "startHiddenToggle"
            grouped: true
            visible: ZaloClient.trayAvailable && ZaloClient.autostart.enabled
            title: I18n.t("Khởi động ẩn trong khay hệ thống", "Start hidden in the system tray")
            checked: ZaloClient.settings.startHiddenInTray
            onToggled: function(value: bool): void { ZaloClient.settings.startHiddenInTray = value; }
        }
        SettingsToggleRow {
            objectName: "closeToTrayToggle"
            grouped: true
            visible: ZaloClient.trayAvailable
            title: I18n.t("Đóng cửa sổ thì thu nhỏ vào khay", "Closing the window keeps it in the tray")
            checked: ZaloClient.settings.closeToTray
            onToggled: function(value: bool): void { ZaloClient.settings.closeToTray = value; }
        }
        SettingsToggleRow {
            objectName: "trayMonochromeToggle"
            grouped: true
            visible: ZaloClient.trayAvailable
            title: I18n.t("Biểu tượng khay đơn sắc", "Monochrome tray icon")
            checked: ZaloClient.settings.trayMonochrome
            onToggled: function(value: bool): void { ZaloClient.settings.trayMonochrome = value; }
        }
        SettingsToggleRow {
            objectName: "customWindowFrameRow"
            grouped: true
            title: I18n.t("Dùng khung cửa sổ của Zalos", "Use Zalos window frame")
            checked: ZaloClient.settings.customWindowFrame
            onToggled: function(value: bool): void { ZaloClient.settings.customWindowFrame = value; }
        }
    }

    SettingsGroupCard {
        objectName: "generalFoldersGroup"

        SettingsRow {
            objectName: "downloadFolderRow"
            grouped: true
            title: I18n.t("Thư mục tải về", "Downloads folder")
            subtitle: ZaloClient.files.directory
            ZButton {
                variant: "secondary"
                text: I18n.t("Đổi…", "Change…")
                onClicked: downloadFolderPicker.open()
            }
            ZButton {
                objectName: "openDownloadsButton"
                variant: "secondary"
                text: I18n.t("Mở", "Open")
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
            grouped: true
            title: I18n.t("Bản ghi âm cuộc gọi", "Call recordings")
            ZButton {
                variant: "secondary"
                text: I18n.t("Mở", "Open")
                onClicked: {
                    if (!ZaloClient.calls.openRecordingsFolder())
                        ZaloClient.showNotice(I18n.t("Không mở được thư mục ghi âm.", "Couldn't open the recordings folder."));
                }
            }
        }
    }

    SettingsGroupCard {
        objectName: "generalGraphicsGroup"

        SettingsToggleRow {
            objectName: "hardwareAccelerationToggle"
            grouped: true
            title: I18n.t("Tăng tốc phần cứng (GPU)", "Hardware acceleration (GPU)")
            subtitle: ZaloClient.render.accelerationFailed
                      ? I18n.t("Đã tự tắt vì gặp lỗi ở lần mở trước, có thể bật lại để thử",
                               "Turned off after failing last launch, turn it on to retry") : ""
            checked: ZaloClient.render.hardwareAcceleration
            onToggled: function(value: bool): void { ZaloClient.render.hardwareAcceleration = value; }
        }
        SettingsRow {
            id: renderBackendRow
            objectName: "renderBackendRow"
            grouped: true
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
    }

    SettingsRestartCard {
        objectName: "generalRestartCard"
        visible: ZaloClient.render.restartRequired || ZaloClient.settings.windowFrameRestartRequired
        message: I18n.t("Cần khởi động lại Zalos để áp dụng thay đổi", "Restart Zalos to apply the change")
    }
}
