import QtQuick
import Zalos

Item {
    id: root
    property bool checked: false
    signal toggled(bool checked)

    implicitWidth: Theme.dp(40)
    implicitHeight: Theme.dp(24)
    opacity: enabled ? 1.0 : 0.9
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
        id: track
        anchors.verticalCenter: root.verticalCenter
        width: Theme.dp(40)
        height: Theme.dp(20)
        radius: height / 2
        border.width: root.activeFocus ? 2 : 0
        border.color: Theme.zaloBlue
        color: root.enabled ? (root.checked ? Theme.accent : Theme.inactiveSubtle)
                            : (root.checked ? Theme.activeDisabled : Theme.inactiveDisabled)
        Behavior on color { ColorAnimation { duration: 120 } }

        Rectangle {
            width: Theme.dp(16)
            height: Theme.dp(16)
            radius: height / 2
            y: Math.round((track.height - height) / 2)
            x: root.checked ? track.width - width - Theme.dp(2) : Theme.dp(2)
            color: "#FFFFFF"
            border.width: 1
            border.color: "#14000000"
            Behavior on x { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
        }
    }

    MouseArea {
        anchors.fill: parent
        enabled: root.enabled
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ForbiddenCursor
        onClicked: root.toggled(!root.checked)
    }
    Accessible.role: Accessible.CheckBox
    Accessible.checked: checked
}
