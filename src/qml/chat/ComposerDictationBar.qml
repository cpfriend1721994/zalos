pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: dictationBar
    objectName: "composerDictationBar"
    readonly property bool failed: ZaloClient.dictation.state === "failed"
    color: ThemeManager.chatChromeColor
    MouseArea { anchors.fill: dictationBar }
    RowLayout {
        anchors.fill: dictationBar
        anchors.leftMargin: Theme.dp(16)
        anchors.rightMargin: Theme.dp(16)
        spacing: Theme.dp(12)
        ZBusyIndicator {
            visible: !dictationBar.failed
            Layout.preferredWidth: Theme.dp(20)
            Layout.preferredHeight: Theme.dp(20)
        }
        ZText {
            Layout.fillWidth: true
            text: dictationBar.failed ? ZaloClient.dictation.message
                                      : I18n.t("Đang chuyển lời nói thành chữ…", "Turning your speech into text…")
            font.pixelSize: Theme.fontBodyLarge
            elide: Text.ElideRight
        }
        ZButton {
            objectName: "dictationCancelButton"
            variant: "secondary"
            text: I18n.t("Hủy", "Cancel")
            onClicked: ZaloClient.dictation.cancel()
        }
        ZButton {
            objectName: "dictationRetryButton"
            visible: dictationBar.failed
            text: I18n.t("Thử lại", "Try again")
            onClicked: ZaloClient.dictation.retry()
        }
    }
}
