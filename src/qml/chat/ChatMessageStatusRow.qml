pragma ComponentBehavior: Bound
import QtQuick
import Zalos

MessageFooterItem {
    id: root
    required property bool lastInGroup
    required property bool showStatus
    required property bool mine
    required property string time
    required property real ts
    required property list<string> seenUids
    required property list<string> seenAvatars
    required property string status
    required property string messageType
    required property string text
    required property string msgId
    readonly property bool resendShown: root.statusText !== "" && root.status === "failed" && root.mine
                                        && root.messageType === "text" && root.text !== ""

    signal seenDetailsRequested(var uids)

    function statusLabel(status: string): string {
        if (status === "sending") return I18n.t("Đang gửi", "Sending");
        if (status === "seen") return I18n.t("Đã xem", "Seen");
        if (status === "failed") return I18n.t("Gửi lỗi", "Failed");
        return I18n.t("Đã gửi", "Sent");
    }

    timeText: root.lastInGroup ? root.time : ""
    seenSlot: root.mine && ZaloClient.currentConversationIsGroup
    seenCount: root.seenSlot ? root.seenUids.length : 0
    statusText: {
        if (!root.showStatus || (ZaloClient.currentConversationIsGroup && root.seenUids.length > 0)) return "";
        if (root.status === "failed" && root.mine && root.messageType === "text" && root.text !== "")
            return root.statusLabel(root.status) + " " + I18n.t("Gửi lại", "Resend");
        return root.statusLabel(root.status);
    }
    statusDrawn: !root.resendShown
    statusColor: root.status === "failed" ? Theme.badgeRed
                 : root.status === "seen" ? Theme.zaloBlue : ThemeManager.secondaryTextColor

    Loader {
        active: root.timeHovered || root.seenCount > 0 || root.resendShown
        anchors.fill: root
        sourceComponent: Item {
            id: extras

            Loader {
                width: root.timeWidth
                height: extras.height
                active: root.timeHovered
                sourceComponent: ZTip {
                    shown: true
                    openDelay: 300
                    text: TextUtils.fullTimestamp(root.ts, root.time)
                }
            }

            Loader {
                x: root.seenX
                y: Math.round((extras.height - height) / 2)
                active: root.seenCount > 0
                sourceComponent: Item {
                    id: groupSeenBox
                    readonly property int uidCount: root.seenCount
                    implicitWidth: groupSeenRow.implicitWidth
                    implicitHeight: Theme.dp(16)
                    function avatarAt(index: int): string {
                        if (index < 0 || index >= root.seenAvatars.length) return "";
                        return root.seenAvatars[root.seenAvatars.length - 1 - index];
                    }

                    Row {
                        id: groupSeenRow
                        spacing: -Theme.dp(6)
                        height: Theme.dp(16)

                        Repeater {
                            model: Math.min(4, groupSeenBox.uidCount)
                            delegate: Rectangle {
                                id: seenAvatarItem
                                required property int index
                                readonly property string avatarUrl: groupSeenBox.avatarAt(seenAvatarItem.index)
                                z: 10 - seenAvatarItem.index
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
                        onTapped: root.seenDetailsRequested(TextUtils.reversedTail(root.seenUids, groupSeenBox.uidCount))
                    }

                    ZLazyTip {
                        host: groupSeenBox
                        shown: groupSeenHover.hovered
                        openDelay: 200
                        text: groupSeenHover.hovered && groupSeenBox.uidCount > 0
                              ? I18n.t("Đã xem: ", "Seen by: ") + ZaloClient.seenNamesText(root.seenUids)
                              : ""
                    }
                }
            }

            Loader {
                x: root.statusX
                y: Math.round((extras.height - height) / 2)
                active: root.resendShown
                sourceComponent: Text {
                    objectName: "resendStatus"
                    textFormat: Text.StyledText
                    text: root.statusLabel(root.status) + " <a href=\"resend\">" + I18n.t("Gửi lại", "Resend") + "</a>"
                    linkColor: Theme.zaloBlue
                    onLinkActivated: ZaloClient.resendFailedText(root.msgId, root.text)
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                    color: Theme.badgeRed
                }
            }
        }
    }
}
