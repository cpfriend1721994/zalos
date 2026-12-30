pragma ComponentBehavior: Bound
import QtQuick
import Zalos

PersonRowItem {
    id: root

    property string subtitle: ""
    property string dateText: ""

    passive: true
    avatarSize: 36
    personName: root.title
    detail: root.subtitle
    note: root.dateText
    titleBold: true
    leftInset: Theme.dp(16)
    rightInset: Theme.dp(12)
    itemSpacing: Theme.dp(10)
    showStatusDot: true

    Accessible.role: Accessible.StaticText
    Accessible.name: root.title + ". " + root.subtitle
}
