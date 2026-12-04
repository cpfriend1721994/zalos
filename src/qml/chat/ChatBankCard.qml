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

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(10)
        Rectangle {
            Layout.preferredWidth: Theme.dp(40)
            Layout.preferredHeight: Theme.dp(40)
            radius: width / 2
            color: Theme.zaloBlueLight
            ZIcon { anchors.centerIn: parent; name: "bank"; size: 20; color: Theme.zaloBlueTonalText }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    text: bankCardBox.bankName.length > 0 ? bankCardBox.bankName
                                                          : I18n.t("Thông tin chuyển khoản", "Bank transfer details")
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBodyLarge
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }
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
            }
            Text {
                textFormat: Text.PlainText
                visible: bankCardBox.accHolder.length > 0
                Layout.fillWidth: true
                text: bankCardBox.accHolder
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }
            Text {
                textFormat: Text.PlainText
                visible: bankCardBox.hasDetails
                Layout.fillWidth: true
                text: bankCardBox.accNum
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSubtitle
                font.weight: Font.Bold
                color: Theme.zaloBlueTonalText
                elide: Text.ElideRight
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

    Rectangle {
        visible: bankCardBox.hasDetails
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(30)
        radius: Theme.dp(6)
        color: copyBankMouse.containsMouse ? Theme.zaloBlueHover : Theme.zaloBlueLight
        RowLayout {
            anchors.centerIn: parent
            spacing: 6
            ZIcon {
                name: "copy"
                size: 14
                color: copyBankMouse.containsMouse ? "#FFFFFF" : Theme.zaloBlueTonalText
            }
            Text {
                text: I18n.t("Sao chép số tài khoản", "Copy account number")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                font.weight: Font.DemiBold
                color: copyBankMouse.containsMouse ? "#FFFFFF" : Theme.zaloBlueTonalText
            }
        }
        MouseArea {
            id: copyBankMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                ZaloClient.copyText(bankCardBox.accNum);
                ZaloClient.showNotice(I18n.t("Đã sao chép số tài khoản", "Account number copied"));
            }
        }
    }
}
