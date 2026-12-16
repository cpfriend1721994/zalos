pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: contactCard
    property MessageExtraView extra
    property string mediaUrl
    property string text
    readonly property string uid: contactCard.extra.contactUid
    readonly property string phone: contactCard.extra.contactPhone
    readonly property bool isSelf: contactCard.uid !== "" && contactCard.uid === ZaloClient.myUid
    property string coverUrl: ""
    readonly property bool hasCover: contactCard.coverUrl !== ""
    property string coverInkHex: ""
    readonly property bool lightText: !ThemeManager.isDarkMode
    readonly property color coverInk: contactCard.coverInkHex !== "" ? contactCard.coverInkHex : "#FFFFFF"
    readonly property color nameColor: contactCard.hasCover ? contactCard.coverInk
                                       : (contactCard.lightText ? Theme.textOnColor : ThemeManager.textColor)
    readonly property color subColor: contactCard.hasCover ? Qt.alpha(contactCard.coverInk, 0.85)
                                      : (contactCard.lightText ? Qt.alpha(Theme.textOnColor, 0.85) : ThemeManager.secondaryTextColor)

    function refreshTone(): void {
        contactCard.coverInkHex = contactCard.hasCover
            ? ZaloClient.coverInkFor(contactCard.coverUrl, Math.round(contactCard.width), Math.round(contactCard.height),
                                     0, 0, Math.round(contactCard.width), Math.round(Theme.dp(72)))
            : "";
    }

    function refreshCover(): void {
        contactCard.coverUrl = ZaloClient.userCover(contactCard.uid);
        contactCard.refreshTone();
    }

    Component.onCompleted: {
        contactCard.refreshCover();
        if (contactCard.uid !== "") ZaloClient.requestUserCover(contactCard.uid);
    }

    Connections {
        target: ZaloClient
        function onUserCoverChanged(userId: string): void {
            if (userId === contactCard.uid) contactCard.refreshCover();
        }
        function onCoverThumbReady(url: string): void {
            if (url === contactCard.coverUrl) contactCard.refreshTone();
        }
    }

    onWidthChanged: contactCard.refreshTone()
    onHeightChanged: contactCard.refreshTone()

    implicitWidth: Theme.dp(280)
    implicitHeight: Theme.dp(72) + buttonRow.implicitHeight + Theme.dp(26)
    radius: Theme.radiusLarge
    color: "transparent"
    border.width: 0
    clip: true

    Rectangle {
        anchors.fill: parent
        radius: contactCard.radius
        gradient: Gradient {
            GradientStop { position: 0.0; color: ThemeManager.isDarkMode ? ThemeManager.surfaceColor : Theme.zaloBlue }
            GradientStop { position: 1.0; color: ThemeManager.isDarkMode ? ThemeManager.cardBackgroundColor : Theme.zaloBlueHover }
        }
    }

    Loader {
        anchors.fill: parent
        active: contactCard.coverUrl !== ""
        sourceComponent: Component {
            Item {
                anchors.fill: parent

                ZRoundedImage {
                    anchors.fill: parent
                    radius: contactCard.radius
                    source: contactCard.coverUrl
                    fillMode: Image.PreserveAspectCrop
                    sourceSize.width: Theme.dp(600)
                }
            }
        }
    }

    Item {
        id: cardHeader
        anchors.left: contactCard.left
        anchors.right: contactCard.right
        anchors.top: contactCard.top
        height: Theme.dp(72)

        MouseArea {
            id: cardHeaderMouse
            anchors.fill: parent
            enabled: contactCard.uid !== ""
            cursorShape: contactCard.uid !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: ZaloClient.viewProfile(contactCard.uid)
        }

        Rectangle {
            anchors.centerIn: cardAvatar
            width: cardAvatar.width + Theme.dp(6)
            height: cardAvatar.height + Theme.dp(6)
            radius: width / 2
            color: ThemeManager.surfaceColor
        }

        ZAvatar {
            id: cardAvatar
            size: 48
            avatarUrl: contactCard.mediaUrl
            name: contactCard.text
            anchors.left: cardHeader.left
            anchors.leftMargin: Theme.dp(14)
            anchors.bottom: cardHeader.bottom
            anchors.bottomMargin: Theme.dp(12)
        }

        ZText {
            id: cardName
            anchors.left: cardAvatar.right
            anchors.leftMargin: Theme.dp(10)
            anchors.right: cardHeader.right
            anchors.rightMargin: Theme.dp(14)
            anchors.bottom: cardPhone.top
            anchors.bottomMargin: Theme.dp(2)
            text: contactCard.text
            elide: Text.ElideRight
            font.pixelSize: Theme.fontSubtitle
            font.weight: Font.DemiBold
            color: contactCard.nameColor
        }

        ZText {
            id: cardPhone
            anchors.left: cardAvatar.right
            anchors.leftMargin: Theme.dp(10)
            anchors.right: copyPhoneIcon.visible ? copyPhoneIcon.left : cardHeader.right
            anchors.rightMargin: Theme.dp(6)
            anchors.bottom: cardHeader.bottom
            anchors.bottomMargin: Theme.dp(12)
            text: contactCard.phone !== "" ? contactCard.phone
                  : (contactCard.extra.contactOfficial ? I18n.t("Official Account", "Official Account")
                                                       : I18n.t("Danh thiếp Zalo", "Zalo contact card"))
            elide: Text.ElideRight
            font.pixelSize: Theme.fontSmall
            color: contactCard.subColor
        }

        ZIcon {
            id: copyPhoneIcon
            visible: contactCard.phone !== ""
            anchors.right: cardHeader.right
            anchors.rightMargin: Theme.dp(14)
            anchors.bottom: cardHeader.bottom
            anchors.bottomMargin: Theme.dp(12)
            name: "copy"
            size: 14
            color: contactCard.subColor

            MouseArea {
                anchors.fill: parent
                anchors.margins: -Theme.dp(6)
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    ZaloClient.copyText(contactCard.phone);
                    ZaloClient.showNotice(I18n.t("Đã sao chép số điện thoại", "Phone number copied"));
                }
            }
        }
    }

    RowLayout {
        id: buttonRow
        anchors.left: contactCard.left
        anchors.right: contactCard.right
        anchors.top: cardHeader.bottom
        anchors.leftMargin: Theme.dp(14)
        anchors.rightMargin: Theme.dp(14)
        anchors.topMargin: Theme.dp(12)
        spacing: Theme.dp(8)

        ZButton {
            Layout.fillWidth: true
            objectName: "contactCardMessageButton"
            variant: "secondary"
            iconName: "chat"
            enabled: contactCard.uid !== "" && !contactCard.isSelf
            text: I18n.t("Nhắn tin", "Message")
            onClicked: ZaloClient.openConversationWithContact(contactCard.uid, contactCard.text, contactCard.mediaUrl)
        }

        ZButton {
            Layout.fillWidth: true
            objectName: "contactCardProfileButton"
            variant: "secondary"
            iconName: "user"
            enabled: contactCard.uid !== ""
            text: I18n.t("Xem hồ sơ", "View profile")
            onClicked: ZaloClient.viewProfile(contactCard.uid)
        }
    }
}
