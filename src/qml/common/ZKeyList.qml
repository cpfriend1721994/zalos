pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ListView {
    id: root

    signal activated(int index)
    signal rowRequested(int row)
    signal extendRequested(int delta)

    property int anchorRow: -1
    property real pageRowHeight: Theme.dp(56)
    property int pageOverlap: 0

    activeFocusOnTab: true
    highlightFollowsCurrentItem: false
    reuseItems: true

    TapHandler {
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: root.forceActiveFocus()
    }

    function moveCurrent(delta: int): void {
        if (root.count <= 0) return;
        const anchor = root.anchorRow >= 0 ? root.anchorRow : root.currentIndex;
        const base = anchor < 0 ? (delta > 0 ? -1 : root.count) : anchor;
        const next = Math.max(0, Math.min(root.count - 1, base + delta));
        root.currentIndex = next;
        root.positionViewAtIndex(next, ListView.Contain);
        root.rowRequested(next);
    }

    function activateCurrent(): void {
        root.activated(root.currentIndex);
    }

    Keys.onUpPressed: function(event: KeyEvent) {
        root.moveCurrent(-1);
        if ((event.modifiers & Qt.ShiftModifier) !== 0) root.extendRequested(-1);
        event.accepted = true;
    }
    Keys.onDownPressed: function(event: KeyEvent) {
        root.moveCurrent(1);
        if ((event.modifiers & Qt.ShiftModifier) !== 0) root.extendRequested(1);
        event.accepted = true;
    }
    Keys.onReturnPressed: function(event: KeyEvent) { root.activateCurrent(); event.accepted = true; }
    Keys.onEnterPressed: function(event: KeyEvent) { root.activateCurrent(); event.accepted = true; }
    Keys.onPressed: function(event: KeyEvent) {
        const page = Math.max(1, Math.floor(root.height / root.pageRowHeight) - root.pageOverlap);
        if (event.key === Qt.Key_PageUp) root.moveCurrent(-page);
        else if (event.key === Qt.Key_PageDown) root.moveCurrent(page);
        else if (event.key === Qt.Key_Home) root.moveCurrent(-root.count);
        else if (event.key === Qt.Key_End) root.moveCurrent(root.count);
        else return;
        event.accepted = true;
    }
}
