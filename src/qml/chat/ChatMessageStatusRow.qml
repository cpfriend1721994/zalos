pragma ComponentBehavior: Bound
import QtQuick
import Zalos

MessageFooterItem {
    id: root
    required property string time
    required property real ts
    required property list<string> seenUids
    required property list<string> seenAvatars
    required property string statusLabel
    required property bool resendShown
    required property bool cancelShown
    readonly property bool actionShown: root.resendShown || root.cancelShown

    signal seenDetailsRequested(var uids)
    signal resendRequested()
    signal cancelRequested()

    statusDrawn: !root.actionShown

    Loader {
        active: root.timeHovered || root.seenCount > 0 || root.actionShown
        anchors.fill: root
        sourceComponent: Item {
            id: extras

            Loader {
                width: root.timeWidth
                height: extras.height
                active: root.timeHovered
                sourceComponent: Item {
                    id: timeTipArea

                    ZLazyTip {
                        host: timeTipArea
                        shown: true
                        openDelay: 300
                        text: TextUtils.fullTimestamp(root.ts, root.time)
                    }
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
                    implicitHeight: Theme.dp16
                    function avatarAt(index: int): string {
                        if (index < 0 || index >= root.seenAvatars.length) return "";
                        return root.seenAvatars[root.seenAvatars.length - 1 - index];
                    }

                    Row {
                        id: groupSeenRow
                        spacing: -Theme.dp6
                        height: Theme.dp16

                        Repeater {
                            model: Math.min(4, groupSeenBox.uidCount)
                            delegate: ZAvatar {
                                id: seenAvatarItem
                                required property int index
                                z: 10 - seenAvatarItem.index
                                size: 16
                                avatarUrl: groupSeenBox.avatarAt(seenAvatarItem.index)
                            }
                        }

                        Rectangle {
                            visible: groupSeenBox.uidCount > 4
                            z: 20
                            width: Theme.dp16
                            height: Theme.dp16
                            radius: width / 2
                            color: ThemeManager.cardBackgroundColor
                            ZText {
                                anchors.centerIn: parent
                                text: "+" + Math.max(0, groupSeenBox.uidCount - 4)
                                font.pixelSize: Theme.fontBadge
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
                active: root.actionShown
                sourceComponent: Text {
                    objectName: "resendStatus"
                    textFormat: Text.StyledText
                    text: root.statusLabel + " <a href=\"action\">"
                          + (root.resendShown ? I18n.t("Gửi lại", "Resend") : I18n.t("Hủy", "Cancel")) + "</a>"
                    linkColor: Theme.linkColor
                    onLinkActivated: {
                        if (root.resendShown) root.resendRequested();
                        else root.cancelRequested();
                    }
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    color: root.statusColor
                }
            }
        }
    }
}
