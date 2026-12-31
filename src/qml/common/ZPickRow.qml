pragma ComponentBehavior: Bound
import QtQuick
import Zalos

PersonRowItem {
    id: row

    property string name: ""
    property real horizontalInset: Theme.dp6

    signal toggled()

    height: Theme.dp44
    radius: Theme.dp6
    checkable: true
    personName: row.name
    title: row.name
    leftInset: row.horizontalInset
    rightInset: row.horizontalInset
    itemSpacing: Theme.dp10
    onClicked: row.toggled()

    Accessible.role: Accessible.CheckBox
    Accessible.name: row.title
    Accessible.checked: row.checked
    Accessible.onToggleAction: row.click()
}
