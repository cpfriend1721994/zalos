pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

ZSurface {
    id: menu
    objectName: "callDeviceMenu"
    readonly property string systemDeviceLabel: I18n.t("Mặc định hệ thống", "System default")
    readonly property string autoCameraLabel: I18n.t("Tự động (bỏ camera hồng ngoại)", "Automatic (skip IR camera)")
    readonly property list<string> systemDeviceOnly: [menu.systemDeviceLabel]
    readonly property list<string> autoCameraOnly: [menu.autoCameraLabel]
    readonly property bool cameraShown: !!(ZaloClient.calls.isVideo && !ZaloClient.calls.capture.screenShareOn)
    implicitHeight: devCol.implicitHeight + Theme.dp(24)
    radius: Theme.dp(8)
    clip: true

    component DeviceSection: RowLayout {
        id: devSection
        property string iconName: ""
        property string labelText: ""
        Layout.fillWidth: true
        Layout.topMargin: Theme.dp(6)
        spacing: Theme.dp(6)
        ZIcon { name: devSection.iconName; size: 15; color: ThemeManager.secondaryTextColor }
        ZText {
            Layout.fillWidth: true
            text: devSection.labelText
            color: ThemeManager.secondaryTextColor
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
        }
    }

    Flickable {
        id: devFlick
        T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
        anchors.fill: menu
        anchors.margins: Theme.dp(12)
        contentHeight: devCol.implicitHeight
        clip: true

        ColumnLayout {
            id: devCol
            width: devFlick.width
            spacing: Theme.dp(6)

            DeviceSection {
                iconName: "mic"
                labelText: I18n.t("Micro", "Microphone")
            }

            ZComboBox {
                objectName: "callMicSelect"
                Layout.fillWidth: true
                measureLabels: false
                model: ZaloClient.calls.devices.revision >= 0 ? ZaloClient.calls.devices.labels("mic", menu.systemDeviceLabel) : menu.systemDeviceOnly
                currentIndex: ZaloClient.calls.devices.indexOf("mic", ZaloClient.calls.devices.selectedMicId)
                onActivated: function(index: int) { ZaloClient.calls.devices.selectAudioDevice("mic", ZaloClient.calls.devices.idAt("mic", index)); }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Theme.dp(4)
                spacing: Theme.dp(8)
                ZText {
                    Layout.fillWidth: true
                    text: I18n.t("Tự động điều chỉnh", "Automatic gain")
                    font.pixelSize: Theme.fontSmall
                }
                ZSwitch {
                    objectName: "callMicModeToggle"
                    checked: ZaloClient.calls.devices.micAutoGain
                    onToggled: function(value: bool) { ZaloClient.calls.devices.setMicAutoGain(value); }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(8)
                ZText {
                    Layout.fillWidth: true
                    text: I18n.t("Khử tiếng ồn", "Noise suppression")
                    font.pixelSize: Theme.fontSmall
                }
                ZSwitch {
                    objectName: "callNoiseSuppressionToggle"
                    enabled: ZaloClient.calls.devices.noiseSuppressionAvailable
                    checked: ZaloClient.calls.devices.noiseSuppressionAvailable && ZaloClient.calls.devices.noiseSuppression
                    onToggled: function(value: bool) { ZaloClient.calls.devices.setNoiseSuppression(value); }
                }
            }

            ZText {
                objectName: "callNoiseSuppressionHint"
                visible: !ZaloClient.calls.devices.noiseSuppressionAvailable
                Layout.fillWidth: true
                text: I18n.t("Không khử được tiếng ồn với thiết lập âm thanh hiện tại", "Noise suppression is not available with the current audio setup")
                wrapMode: Text.Wrap
                color: ThemeManager.secondaryTextColor
                font.pixelSize: Theme.fontCaption
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Theme.dp(4)
                spacing: Theme.dp(8)
                ZText {
                    Layout.fillWidth: true
                    text: I18n.t("Âm lượng micro", "Microphone volume")
                    color: ThemeManager.secondaryTextColor
                    font.pixelSize: Theme.fontCaption
                }
                ZText {
                    text: TextUtils.numberText(ZaloClient.calls.devices.micVolume) + "%"
                    font.pixelSize: Theme.fontCaption
                    font.weight: Font.DemiBold
                }
            }

            ZSlider {
                id: micVolumeSlider
                objectName: "callMicVolumeSlider"
                Layout.fillWidth: true
                from: 0
                to: 1
                stepSize: 0.01
                value: ZaloClient.calls.devices.micVolume / 100.0
                onMoved: { ZaloClient.calls.devices.setMicVolume(Math.round(micVolumeSlider.value * 100)); }
            }

            Rectangle {
                id: micMeterTrack
                Layout.fillWidth: true
                height: Theme.dp(4)
                radius: height / 2
                color: ThemeManager.controlBorderColor
                clip: true

                Rectangle {
                    id: micMeterFill
                    objectName: "callMicMeterFill"
                    height: micMeterTrack.height
                    readonly property int dbov: Math.max(0, Math.min(60, ZaloClient.calls.devices.micLevel))
                    width: Math.max(0, Math.min(1, (60 - micMeterFill.dbov) / 60.0)) * micMeterTrack.width
                    radius: height / 2
                    color: micMeterFill.dbov <= 9 ? ThemeManager.badgeColor : ThemeManager.successColor
                }
            }

            DeviceSection {
                iconName: "volume"
                labelText: I18n.t("Loa", "Speaker")
            }

            ZComboBox {
                objectName: "callSpeakerSelect"
                Layout.fillWidth: true
                measureLabels: false
                model: ZaloClient.calls.devices.revision >= 0 ? ZaloClient.calls.devices.labels("speaker", menu.systemDeviceLabel) : menu.systemDeviceOnly
                currentIndex: ZaloClient.calls.devices.indexOf("speaker", ZaloClient.calls.devices.selectedSpeakerId)
                onActivated: function(index: int) { ZaloClient.calls.devices.selectAudioDevice("speaker", ZaloClient.calls.devices.idAt("speaker", index)); }
            }

            DeviceSection {
                visible: menu.cameraShown
                iconName: "camera"
                labelText: I18n.t("Camera", "Camera")
            }

            ZComboBox {
                objectName: "callCameraSelect"
                visible: menu.cameraShown
                Layout.fillWidth: true
                measureLabels: false
                model: ZaloClient.calls.devices.revision >= 0 ? ZaloClient.calls.devices.labels("camera", menu.autoCameraLabel) : menu.autoCameraOnly
                currentIndex: ZaloClient.calls.devices.indexOf("camera", ZaloClient.calls.devices.selectedCameraId)
                onActivated: function(index: int) { ZaloClient.calls.devices.selectCameraDevice(ZaloClient.calls.devices.idAt("camera", index)); }
            }
        }
    }
}
