pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: bankCardBox
    property var extra
    property bool isBankCard
    property string text
    spacing: 8
    readonly property string bankName: (bankCardBox.isBankCard && bankCardBox.extra.bankName) ? String(bankCardBox.extra.bankName) : ""
    readonly property int binBank: (bankCardBox.isBankCard && bankCardBox.extra.binBank) ? Number(bankCardBox.extra.binBank) : 0
    readonly property string accNum: (bankCardBox.isBankCard && bankCardBox.extra.accountNumber) ? String(bankCardBox.extra.accountNumber) : ""
    readonly property string accHolder: (bankCardBox.isBankCard && bankCardBox.extra.accountHolder) ? String(bankCardBox.extra.accountHolder) : ""
    readonly property bool hasDetails: accNum.length > 0
    readonly property string shortBankName: {
        const fromDirectory = bankCardBox.binBank > 0 ? ZaloClient.bankDirectory.shortName(bankCardBox.binBank) : "";
        return fromDirectory.length > 0 ? fromDirectory : bankCardBox.bankName;
    }
    readonly property string fullBankName: {
        const fromDirectory = bankCardBox.binBank > 0 ? ZaloClient.bankDirectory.fullName(bankCardBox.binBank) : "";
        return fromDirectory.length > 0 ? fromDirectory : bankCardBox.bankName;
    }
    readonly property var qr: bankCardBox.hasDetails && bankCardBox.binBank > 0
                              ? ZaloClient.bankQrModules(bankCardBox.binBank, bankCardBox.accNum, bankCardBox.accHolder, 0, "")
                              : ({ size: 0, modules: [] })

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(10)

        ZQrCode {
            objectName: "bankCardQr"
            visible: bankCardBox.qr.size > 0
            zoomable: true
            zoomCaption: I18n.t("Quét mã để chuyển khoản.", "Scan to transfer.")
            Layout.alignment: Qt.AlignTop
            implicitWidth: Theme.dp(96)
            modules: bankCardBox.qr.modules
            dim: bankCardBox.qr.size
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            RowLayout {
                Layout.fillWidth: true
                Rectangle {
                    visible: bankCardBox.binBank > 0
                    radius: 4
                    color: ThemeManager.hoverColor
                    implicitWidth: binLbl.implicitWidth + 8
                    implicitHeight: binLbl.implicitHeight + 4
                    Text {
                        textFormat: Text.PlainText
                        id: binLbl
                        anchors.centerIn: parent
                        text: "BIN " + bankCardBox.binBank
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontTiny
                        color: ThemeManager.secondaryTextColor
                    }
                }
                Item {
                    Layout.fillWidth: true
                }
                BankLogoImage {
                    id: bankLogo
                    bin: bankCardBox.binBank
                    logoHeight: Theme.dp(18)
                    Layout.alignment: Qt.AlignRight | Qt.AlignTop
                    HoverHandler {
                        id: logoHover
                    }
                }
            }

            RowLayout {
                id: bankNameRow
                Layout.fillWidth: true
                spacing: 6
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    text: bankCardBox.shortBankName.length > 0 ? bankCardBox.shortBankName
                                                               : I18n.t("Thông tin chuyển khoản", "Bank transfer details")
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBodyLarge
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }
                HoverHandler {
                    id: bankNameHover
                }
                ZTip {
                    shown: bankNameHover.hovered || logoHover.hovered
                    openDelay: 350
                    text: bankCardBox.fullBankName
                }
            }

            RowLayout {
                visible: bankCardBox.hasDetails
                Layout.fillWidth: true
                spacing: 4
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    text: bankCardBox.accNum
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSubtitle
                    font.weight: Font.Bold
                    color: Theme.zaloBlueTonalText
                    elide: Text.ElideRight
                }
                ZIconButton {
                    Layout.alignment: Qt.AlignVCenter
                    iconName: "copy"
                    iconSize: 14
                    iconColor: Theme.zaloBlueTonalText
                    tooltip: I18n.t("Sao chép số tài khoản", "Copy account number")
                    onClicked: {
                        ZaloClient.copyText(bankCardBox.accNum);
                        ZaloClient.showNotice(I18n.t("Đã sao chép số tài khoản", "Account number copied"));
                    }
                }
            }
            Text {
                textFormat: Text.PlainText
                visible: bankCardBox.accHolder.length > 0 && bankCardBox.hasDetails
                Layout.fillWidth: true
                text: bankCardBox.accHolder
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }
            Text {
                textFormat: Text.PlainText
                visible: !bankCardBox.hasDetails && bankCardBox.text !== I18n.t("Thông tin chuyển khoản", "Bank transfer details")
                Layout.fillWidth: true
                text: bankCardBox.text
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                color: ThemeManager.textColor
            }
            Text {
                textFormat: Text.PlainText
                visible: !bankCardBox.hasDetails
                Layout.fillWidth: true
                text: bankCardBox.isBankCard ? (bankCardBox.extra.desc || "") : ""
                wrapMode: Text.Wrap
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }
        }
    }
}
