pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: phoneCardSuggest
    objectName: "phoneCardSuggest"
    required property bool selectionMode
    signal sendRequested()
    Layout.fillWidth: true
    visible: ZaloClient.phoneCardUid !== "" && ZaloClient.composerLockReason === "" && !phoneCardSuggest.selectionMode
    Layout.preferredHeight: visible ? Theme.dp(48) : 0
    radius: Theme.dp(8)
    color: ThemeManager.inputFillColor
    RowLayout {
        anchors.fill: phoneCardSuggest
        anchors.leftMargin: Theme.dp(10)
        anchors.rightMargin: Theme.dp(6)
        spacing: Theme.dp(8)
        ZAvatar {
            size: 32
            avatarUrl: ZaloClient.phoneCardAvatar
            name: ZaloClient.phoneCardName
        }
        ZText {
            Layout.fillWidth: true
            text: I18n.t("Gửi danh thiếp của ", "Send the contact card of ") + ZaloClient.phoneCardName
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
            onClicked: ZaloClient.dismissPhoneCardSuggestion()
        }
    }
}
