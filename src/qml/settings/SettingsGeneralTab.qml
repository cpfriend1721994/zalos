pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    spacing: Theme.dp12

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
        SettingToggle { setting: "screenshotKeyToggle" }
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
        SettingChoice {
            id: renderBackendRow
            setting: "renderBackendRow"
            readonly property bool wantProbe: ZaloClient.render.hardwareAcceleration
            onWantProbeChanged: if (renderBackendRow.wantProbe) ZaloClient.render.probeVulkanSupport()
            Component.onCompleted: if (renderBackendRow.wantProbe) ZaloClient.render.probeVulkanSupport()
        }
    }

    SettingsRestartCard {
        objectName: "generalRestartCard"
        visible: ZaloClient.render.restartRequired || ZaloClient.settings.windowFrameRestartRequired
        message: I18n.t("Cần khởi động lại Zalos để áp dụng thay đổi", "Restart Zalos to apply the change")
    }
}
