pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: bankChipBar
    objectName: "bankChip"
    required property int bin
    required property string bankName
    required property string accountNumber
    required property bool canSend
    signal sendRequested()
    signal saveRequested()
    implicitHeight: bankRow.implicitHeight + Theme.dp(14)

    Rectangle {
        anchors.fill: bankChipBar
        radius: Theme.dp(10)
        color: Theme.zaloBlueLight
        visible: !ThemeManager.isDarkMode
    }

    Rectangle {
        anchors.fill: bankChipBar
        radius: Theme.dp(10)
        color: Theme.zaloBlue
        opacity: 0.16
        visible: ThemeManager.isDarkMode
    }

    Rectangle {
        anchors.fill: bankChipBar
        radius: Theme.dp(10)
        color: "transparent"
        border.color: ThemeManager.controlBorderColor
        border.width: 1
    }

    RowLayout {
        id: bankRow
        anchors.fill: bankChipBar
        anchors.leftMargin: Theme.dp(12)
        anchors.rightMargin: Theme.dp(8)
        spacing: Theme.dp(10)

        BankLogoImage {
            bin: bankChipBar.bin
            logoHeight: Theme.dp(22)
            Layout.alignment: Qt.AlignVCenter
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 0
            ZText {
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: bankChipBar.bankName !== "" ? bankChipBar.bankName
                                                  : I18n.t("Chưa rõ ngân hàng", "Bank not recognised")
                font.pixelSize: Theme.fontCaption
                font.weight: Font.DemiBold
                color: Theme.zaloBlueTonalText
            }
            ZText {
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: bankChipBar.accountNumber
                font.weight: Font.Bold
            }
        }

        ZButton {
            objectName: "bankChipSend"
            variant: "primary"
            iconName: "send"
            enabled: bankChipBar.canSend
            text: I18n.t("Gửi thẻ", "Send card")
            onClicked: bankChipBar.sendRequested()
        }
        ZButton {
            objectName: "bankChipSave"
            variant: "secondary"
            text: I18n.t("Lưu tài khoản", "Save account")
            onClicked: bankChipBar.saveRequested()
        }
    }
}
