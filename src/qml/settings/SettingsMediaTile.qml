pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ZTile {
    id: mediaTile
    property string glyph: ""
    property string label: ""
    property string caption: ""
    property bool checked: false
    signal toggled(bool checked)

    height: tileColumn.implicitHeight + Theme.dp20
    radius: Theme.dp10
    selected: mediaTile.checked
    color: ThemeManager.cardBackgroundColor
    selectedColor: Theme.zaloBlueLight
    borderWidth: mediaTile.activeFocus ? 2 : 1
    selectedBorderWidth: 2
    borderColor: mediaTile.activeFocus || mediaTile.hovered ? Theme.zaloBlue : ThemeManager.borderColor
    selectedBorderColor: Theme.zaloBlue
    activeFocusOnTab: true
    onClicked: mediaTile.toggled(!mediaTile.checked)
    Accessible.role: Accessible.CheckBox
    Accessible.name: mediaTile.label
    Accessible.description: mediaTile.caption
    Accessible.checkable: true
    Accessible.checked: mediaTile.checked

    Column {
        id: tileColumn
        anchors.left: mediaTile.left
        anchors.right: mediaTile.right
        anchors.margins: Theme.dp6
        anchors.verticalCenter: mediaTile.verticalCenter
        spacing: Theme.dp2

        ZIcon {
            anchors.horizontalCenter: tileColumn.horizontalCenter
            name: mediaTile.glyph
            size: 20
            color: mediaTile.checked ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
        }

        ZText {
            width: tileColumn.width
            horizontalAlignment: Text.AlignHCenter
            text: mediaTile.label
            elide: Text.ElideRight
            color: mediaTile.checked ? Theme.zaloBlueTonalText : ThemeManager.textColor
        }

        ZCaption {
            width: tileColumn.width
            horizontalAlignment: Text.AlignHCenter
            text: mediaTile.caption
            elide: Text.ElideRight
        }
    }

    ZIconBadge {
        x: mediaTile.width - width - Theme.dp6
        y: Theme.dp6
        size: Theme.dp16
        color: mediaTile.checked ? Theme.zaloBlue : "transparent"
        border.width: mediaTile.checked ? 0 : 1.5
        border.color: Theme.inactiveSubtle
        iconName: mediaTile.checked ? "check" : ""
        iconSize: 12
        iconColor: Theme.textOnColor
    }

}
