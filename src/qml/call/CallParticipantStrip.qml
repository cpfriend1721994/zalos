pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Row {
    id: strip
    readonly property int maxShown: 6
    clip: true
    spacing: 12
    visible: !!(ZaloClient.calls.isGroup && ZaloClient.calls.groupMembers.length > 0)

    Repeater {
        model: Math.min(strip.maxShown, ZaloClient.calls.groupMembers.length)
        delegate: Column {
            id: partCol
            required property int index
            readonly property CallMemberView member: ZaloClient.calls.groupMembers[partCol.index]
            readonly property string avatar: partCol.member ? partCol.member.avatar : ""
            readonly property string name: partCol.member ? partCol.member.name : ""
            readonly property string lastWord: partCol.member ? partCol.member.lastWord : ""
            readonly property string memberState: partCol.member ? partCol.member.state : ""
            readonly property bool muted: partCol.member ? partCol.member.muted : false
            spacing: Theme.dp(4)
            Item {
                id: memberAvatarBox
                width: Theme.dp(48)
                height: Theme.dp(48)
                anchors.horizontalCenter: partCol.horizontalCenter
                ZAvatar {
                    anchors.fill: memberAvatarBox
                    size: 48
                    avatarUrl: partCol.avatar
                    name: partCol.name
                }
                Rectangle {
                    id: mutedBadge
                    visible: partCol.muted
                    width: Theme.dp(16)
                    height: Theme.dp(16)
                    radius: Theme.dp(8)
                    anchors.top: memberAvatarBox.top
                    anchors.right: memberAvatarBox.right
                    color: "#99000000"
                    ZIcon {
                        anchors.centerIn: mutedBadge
                        name: "mic_off"
                        size: 11
                        color: "#FFFFFF"
                    }
                }
                Rectangle {
                    width: Theme.dp(14)
                    height: Theme.dp(14)
                    radius: Theme.dp(7)
                    anchors.bottom: memberAvatarBox.bottom
                    anchors.right: memberAvatarBox.right
                    color: partCol.memberState === "incall" ? "#34C759" : (partCol.memberState === "calling" || partCol.memberState === "ringing" ? "#FF9500" : "#8E8E93")
                    border.width: 2
                    border.color: "#000000"
                }
            }
            ZText {
                anchors.horizontalCenter: partCol.horizontalCenter
                text: partCol.lastWord
                font.pixelSize: Theme.fontCaption
                color: "#FFFFFF"
                elide: Text.ElideRight
                width: 56
                horizontalAlignment: Text.AlignHCenter
            }
            ZText {
                visible: partCol.memberState !== "incall"
                anchors.horizontalCenter: partCol.horizontalCenter
                text: I18n.t("Chưa vào", "Not joined")
                font.pixelSize: Theme.fontSmall
                color: "#FF9500"
                width: 56
                horizontalAlignment: Text.AlignHCenter
            }
        }
    }
}
