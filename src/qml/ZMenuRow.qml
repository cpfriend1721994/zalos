import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: row
    property string icon: ""
    property string label: ""
    property bool danger: false
    property string shortcut: ""
    signal triggered()

    Layout.fillWidth: true
    Layout.preferredHeight: Theme.dp(34)
    implicitWidth: Theme.dp(200)
    radius: Theme.radiusSmall
    color: rowMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
    Behavior on color { ColorAnimation { duration: 120 } }

    Accessible.role: Accessible.MenuItem
    Accessible.name: row.label
    Accessible.onPressAction: row.triggered()

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.dp(10)
        anchors.rightMargin: Theme.dp(10)
        spacing: Theme.dp(10)

        ZIcon {
            visible: row.icon.length > 0
            name: row.icon
            size: 16
            color: row.danger ? Theme.badgeRed : ThemeManager.iconColor
        }
        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            text: row.label
            elide: Text.ElideRight
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: row.danger ? Theme.badgeRed : ThemeManager.textColor
        }
        Text {
            textFormat: Text.PlainText
            visible: row.shortcut.length > 0
            text: row.shortcut
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
        }
    }

    MouseArea {
        id: rowMouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: row.triggered()
    }
}
