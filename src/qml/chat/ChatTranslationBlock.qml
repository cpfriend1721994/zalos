pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ChatNoteBlock {
    id: block
    objectName: "translationBlock"
    part: "translation"
    required property string msgId
    required property string sourceText
    required property string translationState

    isDone: block.translationState === "done"
    readonly property bool canRetry: block.translationState === "limited" || block.translationState === "failed"
                                     || block.translationState === "offline"
    readonly property bool canOpenWeb: block.canRetry || block.translationState === "toolong"
    bodyText: block.isDone ? ZaloClient.translator.textOf(block.msgId) : ""
    readonly property string sourceName: block.isDone
        ? ZaloClient.translator.languageName(ZaloClient.translator.sourceOf(block.msgId), I18n.currentLanguage === "en") : ""
    readonly property string targetName: ZaloClient.translator.languageName(ZaloClient.translator.targetLanguage, I18n.currentLanguage === "en")

    noteText: ZaloClient.translator.noteText(block.translationState, block.sourceName, block.targetName,
                                             I18n.currentLanguage === "en")

    ZLinkText {
        objectName: "translationRetry"
        visible: block.canRetry
        text: I18n.t("Thử lại", "Try again")
        onClicked: ZaloClient.translator.translate(block.msgId, block.sourceText)
    }
    ZLinkText {
        objectName: "translationOpenWeb"
        visible: block.canOpenWeb
        text: I18n.t("Mở Google Dịch", "Open Google Translate")
        onClicked: ZaloClient.links.openExternalUrl(ZaloClient.translator.webUrl(block.sourceText))
    }
    ZLinkText {
        objectName: "translationHide"
        text: block.translationState === "loading" ? I18n.t("Hủy", "Cancel") : I18n.t("Ẩn", "Hide")
        onClicked: ZaloClient.translator.hide(block.msgId)
    }
}
