pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: card
    required property string query
    readonly property UserLookup lookup: ZaloClient.people.sidebar
    readonly property bool phoneQuery: ZaloClient.social.looksLikePhone(card.query)
    signal chatRequested(string uid, string name, string avatar)
    implicitHeight: lookupCardCol.implicitHeight + Theme.dp(20)
    radius: Theme.radiusMedium
    color: ThemeManager.cardBackgroundColor
    border.color: card.lookup.hasResult ? Theme.zaloBlue : "transparent"
    border.width: 1

    ColumnLayout {
        id: lookupCardCol
        anchors.left: card.left
        anchors.right: card.right
        anchors.verticalCenter: card.verticalCenter
        anchors.margins: Theme.dp(10)
        spacing: Theme.dp(8)

        RowLayout {
            visible: !card.lookup.hasResult && !card.lookup.busy
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            Rectangle {
                Layout.preferredWidth: Theme.dp(32)
                Layout.preferredHeight: Theme.dp(32)
                radius: width / 2
                color: Theme.zaloBlueLight

                ZIcon {
                    anchors.centerIn: parent
                    name: card.phoneQuery ? "phone" : "user"
                    size: 17
                    color: Theme.zaloBlueTonalText
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(1)

                ZText {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: card.phoneQuery
                          ? I18n.t("Tìm số điện thoại trên Zalo", "Find phone on Zalo")
                          : I18n.t("Tìm tên người dùng trên Zalo", "Find username on Zalo")
                    font.pixelSize: Theme.fontSmall
                    font.weight: Font.DemiBold
                }

                ZCaption {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: card.query
                }
            }

            ZButton {
                objectName: "sidebarLookupTriggerButton"
                variant: "tonal"
                implicitHeight: Theme.dp(28)
                text: I18n.t("Tìm", "Find")
                onClicked: card.lookup.find(card.query)
            }
        }

        RowLayout {
            visible: card.lookup.busy
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            ZBusyIndicator {
                Layout.preferredWidth: Theme.dp(20)
                Layout.preferredHeight: Theme.dp(20)
                running: card.lookup.busy && UiWindow.showing
            }

            ZHint {
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: I18n.t("Đang tìm trên Zalo…", "Searching on Zalo…")
            }
        }

        ZText {
            visible: card.lookup.error !== "" && !card.lookup.busy
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: card.lookup.error
            font.pixelSize: Theme.fontCaption
            color: Theme.badgeRed
        }

        RowLayout {
            visible: card.lookup.hasResult
            Layout.fillWidth: true
            spacing: Theme.dp(10)

            ZAvatar {
                size: 38
                avatarUrl: card.lookup.user.avatar
                name: card.lookup.user.name
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(2)

                ZText {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: card.lookup.user.name
                    font.weight: Font.DemiBold
                }

                ZCaption {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: card.lookup.user.isFriend
                          ? I18n.t("Bạn bè", "Friend")
                          : (card.lookup.user.subtitle !== ""
                             ? card.lookup.user.subtitle
                             : I18n.t("Người dùng Zalo", "Zalo user"))
                }
            }

            ZButton {
                variant: "primary"
                implicitHeight: Theme.dp(28)
                text: I18n.t("Nhắn tin", "Chat")
                onClicked: card.chatRequested(card.lookup.user.uid, card.lookup.user.name, card.lookup.user.avatar)
            }

            ZIconButton {
                iconName: "user"
                iconSize: 16
                tooltip: I18n.t("Xem hồ sơ", "View profile")
                onClicked: ZaloClient.viewProfile(card.lookup.user.uid)
            }
        }
    }
}
