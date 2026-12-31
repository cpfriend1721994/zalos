pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    spacing: Theme.dp(12)

    SettingsGroupCard {
        objectName: "generalAppGroup"

        SettingChoice {
            setting: "languageRow"
            onPicked: function(choice: string): void { I18n.setLanguage(choice); }
        }
        SettingToggle { setting: "autostartToggle" }
        SettingToggle { setting: "startHiddenToggle" }
        SettingToggle { setting: "closeToTrayToggle" }
        SettingToggle { setting: "trayMonochromeToggle" }
        SettingToggle { setting: "customWindowFrameRow" }
    }

    SettingsGroupCard {
        objectName: "generalFoldersGroup"

        SettingsRow {
            objectName: "downloadFolderRow"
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

        SettingToggle {
            setting: "hardwareAccelerationToggle"
            subtitle: ZaloClient.render.accelerationFailed
                      ? I18n.t("Đã tự tắt vì gặp lỗi ở lần mở trước, có thể bật lại để thử",
                               "Turned off after failing last launch, turn it on to retry") : ""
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
            SettingsSegmentedBar {
                objectName: "renderBackendOptions"
                maxOptionWidth: Theme.dp(100)
                value: ZaloClient.render.backendChoice === "vulkan" ? "vulkan" : "opengl"
                onPicked: function(choice: string): void { ZaloClient.render.backendChoice = choice; }

                SettingsSegmentedOption {
                    objectName: "renderOpenGlOption"
                    value: "opengl"
                    label: "OpenGL"
                }

                SettingsSegmentedOption {
                    objectName: "renderVulkanOption"
                    value: "vulkan"
                    label: "Vulkan"
                    available: ZaloClient.render.vulkanSupport === 1
                    tip: renderBackendRow.vulkanTip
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
