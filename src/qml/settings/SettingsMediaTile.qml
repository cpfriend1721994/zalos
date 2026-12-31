pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: mediaTile
    property string iconName: ""
    property string label: ""
    property string caption: ""
    property bool checked: false
    signal toggled(bool checked)

    height: tileColumn.implicitHeight + Theme.dp(20)
    radius: Theme.dp(10)
    color: mediaTile.checked ? Theme.zaloBlueLight : ThemeManager.cardBackgroundColor
    activeFocusOnTab: true
    Keys.onSpacePressed: function(event: KeyEvent): void {
        mediaTile.toggled(!mediaTile.checked);
        event.accepted = true;
    }
    Keys.onReturnPressed: function(event: KeyEvent): void {
        mediaTile.toggled(!mediaTile.checked);
        event.accepted = true;
    }
    Accessible.role: Accessible.CheckBox
    Accessible.name: mediaTile.label
    Accessible.description: mediaTile.caption
    Accessible.checkable: true
    Accessible.checked: mediaTile.checked
    Accessible.onPressAction: mediaTile.toggled(!mediaTile.checked)

    Column {
        id: tileColumn
        anchors.left: mediaTile.left
        anchors.right: mediaTile.right
        anchors.margins: Theme.dp(6)
        anchors.verticalCenter: mediaTile.verticalCenter
        spacing: Theme.dp(2)

        ZIcon {
            anchors.horizontalCenter: tileColumn.horizontalCenter
            name: mediaTile.iconName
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

    Rectangle {
        anchors.fill: parent
        radius: mediaTile.radius
        color: "transparent"
        border.width: mediaTile.checked || mediaTile.activeFocus ? 2 : 1
        border.color: mediaTile.checked || mediaTile.activeFocus || tileMouse.containsMouse ? Theme.zaloBlue : ThemeManager.borderColor
    }

    ZIconBadge {
        x: mediaTile.width - width - Theme.dp(6)
        y: Theme.dp(6)
        size: Theme.dp(16)
        color: mediaTile.checked ? Theme.zaloBlue : "transparent"
        border.width: mediaTile.checked ? 0 : 1.5
        border.color: Theme.inactiveSubtle
        iconName: mediaTile.checked ? "check" : ""
        iconSize: 12
        iconColor: Theme.textOnColor
    }

    MouseArea {
        id: tileMouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: mediaTile.toggled(!mediaTile.checked)
    }
}
