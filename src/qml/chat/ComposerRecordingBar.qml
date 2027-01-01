pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: recordingBar
    required property bool animate
    readonly property bool asText: ZaloClient.dictation.asText
    readonly property bool roomy: recordingBar.width >= Theme.dp(560)
    objectName: "composerRecordingBar"
    color: ThemeManager.chatChromeColor
    MouseArea { anchors.fill: recordingBar }
    RowLayout {
        anchors.fill: recordingBar
        anchors.leftMargin: Theme.dp16
        anchors.rightMargin: Theme.dp16
        spacing: Theme.dp12
        Rectangle {
            Layout.preferredWidth: Theme.dp12
            Layout.preferredHeight: Theme.dp12
            radius: width / 2
            color: Theme.badgeRed
            SequentialAnimation on opacity {
                running: Theme.motion > 0 && ZaloClient.voiceRecorder.recording && recordingBar.animate
                loops: Animation.Infinite
                NumberAnimation { to: 0.25; duration: 600 }
                NumberAnimation { to: 1.0; duration: 600 }
            }
        }
        ZText {
            id: recordingText
            readonly property int secs: Math.floor(ZaloClient.voiceRecorder.durationMs / 1000)
            text: Math.floor(recordingText.secs / 60) + ":" + (recordingText.secs % 60 < 10 ? "0" : "") + (recordingText.secs % 60)
            font.pixelSize: Theme.fontBodyLarge
        }
        ZText {
            objectName: "recordingHint"
            Layout.fillWidth: true
            text: !recordingBar.roomy ? ""
                : (recordingBar.asText ? I18n.t("Xem lại trước khi gửi", "Check it before sending") : I18n.t("Tối đa 5 phút", "Up to 5 minutes"))
            color: ThemeManager.secondaryTextColor
            elide: Text.ElideRight
        }
        SettingsSegmentedBar {
            objectName: "recordingModeBar"
            visible: ZaloClient.voiceTranscriber.available
            SettingsSegmentedOption {
                id: voiceOption
                objectName: "recordingAsVoice"
                Layout.preferredWidth: recordingBar.roomy ? Theme.dp(112) : Theme.dp36
                label: I18n.t("Gửi bản ghi âm", "Send recording")
                icon: recordingBar.roomy ? "" : "mic"
                tip: recordingBar.roomy ? "" : voiceOption.label
                selected: !recordingBar.asText
                onChosen: ZaloClient.settings.voiceAsText = false
            }
            SettingsSegmentedOption {
                id: textOption
                objectName: "recordingAsText"
                Layout.preferredWidth: recordingBar.roomy ? Theme.dp(128) : Theme.dp36
                label: I18n.t("Gửi dạng văn bản", "Send as text")
                icon: recordingBar.roomy ? "" : "speech_to_text"
                tip: recordingBar.roomy ? "" : textOption.label
                selected: recordingBar.asText
                onChosen: ZaloClient.settings.voiceAsText = true
            }
        }
        ZButton {
            variant: "secondary"
            text: I18n.t("Hủy", "Cancel")
            onClicked: ZaloClient.dictation.cancel()
        }
        ZButton {
            objectName: "recordingDoneButton"
            text: recordingBar.asText ? I18n.t("Xong", "Done") : I18n.t("Gửi", "Send")
            onClicked: ZaloClient.dictation.finish()
        }
    }
}
