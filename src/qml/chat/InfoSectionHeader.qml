pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZTile {
    id: header
    required property string title
    required property int count
    property bool showAdd: false
    property string addTip: ""
    signal addRequested()

    Layout.fillWidth: true
    Layout.preferredHeight: Theme.dp32
    radius: Theme.radiusSmall
    leftAligned: true
    leftInset: Theme.dp4
    rightInset: Theme.dp28 + (header.showAdd ? Theme.dp34 : 0)
    itemSpacing: Theme.dp8
    iconColor: Theme.linkColor
    fontPx: Theme.fontCompact
    fontWeight: Font.DemiBold
    text: header.title + " (" + header.count + ")"

    ZIconButton {
        visible: header.showAdd
        anchors.right: chevron.left
        anchors.rightMargin: Theme.dp8
        anchors.verticalCenter: parent.verticalCenter
        width: Theme.dp26
        height: Theme.dp26
        iconName: "plus"
        iconSize: 15
        iconColor: Theme.linkColor
        tooltip: header.addTip
        onClicked: header.addRequested()
    }
    ZIcon {
        id: chevron
        anchors.right: parent.right
        anchors.rightMargin: Theme.dp4
        anchors.verticalCenter: parent.verticalCenter
        name: "chevron_right"
        size: 16
        color: ThemeManager.secondaryTextColor
    }
}
