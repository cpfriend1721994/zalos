pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ChatNoteBlock {
    id: block
    objectName: "transcriptBlock"
    part: "transcript"
    required property string msgId
    required property string voiceUrl
    required property string transcriptState

    isDone: block.transcriptState === "done"
    readonly property bool canRetry: block.transcriptState === "failed" || block.transcriptState === "timeout"
                                     || block.transcriptState === "limited"
    bodyText: block.isDone ? ZaloClient.voiceTranscriber.textOf(block.msgId) : ""
    readonly property bool isPartial: block.isDone && ZaloClient.voiceTranscriber.isPartial(block.msgId)
    readonly property string errorDetail: block.transcriptState === "failed" ? ZaloClient.voiceTranscriber.errorOf(block.msgId) : ""

    noteText: ZaloClient.voiceTranscriber.noteText(block.transcriptState, block.isPartial, block.errorDetail,
                                                   I18n.currentLanguage === "en")

    ZLinkText {
        objectName: "transcriptCopy"
        visible: block.isDone
        text: I18n.t("Sao chép", "Copy")
        onClicked: ZaloClient.copyText(block.bodyText)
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
