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

    function noteText(): string {
        switch (block.transcriptState) {
        case "loading": return I18n.t("Đang chuyển thành văn bản…", "Converting to text…");
        case "done": return block.isPartial
                ? I18n.t("Zalo chỉ trả về một phần nội dung", "Zalo returned only part of the text")
                : I18n.t("Chuyển thành văn bản bởi Zalo", "Converted to text by Zalo");
        case "empty": return I18n.t("Không nhận ra lời nói trong tin nhắn thoại này", "No speech was recognized in this voice message");
        case "missing": return I18n.t("Không chuyển được vì Zalo không còn giữ tin nhắn thoại này",
                                      "Can't convert because Zalo no longer keeps this voice message");
        case "limited": return I18n.t("Bạn đã chuyển quá nhiều tin nhắn thoại, vui lòng thử lại sau",
                                      "You've converted too many voice messages, please try again later");
        case "timeout": return I18n.t("Zalo chưa trả về kết quả, vui lòng thử lại", "Zalo hasn't returned a result, please try again");
        case "unavailable": return I18n.t("Zalo chưa hỗ trợ chuyển thành văn bản cho tài khoản này",
                                          "Zalo doesn't offer voice to text for this account yet");
        default: return block.errorDetail !== ""
                ? I18n.t("Không thể chuyển tin nhắn thoại thành văn bản: ", "Can't convert voice message to text: ") + block.errorDetail
                : I18n.t("Không thể chuyển tin nhắn thoại thành văn bản", "Can't convert voice message to text");
        }
    }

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
