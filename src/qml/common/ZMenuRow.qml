import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

Rectangle {
    id: row
    readonly property bool touchSheet: InputActivity.touchActive && T.Overlay.overlay !== null && T.Overlay.overlay.width < Theme.dp(600)
    property string icon: ""
    property string label: ""
    property bool danger: false
    property string shortcut: ""
    property bool showDot: false
    property color dotColor: "transparent"
    property bool checkable: false
    property bool checked: false
    property bool hasSubmenu: false
    signal triggered()

    Layout.fillWidth: true
    Layout.preferredHeight: row.touchSheet ? Theme.dp(48) : Theme.dp(34)
    implicitHeight: row.touchSheet ? Theme.dp(48) : Theme.dp(34)
    implicitWidth: Math.ceil(rowContent.implicitWidth) + rowContent.anchors.leftMargin + rowContent.anchors.rightMargin
    radius: Theme.radiusSmall
    opacity: enabled ? 1.0 : 0.45
    color: rowMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
    Behavior on color { ColorAnimation { duration: 120 } }

    Accessible.role: row.checkable ? Accessible.CheckBox : Accessible.MenuItem
    Accessible.name: row.label
    Accessible.checkable: row.checkable
    Accessible.checked: row.checked
    Accessible.onPressAction: row.triggered()

    RowLayout {
        id: rowContent
        anchors.fill: parent
        anchors.leftMargin: Theme.dp(10)
        anchors.rightMargin: Theme.dp(10)
        spacing: Theme.dp(10)

        Item {
            visible: row.showDot
            Layout.preferredWidth: Theme.dp(16)
            Layout.preferredHeight: Theme.dp(16)
            Rectangle {
                anchors.centerIn: parent
                width: Theme.dp(12)
                height: Theme.dp(12)
                radius: width / 2
                color: row.dotColor
                border.width: row.dotColor.a === 0 ? 1 : 0
                border.color: ThemeManager.borderColor
            }
        }
        ZIcon {
            visible: !row.showDot && row.icon.length > 0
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
        ZIcon {
            visible: row.checkable
            opacity: row.checked ? 1.0 : 0.0
            name: "check"
            size: 14
            color: Theme.linkColor
        }
        ZIcon {
            visible: row.hasSubmenu
            name: "chevron_right_small"
            size: 16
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
