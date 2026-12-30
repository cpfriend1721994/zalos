pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: block
    objectName: "transcriptBlock"
    required property string msgId
    required property string voiceUrl
    required property string transcriptState
    required property real maxWidth

    readonly property bool isDone: block.transcriptState === "done"
    readonly property bool canRetry: block.transcriptState === "failed" || block.transcriptState === "timeout"
                                     || block.transcriptState === "limited"
    readonly property string transcriptText: block.isDone ? ZaloClient.voiceTranscriber.textOf(block.msgId) : ""
    readonly property bool isPartial: block.isDone && ZaloClient.voiceTranscriber.isPartial(block.msgId)
    readonly property string errorDetail: block.transcriptState === "failed" ? ZaloClient.voiceTranscriber.errorOf(block.msgId) : ""

    spacing: Theme.dp(4)

    ZDivider {}

    ZText {
        objectName: "transcriptText"
        visible: block.isDone
        Layout.fillWidth: true
        Layout.maximumWidth: block.maxWidth
        text: block.transcriptText
        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
        font.pixelSize: Theme.fontBodyLarge
    }

    ZText {
        objectName: "transcriptNote"
        Layout.fillWidth: true
        Layout.maximumWidth: block.maxWidth
        text: ZaloClient.voiceTranscriber.noteText(block.transcriptState, block.isPartial, block.errorDetail,
                                                   I18n.currentLanguage === "en")
        wrapMode: Text.Wrap
        font.pixelSize: Theme.fontSmall
        color: ThemeManager.secondaryTextColor
    }

    Flow {
        Layout.fillWidth: true
        Layout.maximumWidth: block.maxWidth
        spacing: Theme.dp(12)

        ZLinkText {
            objectName: "transcriptCopy"
            visible: block.isDone
            text: I18n.t("Sao chép", "Copy")
            onClicked: ZaloClient.copyText(block.transcriptText)
        }
        ZLinkText {
            objectName: "transcriptRetry"
            visible: block.canRetry
            text: I18n.t("Thử lại", "Try again")
            onClicked: ZaloClient.voiceTranscriber.transcribe(block.msgId, block.voiceUrl)
        }
        ZLinkText {
            objectName: "transcriptHide"
            text: block.transcriptState === "loading" ? I18n.t("Hủy", "Cancel") : I18n.t("Ẩn", "Hide")
            onClicked: ZaloClient.voiceTranscriber.hide(block.msgId)
        }
    }
}
