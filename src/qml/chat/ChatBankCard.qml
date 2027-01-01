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
    readonly property real qrEdge: bankQr.size > 0 ? Math.min(Theme.dp(88), Math.max(Theme.dp(76), detailsCol.implicitHeight)) : 0
    implicitWidth: Math.max(Theme.dp(300),
                            (bankCardBox.qrEdge > 0 ? bankCardBox.qrEdge + Theme.dp10 : 0)
                            + Math.max(Math.ceil(headerMetrics.advanceWidth)
                                       + (bankCardBox.binBank > 0 ? Math.ceil(binMetrics.advanceWidth) + Theme.dp14 : 0),
                                       Math.ceil(holderMetrics.advanceWidth),
                                       Math.ceil(accNumMetrics.advanceWidth) + Theme.dp34)
                            + Theme.dp8)
    TextMetrics {
        id: headerMetrics
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBody
        font.weight: Font.DemiBold
        text: bankCardBox.headerLabel
    }
    TextMetrics {
        id: binMetrics
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBadge
        text: bankCardBox.binBank > 0 ? "BIN " + bankCardBox.binBank : ""
    }
    TextMetrics {
        id: holderMetrics
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        text: bankCardBox.accHolder
    }
    TextMetrics {
        id: accNumMetrics
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontTitle
        font.weight: Font.DemiBold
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
        spacing: Theme.dp10

        ZQrCode {
            objectName: "bankCardQr"
            visible: bankQr.size > 0
            zoomable: true
            zoomCaption: I18n.t("Quét mã để chuyển khoản.", "Scan to transfer.")
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: bankCardBox.qrEdge
            qr: bankQr
        }

        ColumnLayout {
            id: detailsCol
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: 4

            RowLayout {
                id: bankNameRow
                Layout.fillWidth: true
                spacing: Theme.dp6
                ZText {
                    id: bankNameLabel
                    objectName: "bankCardName"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    Layout.maximumWidth: bankNameLabel.implicitWidth
                    text: bankCardBox.headerLabel
                    elide: Text.ElideRight
                    font.weight: Font.DemiBold
                }
                Item {
                    Layout.fillWidth: true
                }
                Rectangle {
                    id: binBadge
                    objectName: "bankCardBin"
                    visible: bankCardBox.binBank > 0
                    Layout.alignment: Qt.AlignVCenter
                    radius: Theme.dp4
                    color: ThemeManager.hoverColor
                    implicitWidth: binLbl.implicitWidth + Theme.dp8
                    implicitHeight: binLbl.implicitHeight + Theme.dp4
                    ZText {
                        id: binLbl
                        anchors.centerIn: binBadge
                        text: "BIN " + bankCardBox.binBank
                        font.pixelSize: Theme.fontBadge
                        color: ThemeManager.secondaryTextColor
                    }
                }
                HoverHandler {
                    id: bankNameHover
                }
                ZLazyTip {
                    host: bankNameRow
                    shown: bankNameHover.hovered
                    openDelay: 350
                    text: bankCardBox.accHolder !== ""
                          ? (bankCardBox.fullBankName + " (" + bankCardBox.accHolder + ")")
                          : bankCardBox.fullBankName
                }
            }

            ZHint {
                objectName: "bankCardHolder"
                visible: bankCardBox.hasDetails && bankCardBox.accHolder !== ""
                Layout.fillWidth: true
                text: bankCardBox.accHolder
                elide: Text.ElideRight
            }

            RowLayout {
                visible: bankCardBox.hasDetails
                Layout.fillWidth: true
                spacing: 4
                ZText {
                    Layout.fillWidth: true
                    text: bankCardBox.accNum
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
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
            ZHint {
                visible: !bankCardBox.hasDetails
                Layout.fillWidth: true
                text: bankCardBox.isBankCard ? bankCardBox.extra.bankDesc : ""
                wrapMode: Text.Wrap
            }
        }
    }
}
