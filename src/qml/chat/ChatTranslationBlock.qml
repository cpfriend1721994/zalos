pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: block
    objectName: "translationBlock"
    required property string msgId
    required property string sourceText
    required property string translationState
    required property real maxWidth

    readonly property bool isDone: block.translationState === "done"
    readonly property bool canRetry: block.translationState === "limited" || block.translationState === "failed"
                                     || block.translationState === "offline"
    readonly property bool canOpenWeb: block.canRetry || block.translationState === "toolong"
    readonly property string translatedText: block.isDone ? ZaloClient.translator.textOf(block.msgId) : ""
    readonly property string sourceName: block.isDone
        ? ZaloClient.translator.languageName(ZaloClient.translator.sourceOf(block.msgId), I18n.currentLanguage === "en") : ""
    readonly property string targetName: ZaloClient.translator.languageName(ZaloClient.translator.targetLanguage, I18n.currentLanguage === "en")

    spacing: Theme.dp(4)

    ZDivider {}

    ZText {
        objectName: "translationText"
        visible: block.isDone
        Layout.fillWidth: true
        Layout.maximumWidth: block.maxWidth
        text: block.translatedText
        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
        font.pixelSize: Theme.fontBodyLarge
    }

    ZText {
        objectName: "translationNote"
        Layout.fillWidth: true
        Layout.maximumWidth: block.maxWidth
        text: ZaloClient.translator.noteText(block.translationState, block.sourceName, block.targetName,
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
}
