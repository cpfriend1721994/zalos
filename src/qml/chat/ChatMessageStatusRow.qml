pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

RowLayout {
    id: root
    required property bool lastInGroup
    required property bool showStatus
    required property bool mine
    required property string time
    required property real ts
    required property list<string> seenUids
    required property string status
    required property string messageType
    required property string text
    required property string msgId

    signal seenDetailsRequested(var uids)

    function fullTimestamp(ts: real, fallback: string): string {
        if (ts && ts >= 946684800000) return TextUtils.formatLocalTime(ts, "HH:mm:ss dd/MM/yyyy");
        return fallback || "";
    }

    function statusLabel(status: string): string {
        if (status === "sending") return I18n.t("Đang gửi", "Sending");
        if (status === "seen") return I18n.t("Đã xem", "Seen");
        if (status === "failed") return I18n.t("Gửi lỗi", "Failed");
        return I18n.t("Đã gửi", "Sent");
    }

    spacing: 6
    ZText {
        id: messageTimeLabel
        visible: root.lastInGroup
        text: root.time
        font.pixelSize: Theme.fontSmall
        color: ThemeManager.secondaryTextColor

        MouseArea {
            id: timeHoverArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.ArrowCursor
        }

        ZLazyTip {
            host: messageTimeLabel
            shown: timeHoverArea.containsMouse && messageTimeLabel.text !== ""
            openDelay: 300
            text: timeHoverArea.containsMouse ? root.fullTimestamp(root.ts, root.time) : ""
        }
    }
    Loader {
        active: root.mine && ZaloClient.currentConversationIsGroup
        visible: active
        Layout.alignment: Qt.AlignVCenter
        Layout.preferredHeight: Theme.dp(16)
        sourceComponent: Component {
            Item {
                id: groupSeenBox
                readonly property bool seenActive: root.mine && ZaloClient.currentConversationIsGroup && root.seenUids.length > 0
                readonly property int uidCount: groupSeenBox.seenActive ? root.seenUids.length : 0
                visible: groupSeenBox.seenActive
                implicitWidth: groupSeenRow.implicitWidth
                implicitHeight: Theme.dp(16)
                function uidAt(index: int): string {
                    return root.seenUids[root.seenUids.length - 1 - index];
                }
                function reversedSeenUids(): var {
                    return TextUtils.reversedTail(root.seenUids, groupSeenBox.uidCount);
                }
                function seenTooltipText(): string {
                    if (groupSeenBox.uidCount === 0) return "";
                    let text = I18n.t("Đã xem: ", "Seen by: ");
                    for (let i = 0; i < groupSeenBox.uidCount; ++i) {
                        const uid = groupSeenBox.uidAt(i);
                        const name = ZaloClient.displayNameOf(uid);
                        text += (i > 0 ? ", " : "") + (name ? name : uid);
                    }
                    return text;
                }

                Row {
                    id: groupSeenRow
                    spacing: -Theme.dp(6)
                    height: Theme.dp(16)

                    Repeater {
                        model: Math.min(4, groupSeenBox.uidCount)
                        delegate: Rectangle {
                            id: seenAvatarItem
                            readonly property string uid: groupSeenBox.uidAt(seenAvatarItem.index) || ""
                            required property int index
                            readonly property string avatarUrl: ZaloClient.avatarOf(seenAvatarItem.uid)
                            z: 10 - index
                            width: Theme.dp(16)
                            height: Theme.dp(16)
                            radius: width / 2
                            color: ThemeManager.chatBubbleMine
                            border.color: ThemeManager.surfaceColor
                            border.width: 1
                            clip: true
                            Image {
                                anchors.fill: parent
                                source: seenAvatarItem.avatarUrl !== ""
                                    ? "image://avatar/" + TextUtils.urlEncode(seenAvatarItem.avatarUrl) : ""
                                sourceSize.width: 16
                                sourceSize.height: 16
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                            }
                            ZIcon {
                                anchors.centerIn: parent
                                visible: seenAvatarItem.avatarUrl === ""
                                name: "user"
                                size: 10
                                color: ThemeManager.textColor
                            }
                        }
                    }

                    Rectangle {
                        visible: groupSeenBox.uidCount > 4
                        z: 20
                        width: Theme.dp(16)
                        height: Theme.dp(16)
                        radius: width / 2
                        color: ThemeManager.hoverColor
                        border.color: ThemeManager.surfaceColor
                        border.width: 1
                        ZText {
                            anchors.centerIn: parent
                            text: "+" + Math.max(0, groupSeenBox.uidCount - 4)
                            font.pixelSize: Theme.fontMicro
                            font.weight: Font.DemiBold
                        }
                    }
                }

                HoverHandler {
                    id: groupSeenHover
                    cursorShape: Qt.PointingHandCursor
                }

                TapHandler {
                    onTapped: root.seenDetailsRequested(groupSeenBox.reversedSeenUids())
                }

                ZLazyTip {
                    host: groupSeenBox
                    shown: groupSeenHover.hovered
                    openDelay: 200
                    text: groupSeenHover.hovered ? groupSeenBox.seenTooltipText() : ""
                }
            }
        }
    }
    Text {
        textFormat: Text.StyledText
        visible: root.showStatus && (!ZaloClient.currentConversationIsGroup || !root.seenUids || root.seenUids.length === 0)
        text: root.status === "failed" && root.mine && root.messageType === "text" && root.text !== ""
              ? root.statusLabel(root.status) + "  <a href=\"resend\">" + I18n.t("Gửi lại", "Resend") + "</a>"
              : root.statusLabel(root.status)
        linkColor: Theme.zaloBlue
        onLinkActivated: ZaloClient.resendFailedText(root.msgId, root.text)
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSmall
        color: root.status === "failed" ? Theme.badgeRed
               : root.status === "seen" ? Theme.zaloBlue : ThemeManager.secondaryTextColor
    }
}
