pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

RowLayout {
    id: card
    property MessageExtraView extra
    property bool isCall
    property string text
    property string time: ""
    readonly property string durationText: card.extra.callDuration
    readonly property string callMeta: card.time !== "" && card.durationText !== "" ? card.time + " · " + card.durationText : card.time + card.durationText
    spacing: 10
    Rectangle {
        Layout.preferredWidth: Theme.dp(32)
        Layout.preferredHeight: Theme.dp(32)
        radius: width / 2
        color: card.isCall && card.extra.callMissed ? Theme.badgeRed : ThemeManager.hoverColor
        ZIcon {
            anchors.centerIn: parent
            name: card.isCall && (card.extra.callVideo || ZaloClient.currentConversationIsGroup) ? "video" : "phone"
            size: 16
            color: card.isCall && card.extra.callMissed ? "#FFFFFF" : ThemeManager.textColor
        }
    }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 0
        ZText {
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: card.text
            font.pixelSize: Theme.fontBodyLarge
            font.weight: Font.DemiBold
            color: card.isCall && card.extra.callMissed ? Theme.badgeRed : ThemeManager.textColor
        }
        ZText {
            Layout.fillWidth: true
            elide: Text.ElideRight
            visible: text !== ""
            text: card.isCall ? card.callMeta : ""
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
        }
    }
    ZButton {
        Layout.leftMargin: Theme.dp(6)
        variant: "chipAccent"
        text: I18n.t("Gọi lại", "Call back")
        onClicked: {
            if (ZaloClient.currentConversationIsGroup || card.extra.callGroup) ZaloClient.ui.openGroupCallPicker(ZaloClient.currentConversationId);
            else if (card.extra.callVideo) ZaloClient.startVideoCall();
            else ZaloClient.startVoiceCall();
        }
    }
    ZButton {
        visible: card.extra.callJoinable
        Layout.leftMargin: Theme.dp(6)
        variant: "chipAccent"
        text: I18n.t("Tham gia", "Join")
        onClicked: ZaloClient.calls.joinGroupCall(card.extra.callId, ZaloClient.currentConversationId, card.extra.callHostId, ZaloClient.currentConversationName, ZaloClient.currentConversationAvatar, card.extra.callJoinVideo)
    }
}
