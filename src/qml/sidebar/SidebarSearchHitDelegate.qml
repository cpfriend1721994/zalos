pragma ComponentBehavior: Bound
import QtQuick
import Zalos

PersonRowItem {
    id: hit
    required property string convId
    required property string convName
    required property string avatar
    required property string text
    required isGroup
    required memberAvatars
    required memberCount

    avatarSize: 36
    avatarUrl: hit.avatar
    personName: hit.convName
    title: hit.convName
    detail: hit.text
    titleBold: true
    leftInset: Theme.dp16
    rightInset: Theme.dp12
    itemSpacing: Theme.dp10
    showStatusDot: true
    interactive: false
    highlighted: hit.hovered
    hasContextMenu: true

    Accessible.role: Accessible.StaticText
    Accessible.name: hit.title + ". " + hit.detail
}
