import QtQuick
import Zalos

Item {
    id: root
    property bool checked: false
    property bool round: false
    property string text: ""
    signal toggled(bool checked)

    implicitWidth: Theme.dp(24) + (text.length > 0 ? Theme.dp(8) + label.implicitWidth : 0)
    implicitHeight: Math.max(Theme.dp(24), text.length > 0 ? label.implicitHeight + Theme.dp(4) : 0)
    activeFocusOnTab: enabled
    Keys.onSpacePressed: function(event) {
        if (!root.enabled) return;
        root.toggled(!root.checked);
        event.accepted = true;
    }
    Keys.onReturnPressed: function(event) {
        if (!root.enabled) return;
        root.toggled(!root.checked);
        event.accepted = true;
    }

    Rectangle {
        id: box
        anchors.verticalCenter: parent.verticalCenter
        x: Theme.dp(4)
        width: Theme.dp(16)
        height: Theme.dp(16)
        radius: root.round ? width / 2 : (root.checked ? Theme.dp(3) : 2.5)
        color: root.checked ? (root.enabled ? Theme.accent : Theme.activeDisabled) : ThemeManager.surfaceColor
        border.width: root.activeFocus ? 2 : (root.checked ? 0 : 1.5)
        border.color: root.activeFocus ? Theme.zaloBlue
                    : (hover.containsMouse && root.enabled ? Theme.activeness : Theme.inactiveSubtle)
        ZIcon {
            anchors.centerIn: parent
            visible: root.checked
            name: "check"
            size: 14
            color: Theme.textOnColor
        }
    }
    Text {
        textFormat: Text.PlainText
        id: label
        visible: root.text.length > 0
        anchors.left: box.right
        anchors.leftMargin: Theme.dp(8)
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        wrapMode: Text.WordWrap
        text: root.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBody
        color: root.enabled ? ThemeManager.textColor : ThemeManager.secondaryTextColor
    }
    MouseArea {
        id: hover
        anchors.fill: parent
        hoverEnabled: true
        enabled: root.enabled
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ForbiddenCursor
        onClicked: root.toggled(!root.checked)
    }
    Accessible.role: Accessible.CheckBox
    Accessible.checked: checked
    Accessible.name: root.text
}
