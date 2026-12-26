pragma ComponentBehavior: Bound
import QtQuick
import Zalos

PersonRowItem {
    id: memberRow
    required property string memberId
    required property string memberName
    required property string memberAvatar
    required property string memberRole
    required property bool memberIsMe
    required property string myRole
    property string menuOpenFor: ""
    readonly property bool canManage: !memberRow.memberIsMe
        && (memberRow.myRole === "owner" || (memberRow.myRole === "admin" && memberRow.memberRole === "member"))
    readonly property bool menuShown: memberRow.canManage
        && (memberHover.hovered || (memberRow.menuOpenFor !== "" && memberRow.menuOpenFor === memberRow.memberId))
    signal menuRequested(Item anchor)

    height: Math.max(Theme.dp(44), memberRow.contentHeight + Theme.dp(8))
    radius: Theme.dp(6)
    leftInset: Theme.dp(4)
    rightInset: Theme.dp(4)
    itemSpacing: Theme.dp(8)
    lineSpacing: 0
    avatarUrl: memberRow.memberAvatar
    personName: memberRow.memberName
    title: (memberRow.memberName !== "" ? memberRow.memberName : I18n.t("Đang tải tên…", "Loading name…"))
           + (memberRow.memberIsMe ? I18n.t(" (Bạn)", " (You)") : "")
    titleColor: memberRow.memberName !== "" ? ThemeManager.textColor : ThemeManager.secondaryTextColor
    detail: memberRow.memberRole === "owner" ? I18n.t("Trưởng nhóm", "Owner")
              : (memberRow.memberRole !== "member" ? I18n.t("Phó nhóm", "Deputy") : "")
    detailColor: Theme.zaloBlue
    detailPixelSize: Theme.fontCaption
    highlighted: memberHover.hovered
    trailingWidth: memberRow.menuShown ? Theme.dp(26) : 0
    onClicked: if (!memberRow.memberIsMe) ZaloClient.viewProfile(memberRow.memberId)

    Accessible.role: Accessible.ListItem
    Accessible.name: memberRow.title

    HoverHandler { id: memberHover }

    Loader {
        active: memberRow.menuShown
        anchors.right: memberRow.right
        anchors.rightMargin: Theme.dp(4)
        anchors.verticalCenter: memberRow.verticalCenter
        sourceComponent: ZIconButton {
            id: moreBtn
            width: Theme.dp(26)
            height: Theme.dp(26)
            iconName: "more_horiz"
            iconSize: 16
            iconColor: ThemeManager.secondaryTextColor
            color: moreBtn.hovered ? ThemeManager.selectedColor : ThemeManager.hoverClearColor
            pressedScale: 1.0
            onClicked: memberRow.menuRequested(moreBtn)
        }
    }
}
