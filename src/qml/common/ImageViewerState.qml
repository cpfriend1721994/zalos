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

    onIndexChanged: syncCurrent()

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

    function show(list: var, start: int): void {
        root.entries.assign(list);
        index = Math.max(0, Math.min(start, root.entries.count - 1));
        syncCurrent();
        open = root.entries.count > 0;
    }

    function close(): void {
        open = false;
        root.entries.clear();
        syncCurrent();
    }
}
