import QtQuick
import Zalos

Item {
    id: root
    property bool checked: false
    property bool round: false
    property string text: ""
    signal toggled(bool checked)

    implicitWidth: Theme.dp(24) + (text !== "" ? Theme.dp(8) + label.implicitWidth : 0)
    implicitHeight: Math.max(Theme.dp(24), text !== "" ? label.implicitHeight + Theme.dp(4) : 0)
    activeFocusOnTab: enabled
    Keys.onSpacePressed: function(event: KeyEvent) {
        if (!root.enabled) return;
        root.toggled(!root.checked);
        event.accepted = true;
    }
    Keys.onReturnPressed: function(event: KeyEvent) {
        if (!root.enabled) return;
        root.toggled(!root.checked);
        event.accepted = true;
    }

    Rectangle {
        id: box
        anchors.verticalCenter: root.verticalCenter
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
    ZText {
        id: label
        visible: root.text !== ""
        anchors.left: box.right
        anchors.leftMargin: Theme.dp(8)
        anchors.right: root.right
        anchors.verticalCenter: root.verticalCenter
        wrapMode: Text.WordWrap
        text: root.text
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
