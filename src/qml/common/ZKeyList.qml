pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ListView {
    id: root

    signal activated(int index)

    activeFocusOnTab: true

    TapHandler {
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: root.forceActiveFocus()
    }

    function moveCurrent(delta: int): void {
        if (root.count <= 0) return;
        const base = root.currentIndex < 0 ? (delta > 0 ? -1 : root.count) : root.currentIndex;
        const next = Math.max(0, Math.min(root.count - 1, base + delta));
        root.currentIndex = next;
        root.positionViewAtIndex(next, ListView.Contain);
    }

    function activateCurrent(): void {
        if (root.currentIndex >= 0 && root.currentIndex < root.count) root.activated(root.currentIndex);
    }

    Keys.onUpPressed: function(event) { root.moveCurrent(-1); event.accepted = true; }
    Keys.onDownPressed: function(event) { root.moveCurrent(1); event.accepted = true; }
    Keys.onReturnPressed: function(event) { root.activateCurrent(); event.accepted = true; }
    Keys.onEnterPressed: function(event) { root.activateCurrent(); event.accepted = true; }
    Keys.onPressed: function(event) {
        const page = Math.max(1, Math.floor(root.height / Theme.dp(56)));
        if (event.key === Qt.Key_PageUp) root.moveCurrent(-page);
        else if (event.key === Qt.Key_PageDown) root.moveCurrent(page);
        else if (event.key === Qt.Key_Home) root.moveCurrent(-root.count);
        else if (event.key === Qt.Key_End) root.moveCurrent(root.count);
        else return;
        event.accepted = true;
    }
}
