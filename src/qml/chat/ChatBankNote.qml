pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: note
    objectName: "bankNote"
    required property string sourceText
    required property real maxWidth

    spacing: Theme.dp(4)

    BankNoteView {
        id: found
        directory: ZaloClient.bankDirectory
        text: note.sourceText
    }

    ZDivider {}

    Repeater {
        model: found.count
        delegate: ColumnLayout {
            id: accountRow
            required property int index
            readonly property BankAccountView account: found.at(accountRow.index)
            readonly property int bin: accountRow.account ? accountRow.account.bin : 0
            readonly property string bankName: accountRow.account ? accountRow.account.bankName : ""
            readonly property string number: accountRow.account ? accountRow.account.numAccBank : ""
            readonly property string holder: accountRow.account ? accountRow.account.nameAccBank : ""
            readonly property string summary: accountRow.bankName + " · " + accountRow.number
                                              + (accountRow.holder !== "" ? " · " + accountRow.holder : "")

            Layout.fillWidth: true
            spacing: Theme.dp(2)
            onNumberChanged: qrLoader.active = false

            ZText {
                objectName: "bankNoteText"
                Layout.fillWidth: true
                Layout.maximumWidth: note.maxWidth
                text: accountRow.summary
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }

            Flow {
                Layout.fillWidth: true
                Layout.maximumWidth: note.maxWidth
                spacing: Theme.dp(12)

                ZLinkText {
                    objectName: "bankNoteCopy"
                    text: I18n.t("Sao chép số", "Copy number")
                    onClicked: {
                        ZaloClient.copyText(accountRow.number);
                        ZaloClient.showNotice(I18n.t("Đã sao chép số tài khoản", "Account number copied"));
                    }
                }
                ZLinkText {
                    objectName: "bankNoteQr"
                    text: I18n.t("Mã QR", "QR code")
                    onClicked: qrLoader.active = true
                }
                ZLinkText {
                    objectName: "bankNoteSave"
                    text: I18n.t("Lưu", "Save")
                    onClicked: ZaloClient.ui.openBankAccounts(ZaloClient.chatController.bankPrefill(
                        note.sourceText, accountRow.bin, accountRow.bankName, accountRow.number, accountRow.holder))
                }
            }

            Loader {
                id: qrLoader
                active: false
                visible: false
                sourceComponent: ZQrPopup {
                    id: qrPopup
                    objectName: "bankNoteQrPopup"
                    readonly property BankQrView qr: BankQrView {
                        bin: accountRow.bin
                        account: accountRow.number
                        holder: accountRow.holder
                    }
                    imageUrl: qrPopup.qr.imageUrl
                    caption: I18n.t("Quét mã để chuyển khoản.", "Scan to transfer.")
                    detail: accountRow.summary
                    onClosed: qrLoader.active = false
                }
            }
        }
    }
}
