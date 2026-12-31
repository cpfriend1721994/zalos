pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZSurface {
    id: menu
    objectName: "callDeviceMenu"
    readonly property string systemDeviceLabel: I18n.t("Mặc định hệ thống", "System default")
    readonly property bool cameraShown: !!(ZaloClient.calls.isVideo && !ZaloClient.calls.capture.screenShareOn)
    implicitHeight: devCol.implicitHeight + Theme.dp24
    radius: Theme.dp8
    clip: true

    component DeviceSection: RowLayout {
        id: devSection
        property string iconName: ""
        property string labelText: ""
        Layout.fillWidth: true
        Layout.topMargin: Theme.dp6
        spacing: Theme.dp6
        ZIcon { name: devSection.iconName; size: 15; color: ThemeManager.secondaryTextColor }
        ZHint {
            Layout.fillWidth: true
            text: devSection.labelText
            font.weight: Font.DemiBold
        }
    }

    component DevicePicker: ZComboBox {
        id: devicePicker
        required property string kind
        required property string selectedId
        property string automaticLabel: menu.systemDeviceLabel
        readonly property list<string> automaticOnly: [devicePicker.automaticLabel]
        Layout.fillWidth: true
        measureLabels: false
        model: ZaloClient.calls.devices.revision >= 0 ? ZaloClient.calls.devices.labels(devicePicker.kind, devicePicker.automaticLabel)
                                                      : devicePicker.automaticOnly
        currentIndex: ZaloClient.calls.devices.indexOf(devicePicker.kind, devicePicker.selectedId)
        onActivated: function(index: int): void { ZaloClient.calls.devices.chooseAt(devicePicker.kind, index); }
    }

    Flickable {
        id: devFlick
        ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
        anchors.fill: menu
        anchors.margins: Theme.dp12
        contentHeight: devCol.implicitHeight
        clip: true

        ColumnLayout {
            id: devCol
            width: devFlick.width
            spacing: Theme.dp6

            DeviceSection {
                iconName: "mic"
                labelText: I18n.t("Micro", "Microphone")
            }

            DevicePicker {
                objectName: "callMicSelect"
                kind: "mic"
                selectedId: ZaloClient.calls.devices.selectedMicId
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Theme.dp4
                spacing: Theme.dp8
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
                spacing: Theme.dp8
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

            ZCaption {
                objectName: "callNoiseSuppressionHint"
                visible: !ZaloClient.calls.devices.noiseSuppressionAvailable
                Layout.fillWidth: true
                text: I18n.t("Không khử được tiếng ồn với thiết lập âm thanh hiện tại", "Noise suppression is not available with the current audio setup")
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Theme.dp4
                spacing: Theme.dp8
                ZCaption {
                    Layout.fillWidth: true
                    text: I18n.t("Âm lượng micro", "Microphone volume")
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
                height: Theme.dp4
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

            DevicePicker {
                objectName: "callSpeakerSelect"
                kind: "speaker"
                selectedId: ZaloClient.calls.devices.selectedSpeakerId
            }

            DeviceSection {
                visible: menu.cameraShown
                iconName: "video"
                labelText: I18n.t("Camera", "Camera")
            }

            DevicePicker {
                objectName: "callCameraSelect"
                visible: menu.cameraShown
                kind: "camera"
                selectedId: ZaloClient.calls.devices.selectedCameraId
                automaticLabel: I18n.t("Tự động (bỏ camera hồng ngoại)", "Automatic (skip IR camera)")
            }
        }
    }
}
