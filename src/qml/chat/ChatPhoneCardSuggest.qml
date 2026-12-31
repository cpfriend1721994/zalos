pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: phoneCardSuggest
    objectName: "phoneCardSuggest"
    signal sendRequested()
    radius: Theme.dp8
    color: ThemeManager.inputFillColor
    RowLayout {
        anchors.fill: phoneCardSuggest
        anchors.leftMargin: Theme.dp10
        anchors.rightMargin: Theme.dp6
        spacing: Theme.dp8
        ZAvatar {
            size: 32
            avatarUrl: ZaloClient.suggestions.phoneCardAvatar
            name: ZaloClient.suggestions.phoneCardName
        }
        ZText {
            Layout.fillWidth: true
            text: I18n.t("Gửi danh thiếp của ", "Send the contact card of ") + ZaloClient.suggestions.phoneCardName
            elide: Text.ElideRight
        }
        ZButton {
            objectName: "phoneCardSend"
            variant: "primary"
            iconName: "contact_card"
            text: I18n.t("Gửi", "Send")
            onClicked: phoneCardSuggest.sendRequested()
        }
        ZIconButton {
            objectName: "phoneCardDismiss"
            iconName: "close"
            tooltip: I18n.t("Bỏ qua", "Dismiss")
            onClicked: ZaloClient.suggestions.dismissPhoneCard()
        }
    }
}
