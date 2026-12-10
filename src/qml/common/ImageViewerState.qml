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
        const next = [];
        let found = false;
        for (let i = 0; i < root.selectedCount; ++i) {
            const value = root.selectedIndexes[i];
            if (value === index) found = true;
            else next.push(value);
        }
        if (!found) next.push(index);
        root.selectedIndexes = next;
    }

    function selectAll(): void {
        const next = [];
        for (let i = 0; i < root.count; ++i) next.push(i);
        root.selectedIndexes = next;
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
        root.entries.assign([{ "msgId": "", "url": url, "thumb": url, "isVideo": false, "senderName": "", "isMine": true, "ts": 0 }]);
        root.syncCurrent();
    }

    function openDrawing(blankUrl: string): void {
        root.show([{ "msgId": "", "url": blankUrl, "thumb": blankUrl, "isVideo": false, "senderName": "", "isMine": true, "ts": 0 }], 0);
        root.composing = true;
    }

    function show(list: var, start: int): void {
        root.composing = false;
        root.entries.assign(list);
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
