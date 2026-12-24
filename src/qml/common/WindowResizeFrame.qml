pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: root
    objectName: "windowResizeFrame"

    required property Window window
    readonly property int grip: 6
    readonly property bool resizable: root.window && root.window.visibility === Window.Windowed

    anchors.fill: parent
    z: 10000

    Rectangle {
        anchors.fill: parent
        visible: root.resizable && !ZaloClient.settings.customWindowFrameActive
        color: "transparent"
        border.color: ThemeManager.titleBarColor
        border.width: 1
    }

    component Grip: MouseArea {
        property int edges: 0
        visible: root.resizable
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton
        onPressed: if (root.window) root.window.startSystemResize(edges)
    }

    Grip {
        edges: Qt.LeftEdge
        cursorShape: Qt.SizeHorCursor
        x: 0
        y: root.grip
        width: root.grip
        height: root.height - 2 * root.grip
    }
    Grip {
        edges: Qt.RightEdge
        cursorShape: Qt.SizeHorCursor
        x: root.width - root.grip
        y: root.grip
        width: root.grip
        height: root.height - 2 * root.grip
    }
    Grip {
        edges: Qt.TopEdge
        cursorShape: Qt.SizeVerCursor
        x: root.grip
        y: 0
        width: root.width - 2 * root.grip
        height: root.grip
    }
    Grip {
        edges: Qt.BottomEdge
        cursorShape: Qt.SizeVerCursor
        x: root.grip
        y: root.height - root.grip
        width: root.width - 2 * root.grip
        height: root.grip
    }
    Grip {
        edges: Qt.LeftEdge | Qt.TopEdge
        cursorShape: Qt.SizeFDiagCursor
        width: root.grip
        height: root.grip
    }
    Grip {
        edges: Qt.RightEdge | Qt.TopEdge
        cursorShape: Qt.SizeBDiagCursor
        x: root.width - root.grip
        width: root.grip
        height: root.grip
    }
    Grip {
        edges: Qt.LeftEdge | Qt.BottomEdge
        cursorShape: Qt.SizeBDiagCursor
        y: root.height - root.grip
        width: root.grip
        height: root.grip
    }
    Grip {
        edges: Qt.RightEdge | Qt.BottomEdge
        cursorShape: Qt.SizeFDiagCursor
        x: root.width - root.grip
        y: root.height - root.grip
        width: root.grip
        height: root.grip
    }
}
