pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: contactCard
    property var extra
    property string mediaUrl
    property string text
    readonly property string uid: JsonField.str(contactCard.extra, "uid")
    readonly property string phone: JsonField.str(contactCard.extra, "phone")
    spacing: 8
    Item {
        Layout.fillWidth: true
        implicitHeight: contactHeaderRow.implicitHeight
        RowLayout {
            id: contactHeaderRow
            anchors.fill: parent
            spacing: 10
            ZAvatar {
                size: 48
                avatarUrl: contactCard.mediaUrl
                name: contactCard.text
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    text: contactCard.text
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSubtitle
                    font.weight: Font.DemiBold
                    color: contactHeaderMouse.containsMouse && contactCard.uid.length > 0
                           ? Theme.zaloBlue : ThemeManager.textColor
                }
                Text {
                    Layout.fillWidth: true
                    text: contactCard.phone.length > 0 ? contactCard.phone
                          : (JsonField.flag(contactCard.extra, "official") ? I18n.t("Official Account", "Official Account")
                                                  : I18n.t("Danh thiếp Zalo", "Zalo contact card"))
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                    color: ThemeManager.secondaryTextColor
                }
            }
        }
        MouseArea {
            id: contactHeaderMouse
            anchors.fill: parent
            enabled: contactCard.uid.length > 0
            hoverEnabled: true
            cursorShape: contactCard.uid.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: if (contactCard.uid.length > 0) ZaloClient.viewProfile(contactCard.uid)
        }
    }
    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: ThemeManager.dividerColor }
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        ZButton {
            Layout.fillWidth: true
            variant: "primary"
            enabled: contactCard.uid.length > 0 && contactCard.uid !== ZaloClient.myUid
            text: I18n.t("Nhắn tin", "Message")
            onClicked: ZaloClient.openConversationWithContact(contactCard.uid, contactCard.text, contactCard.mediaUrl)
        }
        ZButton {
            Layout.fillWidth: true
            variant: "secondary"
            enabled: contactCard.uid.length > 0
            text: I18n.t("Xem hồ sơ", "View profile")
            onClicked: ZaloClient.viewProfile(contactCard.uid)
        }
    }
}
