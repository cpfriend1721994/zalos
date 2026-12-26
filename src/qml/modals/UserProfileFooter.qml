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

        ZLazyTip {
            host: footerBtn
            shown: footerBtnMouse.containsMouse && footerBtn.tooltipText !== ""
            openDelay: 400
            text: footerBtn.tooltipText
        }
    }

    visible: !profileFooter.isEditing && !ZaloClient.profile.isSelf
    Layout.fillWidth: true
    spacing: Theme.dp(6)

    ProfileFooterButton {
        objectName: "profileReportAbuse"
        visible: ZaloClient.isLoggedIn && !ZaloClient.profile.isSelf && !ZaloClient.profile.isOfficial
                 && ZaloClient.profile.userId !== ZaloClient.myCloudId
        iconName: "flag"
        label: I18n.t("Báo cáo", "Report")
        tooltipText: I18n.t("Báo cáo vi phạm", "Report abuse")
        onClicked: profileFooter.reportRequested()
    }

    ProfileFooterButton {
        objectName: "profileBlockUser"
        iconName: ZaloClient.profile.isBlocked ? "check" : "block"
        iconColor: ZaloClient.profile.isBlocked ? Theme.onlineGreen : ThemeManager.secondaryTextColor
        textColor: ZaloClient.profile.isBlocked ? Theme.onlineGreen : ThemeManager.textColor
        label: ZaloClient.profile.isBlocked ? I18n.t("Bỏ chặn", "Unblock") : I18n.t("Chặn", "Block")
        tooltipText: ZaloClient.profile.isBlocked
                     ? I18n.t("Bỏ chặn người này", "Unblock user")
                     : I18n.t("Chặn người này", "Block user")
        onClicked: {
            if (ZaloClient.profile.isBlocked) {
                ZaloClient.blockList.unblock(ZaloClient.profile.userId);
            } else {
                profileFooter.blockRequested();
            }
        }
    }

    ProfileFooterButton {
        objectName: "profileFeedBlock"
        visible: ZaloClient.isLoggedIn && ZaloClient.profile.isFriend && !ZaloClient.profile.isSelf
                 && ZaloClient.profile.userId !== ZaloClient.myCloudId
        iconName: ZaloClient.profile.feedBlocked ? "check" : "block"
        iconColor: ZaloClient.profile.feedBlocked ? Theme.onlineGreen : ThemeManager.secondaryTextColor
        label: ZaloClient.profile.feedBlocked
               ? I18n.t("Hiện nhật ký", "Show diary")
               : I18n.t("Ẩn nhật ký", "Hide diary")
        tooltipText: ZaloClient.profile.feedBlocked
                     ? I18n.t("Cho người này xem lại nhật ký của bạn", "Let this person view your diary again")
                     : I18n.t("Không cho người này xem nhật ký của bạn", "Stop this person from viewing your diary")
        onClicked: ZaloClient.profile.setFeedBlocked(!ZaloClient.profile.feedBlocked)
    }

    ProfileFooterButton {
        objectName: "profileRemoveFriend"
        visible: !ZaloClient.profile.isSelf && ZaloClient.profile.isFriend
        iconName: "group_remove"
        iconColor: Theme.badgeRed
        textColor: Theme.badgeRed
        hoverBg: ThemeManager.errorBackgroundColor
        label: I18n.t("Xóa bạn", "Unfriend")
        tooltipText: I18n.t("Xóa khỏi danh sách bạn bè", "Remove friend")
        onClicked: profileFooter.unfriendRequested()
    }
}
