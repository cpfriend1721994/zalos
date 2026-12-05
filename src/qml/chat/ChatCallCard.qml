pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

RowLayout {
    id: card
    property var extra
    property bool isCall
    property string text
    property string time: ""
    spacing: 10
    Rectangle {
        Layout.preferredWidth: Theme.dp(32)
        Layout.preferredHeight: Theme.dp(32)
        radius: width / 2
        color: card.isCall && card.extra.missed ? Theme.badgeRed : ThemeManager.hoverColor
        ZIcon {
            anchors.centerIn: parent
            name: card.isCall && card.extra.video ? "video" : "phone"
            size: 16
            color: card.isCall && card.extra.missed ? "#FFFFFF" : ThemeManager.textColor
        }
    }
    ColumnLayout {
        spacing: 0
        Text {
            textFormat: Text.PlainText
            text: card.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBodyLarge
            font.weight: Font.DemiBold
            color: card.isCall && card.extra.missed ? Theme.badgeRed : ThemeManager.textColor
        }
        Text {
            textFormat: Text.PlainText
            visible: text.length > 0
            text: card.isCall ? [card.time, card.extra.duration || ""].filter(function (p) { return p.length > 0; }).join(" · ") : ""
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
        }
    }
    Rectangle {
        visible: !ZaloClient.currentConversationIsGroup || card.extra.group === true
        Layout.leftMargin: 6
        Layout.preferredHeight: 28
        Layout.preferredWidth: callBackText.implicitWidth + 20
        radius: 14
        color: callBackMouse.containsMouse ? Theme.zaloBlueLight : ThemeManager.hoverColor
        Text {
            id: callBackText
            anchors.centerIn: parent
            text: I18n.t("Gọi lại", "Call back")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            color: Theme.zaloBlueTonalText
        }
        MouseArea {
            id: callBackMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                if (card.extra.group === true) ZaloClient.ui.openGroupCallPicker(ZaloClient.currentConversationId);
                else if (card.extra.video) ZaloClient.startVideoCall();
                else ZaloClient.startVoiceCall();
            }
        }
    }
}
