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
    readonly property string durationText: JsonField.str(card.extra, "duration")
    readonly property string callMeta: card.time.length > 0 && card.durationText.length > 0 ? card.time + " · " + card.durationText : card.time + card.durationText
    spacing: 10
    Rectangle {
        Layout.preferredWidth: Theme.dp(32)
        Layout.preferredHeight: Theme.dp(32)
        radius: width / 2
        color: card.isCall && JsonField.flag(card.extra, "missed") ? Theme.badgeRed : ThemeManager.hoverColor
        ZIcon {
            anchors.centerIn: parent
            name: card.isCall && (JsonField.flag(card.extra, "video") || ZaloClient.currentConversationIsGroup) ? "video" : "phone"
            size: 16
            color: card.isCall && JsonField.flag(card.extra, "missed") ? "#FFFFFF" : ThemeManager.textColor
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
            color: card.isCall && JsonField.flag(card.extra, "missed") ? Theme.badgeRed : ThemeManager.textColor
        }
        Text {
            textFormat: Text.PlainText
            visible: text.length > 0
            text: card.isCall ? card.callMeta : ""
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
        }
    }
    Rectangle {
        Layout.leftMargin: Theme.dp(6)
        Layout.preferredHeight: Theme.dp(28)
        Layout.preferredWidth: callBackText.implicitWidth + Theme.dp(20)
        radius: height / 2
        color: callBackMouse.containsMouse ? ThemeManager.inputFillHoverColor : ThemeManager.inputFillColor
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
                if (ZaloClient.currentConversationIsGroup || JsonField.flag(card.extra, "group")) ZaloClient.ui.openGroupCallPicker(ZaloClient.currentConversationId);
                else if (JsonField.flag(card.extra, "video")) ZaloClient.startVideoCall();
                else ZaloClient.startVoiceCall();
            }
        }
    }
    Rectangle {
        visible: JsonField.flag(card.extra, "joinable")
        Layout.leftMargin: Theme.dp(6)
        Layout.preferredHeight: Theme.dp(28)
        Layout.preferredWidth: joinText.implicitWidth + Theme.dp(20)
        radius: height / 2
        color: joinMouse.containsMouse ? ThemeManager.inputFillHoverColor : ThemeManager.inputFillColor
        Text {
            id: joinText
            anchors.centerIn: parent
            text: I18n.t("Tham gia", "Join")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            color: Theme.zaloBlueTonalText
        }
        MouseArea {
            id: joinMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: if (ZaloClient.calls) ZaloClient.calls.joinGroupCall(JsonField.str(card.extra, "callId"), ZaloClient.currentConversationId, JsonField.str(card.extra, "hostId"), ZaloClient.currentConversationName, ZaloClient.currentConversationAvatar, JsonField.flag(card.extra, "joinVideo"))
        }
    }
}
