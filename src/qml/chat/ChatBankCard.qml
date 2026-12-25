pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: bankCardBox
    property MessageExtraView extra
    property bool isBankCard
    property string text
    spacing: 8
    readonly property string bankName: bankCardBox.isBankCard ? bankCardBox.extra.bankName : ""
    readonly property int binBank: bankCardBox.isBankCard ? bankCardBox.extra.bankBin : 0
    readonly property string accNum: bankCardBox.isBankCard ? bankCardBox.extra.bankAccount : ""
    readonly property string accHolder: bankCardBox.isBankCard ? bankCardBox.extra.bankHolder : ""
    readonly property bool hasDetails: accNum !== ""
    readonly property string shortBankName: {
        const fromDirectory = bankCardBox.binBank > 0 ? ZaloClient.bankDirectory.shortName(bankCardBox.binBank) : "";
        return fromDirectory !== "" ? fromDirectory : bankCardBox.bankName;
    }
    readonly property string fullBankName: {
        const fromDirectory = bankCardBox.binBank > 0 ? ZaloClient.bankDirectory.fullName(bankCardBox.binBank) : "";
        return fromDirectory !== "" ? fromDirectory : bankCardBox.bankName;
    }
    readonly property string headerLabel: bankCardBox.shortBankName !== ""
                                          ? bankCardBox.shortBankName
                                          : I18n.t("Thông tin chuyển khoản", "Bank transfer details")
    readonly property real qrEdge: bankQr.size > 0 ? Math.min(Theme.dp(84), Math.max(Theme.dp(64), detailsCol.implicitHeight)) : 0
    implicitWidth: Math.max(Theme.dp(300),
                            (bankCardBox.qrEdge > 0 ? bankCardBox.qrEdge + Theme.dp(10) : 0)
                            + Math.max(Math.ceil(headerMetrics.advanceWidth),
                                       Math.ceil(holderMetrics.advanceWidth),
                                       Math.ceil(accNumMetrics.advanceWidth) + Theme.dp(34))
                            + Theme.dp(8))
    TextMetrics {
        id: headerMetrics
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBodyLarge
        font.weight: Font.DemiBold
        text: bankCardBox.headerLabel
    }
    TextMetrics {
        id: holderMetrics
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSmall
        text: bankCardBox.accHolder
    }
    TextMetrics {
        id: accNumMetrics
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSubtitle
        font.weight: Font.Bold
        text: bankCardBox.accNum
    }
    BankQrView {
        id: bankQr
        bin: bankCardBox.binBank
        account: bankCardBox.accNum
        holder: bankCardBox.accHolder
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(10)

        ZQrCode {
            objectName: "bankCardQr"
            visible: bankQr.size > 0
            zoomable: true
            zoomCaption: I18n.t("Quét mã để chuyển khoản.", "Scan to transfer.")
            Layout.alignment: Qt.AlignTop
            implicitWidth: bankCardBox.qrEdge
            qr: bankQr
        }

        ColumnLayout {
            id: detailsCol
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
                    ZText {
                        id: binLbl
                        anchors.centerIn: parent
                        text: "BIN " + bankCardBox.binBank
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
                ZText {
                    Layout.fillWidth: true
                    text: bankCardBox.headerLabel
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontBodyLarge
                    font.weight: Font.DemiBold
                }
                HoverHandler {
                    id: bankNameHover
                }
                ZLazyTip {
                    host: bankNameRow
                    shown: bankNameHover.hovered || logoHover.hovered
                    openDelay: 350
                    text: bankCardBox.accHolder !== ""
                          ? (bankCardBox.fullBankName + " (" + bankCardBox.accHolder + ")")
                          : bankCardBox.fullBankName
                }
            }

            ZText {
                objectName: "bankCardHolder"
                visible: bankCardBox.hasDetails && bankCardBox.accHolder !== ""
                Layout.fillWidth: true
                text: bankCardBox.accHolder
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
                elide: Text.ElideRight
            }

            RowLayout {
                visible: bankCardBox.hasDetails
                Layout.fillWidth: true
                spacing: 4
                ZText {
                    Layout.fillWidth: true
                    text: bankCardBox.accNum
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
            ZText {
                visible: !bankCardBox.hasDetails && bankCardBox.text !== I18n.t("Thông tin chuyển khoản", "Bank transfer details")
                Layout.fillWidth: true
                text: bankCardBox.text
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }
            ZText {
                visible: !bankCardBox.hasDetails
                Layout.fillWidth: true
                text: bankCardBox.isBankCard ? bankCardBox.extra.bankDesc : ""
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }
        }
    }
}
