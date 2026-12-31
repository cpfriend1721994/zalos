pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

RowLayout {
    id: profileFooter
    required property FriendCard card
    signal reportRequested()
    signal blockRequested()
    signal unfriendRequested()

    component ProfileFooterButton: ZTile {
        id: footerBtn
        Layout.fillWidth: true
        Layout.minimumWidth: footerBtn.implicitWidth
        Layout.preferredWidth: footerBtn.implicitWidth
        Layout.preferredHeight: Theme.dp32
        leftInset: Theme.dp10
        rightInset: Theme.dp10
        itemSpacing: Theme.dp5
        radius: Theme.radiusSmall
        color: ThemeManager.inputFillColor
        hoverColor: ThemeManager.inputFillHoverColor
        iconSize: 14
        iconColor: ThemeManager.secondaryTextColor
        fontPx: Theme.fontSmall
        fontWeight: Font.Medium
        Accessible.name: footerBtn.tooltip
        tooltipDelay: 400
    }

    spacing: Theme.dp6

    ProfileFooterButton {
        objectName: "profileToggleClose"
        visible: profileFooter.card.known
        iconName: profileFooter.card.close ? "star" : "star_outline"
        iconColor: profileFooter.card.close ? Theme.zaloBlue : ThemeManager.secondaryTextColor
        text: profileFooter.card.closeLabel
        tooltip: profileFooter.card.closeTip
        onClicked: profileFooter.card.toggleClose()
    }

    ProfileFooterButton {
        objectName: "profileReportAbuse"
        visible: !profileFooter.card.known && ZaloClient.isLoggedIn && !ZaloClient.profile.isSelf && !ZaloClient.profile.isOfficial
                 && ZaloClient.profile.userId !== ZaloClient.myCloudId
        iconName: "flag"
        text: I18n.t("Báo cáo", "Report")
        tooltip: I18n.t("Báo cáo vi phạm", "Report abuse")
        onClicked: profileFooter.reportRequested()
    }

    ProfileFooterButton {
        objectName: "profileBlockUser"
        visible: !profileFooter.card.known || ZaloClient.profile.isBlocked
        iconName: ZaloClient.profile.isBlocked ? "check" : "block"
        iconColor: ZaloClient.profile.isBlocked ? Theme.onlineGreen : ThemeManager.secondaryTextColor
        textColor: ZaloClient.profile.isBlocked ? Theme.onlineGreen : ThemeManager.textColor
        text: ZaloClient.profile.isBlocked ? I18n.t("Bỏ chặn", "Unblock") : I18n.t("Chặn", "Block")
        tooltip: ZaloClient.profile.isBlocked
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
        text: ZaloClient.profile.feedBlocked
               ? I18n.t("Hiện nhật ký", "Show diary")
               : I18n.t("Ẩn nhật ký", "Hide diary")
        tooltip: ZaloClient.profile.feedBlocked
                     ? I18n.t("Cho người này xem lại nhật ký của bạn", "Let this person view your diary again")
                     : I18n.t("Không cho người này xem nhật ký của bạn", "Stop this person from viewing your diary")
        onClicked: ZaloClient.profile.setFeedBlocked(!ZaloClient.profile.feedBlocked)
    }

    ProfileFooterButton {
        objectName: "profileRemoveFriend"
        visible: !ZaloClient.profile.isSelf && ZaloClient.profile.isFriend
        iconName: "user_remove"
        iconColor: Theme.badgeRed
        textColor: Theme.badgeRed
        hoverColor: ThemeManager.errorBackgroundColor
        text: I18n.t("Xóa bạn", "Unfriend")
        tooltip: I18n.t("Xóa khỏi danh sách bạn bè", "Remove friend")
        onClicked: profileFooter.unfriendRequested()
    }
}
