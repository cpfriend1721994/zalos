pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

RowLayout {
    id: profileFooter
    required property bool isEditing
    signal reportRequested()
    signal blockRequested()
    signal unfriendRequested()

    component ProfileFooterButton: Rectangle {
        id: footerBtn
        property string iconName: ""
        property string label: ""
        property string tooltipText: ""
        property color textColor: ThemeManager.textColor
        property color iconColor: ThemeManager.secondaryTextColor
        property color hoverBg: ThemeManager.inputFillHoverColor
        signal clicked()
        readonly property real contentWidth: Theme.dp(14) + Theme.dp(5) + footerLabel.implicitWidth + Theme.dp(20)

        Layout.fillWidth: true
        Layout.minimumWidth: footerBtn.contentWidth
        Layout.preferredWidth: footerBtn.contentWidth
        Layout.preferredHeight: Theme.dp(32)
        radius: Theme.radiusSmall
        color: footerBtnMouse.containsMouse ? footerBtn.hoverBg : ThemeManager.inputFillColor
        Behavior on color { ColorAnimation { duration: 100 } }
        Accessible.role: Accessible.Button
        Accessible.name: footerBtn.tooltipText !== "" ? footerBtn.tooltipText : footerBtn.label
        Accessible.onPressAction: footerBtn.clicked()

        Row {
            id: buttonRow
            anchors.centerIn: parent
            spacing: Theme.dp(5)
            ZIcon {
                anchors.verticalCenter: buttonRow.verticalCenter
                name: footerBtn.iconName
                size: 14
                color: footerBtn.iconColor
            }
            ZText {
                id: footerLabel
                anchors.verticalCenter: buttonRow.verticalCenter
                width: Math.min(implicitWidth, footerBtn.width - Theme.dp(14) - Theme.dp(5) - Theme.dp(16))
                elide: Text.ElideRight
                text: footerBtn.label
                font.pixelSize: Theme.fontSmall
                font.weight: Font.Medium
                color: footerBtn.textColor
            }
        }

        MouseArea {
            id: footerBtnMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: footerBtn.clicked()
        }

        ZTip {
            shown: footerBtnMouse.containsMouse && footerBtn.tooltipText !== ""
            openDelay: 400
            text: footerBtn.tooltipText
        }
    }

    visible: !profileFooter.isEditing && !ZaloClient.profileIsSelf
    Layout.fillWidth: true
    spacing: Theme.dp(6)

    ProfileFooterButton {
        objectName: "profileReportAbuse"
        visible: ZaloClient.isLoggedIn && !ZaloClient.profileIsSelf && !ZaloClient.profileIsOfficial
                 && ZaloClient.profileUserId !== ZaloClient.myCloudId
        iconName: "flag"
        label: I18n.t("Báo cáo", "Report")
        tooltipText: I18n.t("Báo cáo vi phạm", "Report abuse")
        onClicked: profileFooter.reportRequested()
    }

    ProfileFooterButton {
        objectName: "profileBlockUser"
        iconName: ZaloClient.profileIsBlocked ? "check" : "block"
        iconColor: ZaloClient.profileIsBlocked ? Theme.onlineGreen : ThemeManager.secondaryTextColor
        textColor: ZaloClient.profileIsBlocked ? Theme.onlineGreen : ThemeManager.textColor
        label: ZaloClient.profileIsBlocked ? I18n.t("Bỏ chặn", "Unblock") : I18n.t("Chặn", "Block")
        tooltipText: ZaloClient.profileIsBlocked
                     ? I18n.t("Bỏ chặn người này", "Unblock user")
                     : I18n.t("Chặn người này", "Block user")
        onClicked: {
            if (ZaloClient.profileIsBlocked) {
                ZaloClient.blockList.unblock(ZaloClient.profileUserId);
            } else {
                profileFooter.blockRequested();
            }
        }
    }

    ProfileFooterButton {
        objectName: "profileFeedBlock"
        visible: ZaloClient.isLoggedIn && ZaloClient.profileIsFriend && !ZaloClient.profileIsSelf
                 && ZaloClient.profileUserId !== ZaloClient.myCloudId
        iconName: ZaloClient.profileFeedBlocked ? "check" : "block"
        iconColor: ZaloClient.profileFeedBlocked ? Theme.onlineGreen : ThemeManager.secondaryTextColor
        label: ZaloClient.profileFeedBlocked
               ? I18n.t("Hiện nhật ký", "Show diary")
               : I18n.t("Ẩn nhật ký", "Hide diary")
        tooltipText: ZaloClient.profileFeedBlocked
                     ? I18n.t("Cho người này xem lại nhật ký của bạn", "Let this person view your diary again")
                     : I18n.t("Không cho người này xem nhật ký của bạn", "Stop this person from viewing your diary")
        onClicked: ZaloClient.setProfileFeedBlocked(!ZaloClient.profileFeedBlocked)
    }

    ProfileFooterButton {
        objectName: "profileRemoveFriend"
        visible: !ZaloClient.profileIsSelf && ZaloClient.profileIsFriend
        iconName: "group_remove"
        iconColor: Theme.badgeRed
        textColor: Theme.badgeRed
        hoverBg: ThemeManager.errorBackgroundColor
        label: I18n.t("Xóa bạn", "Unfriend")
        tooltipText: I18n.t("Xóa khỏi danh sách bạn bè", "Remove friend")
        onClicked: profileFooter.unfriendRequested()
    }
}
