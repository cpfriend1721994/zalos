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

    function noteText(): string {
        switch (block.translationState) {
        case "loading": return I18n.t("Đang dịch…", "Translating…");
        case "done": return block.sourceName !== ""
                ? I18n.t("Dịch từ " + block.sourceName + " · Google", "Translated from " + block.sourceName + " · Google")
                : I18n.t("Dịch bởi Google", "Translated by Google");
        case "same": return I18n.t("Tin này đã là " + block.targetName, "This message is already in " + block.targetName);
        case "nothing": return I18n.t("Tin này không có gì để dịch", "Nothing to translate in this message");
        case "toolong": return I18n.t("Tin này quá dài để dịch", "This message is too long to translate");
        case "limited": return I18n.t("Google đang giới hạn lượt dịch, vui lòng thử lại sau", "Google is limiting translations, please try again later");
        case "offline": return I18n.t("Chưa dịch được, vui lòng kiểm tra kết nối mạng", "Couldn't translate, please check your connection");
        default: return I18n.t("Chưa dịch được", "Couldn't translate");
        }
    }

    spacing: Theme.dp(4)

    Rectangle {
        antialiasing: true
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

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
        text: block.noteText()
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
            onClicked: ZaloClient.openExternalUrl(ZaloClient.translator.webUrl(block.sourceText))
        }
        ZLinkText {
            objectName: "translationHide"
            text: block.translationState === "loading" ? I18n.t("Hủy", "Cancel") : I18n.t("Ẩn", "Hide")
            onClicked: ZaloClient.translator.hide(block.msgId)
        }
    }
}
