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
    leftInset: Theme.dp16
    rightInset: Theme.dp12
    itemSpacing: Theme.dp10
    showStatusDot: true

    Accessible.role: Accessible.StaticText
    Accessible.name: root.title + ". " + root.subtitle
}
