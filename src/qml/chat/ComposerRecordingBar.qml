pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: recordingBar
    required property bool animate
    color: ThemeManager.chatChromeColor
    MouseArea { anchors.fill: recordingBar }
    RowLayout {
        anchors.fill: recordingBar
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 12
        Rectangle {
            width: 12
            height: 12
            radius: 6
            color: Theme.badgeRed
            SequentialAnimation on opacity {
                running: ZaloClient.voiceRecorder.recording && recordingBar.animate
                loops: Animation.Infinite
                NumberAnimation { to: 0.25; duration: 600 }
                NumberAnimation { to: 1.0; duration: 600 }
            }
        }
        ZText {
            id: recordingText
            Layout.fillWidth: true
            readonly property int secs: Math.floor(ZaloClient.voiceRecorder.durationMs / 1000)
            text: I18n.t("Đang ghi âm ", "Recording ") + Math.floor(recordingText.secs / 60) + ":" + (recordingText.secs % 60 < 10 ? "0" : "") + (recordingText.secs % 60)
                  + I18n.t(" · tối đa 5 phút", " · up to 5 minutes")
            font.pixelSize: Theme.fontBodyLarge
        }
        ZButton {
            variant: "secondary"
            text: I18n.t("Hủy", "Cancel")
            onClicked: ZaloClient.voiceRecorder.cancel()
        }
        ZButton {
            text: I18n.t("Gửi", "Send")
            onClicked: ZaloClient.voiceRecorder.stop()
        }
    }
}
