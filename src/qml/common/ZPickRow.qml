pragma ComponentBehavior: Bound
import QtQuick
import Zalos

PersonRowItem {
    id: row

    property string name: ""
    property real horizontalInset: Theme.dp(6)

    signal toggled()

    height: Theme.dp(44)
    radius: Theme.dp(6)
    checkable: true
    personName: row.name
    title: row.name
    leftInset: row.horizontalInset
    rightInset: row.horizontalInset
    itemSpacing: Theme.dp(10)
    onClicked: row.toggled()

    Accessible.role: Accessible.CheckBox
    Accessible.name: row.title
    Accessible.checked: row.checked
    Accessible.onToggleAction: row.click()
}
