pragma Singleton
import QtQuick
import Zalos

QtObject {
    id: root
    property bool open: false
    readonly property ImageViewerEntries entries: ImageViewerEntries {}
    readonly property var items: root.entries.items
    property int index: 0
    property int count: 0
    property string currentUrl: ""
    property string currentSenderName: ""
    property bool currentIsMine: false
    property real currentTs: 0
    property bool currentIsVideo: false
    property bool currentIsAnimated: false
    property bool selectionMode: false
    property bool composing: false
    signal drawingReady(string filePath)
    property list<int> selectedIndexes: []
    readonly property int selectedCount: root.selectedIndexes.length

    onIndexChanged: syncCurrent()

    function isSelected(index: int): bool {
        for (let i = 0; i < root.selectedCount; ++i) {
            if (root.selectedIndexes[i] === index) return true;
        }
        return false;
    }

    function toggleSelected(index: int): void {
        if (index < 0 || index >= root.count) return;
        root.selectedIndexes = TextUtils.toggledIndex(root.selectedIndexes, index);
    }

    function selectAll(): void {
        root.selectedIndexes = TextUtils.indexRange(root.count);
    }

    function clearSelection(): void {
        root.selectedIndexes = [];
    }

    function setSelectionMode(on: bool): void {
        root.selectionMode = on;
        if (!on) root.clearSelection();
    }

    function syncCurrent(): void {
        count = root.entries.count;
        if (count > 0 && index >= 0 && index < count) {
            const cur = root.entries.at(index) as ImageViewerEntry;
            if (currentIsVideo !== cur.isVideo) currentUrl = "";
            currentIsVideo = cur.isVideo;
            currentIsAnimated = cur.isAnimated;
            currentSenderName = cur.senderName;
            currentIsMine = cur.isMine;
            currentTs = cur.ts;
            currentUrl = cur.url;
        } else {
            currentUrl = "";
            currentSenderName = "";
            currentIsMine = false;
            currentTs = 0;
            currentIsVideo = false;
            currentIsAnimated = false;
        }
    }

    function setComposingBackground(url: string): void {
        if (!root.composing) return;
        root.entries.assignDrawing(url);
        root.syncCurrent();
    }

    function openDrawing(blankUrl: string): void {
        root.composing = false;
        root.entries.assignDrawing(blankUrl);
        root.showAt(0);
        root.composing = true;
    }

    function show(list: var, start: int): void {
        root.entries.assign(list);
        root.composing = false;
        root.showAt(start);
    }

    function showAt(start: int): void {
        index = Math.max(0, Math.min(start, root.entries.count - 1));
        root.selectionMode = false;
        root.clearSelection();
        syncCurrent();
        open = root.entries.count > 0;
    }

    function close(): void {
        open = false;
        root.composing = false;
        root.entries.clear();
        root.selectionMode = false;
        root.clearSelection();
        syncCurrent();
    }
}
