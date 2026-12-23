pragma ComponentBehavior: Bound
import QtQuick
import Zalos

QtObject {
    id: selection
    readonly property int limit: 5
    property bool selectionMode: false
    readonly property SelectionSet selectionSet: SelectionSet {
        maxCount: selection.limit
    }
    property list<string> selectedIds: []
    readonly property int count: selection.selectionSet.count
    property string anchorId: ""
    property string cursorId: ""

    readonly property Connections selectionConnections: Connections {
        target: selection.selectionSet
        function onChanged(): void {
            selection.selectedIds = selection.selectionSet.ids();
        }
    }

    readonly property Connections modelConnections: Connections {
        target: ZaloClient.conversationModel
        enabled: selection.selectionMode && selection.selectionSet.count > 0
        function onRowsRemoved(): void { pruneTimer.restart(); }
        function onModelReset(): void { pruneTimer.restart(); }
    }

    readonly property Connections hiddenConnections: Connections {
        target: ZaloClient.hiddenChats
        enabled: selection.selectionMode && selection.selectionSet.count > 0
        function onThreadsChanged(): void { pruneTimer.restart(); }
    }

    readonly property Connections sessionConnections: Connections {
        target: ZaloClient
        enabled: selection.selectionMode
        function onLoginStateChanged(): void { if (!ZaloClient.isLoggedIn && !ZaloClient.isOfflineMode) selection.exit(); }
    }

    readonly property Timer pruneTimer: Timer {
        id: pruneTimer
        interval: 0
        onTriggered: selection.prune()
    }

    function enter(convId: string): void {
        selection.selectionSet.clear();
        if (convId !== "") selection.selectionSet.add(convId);
        selection.selectionMode = true;
        selection.setAnchor(convId);
    }

    function exit(): void {
        selection.selectionMode = false;
        selection.selectionSet.clear();
        selection.setAnchor("");
    }

    function setAnchor(convId: string): void {
        selection.anchorId = convId;
        selection.cursorId = convId;
    }

    function rowOf(convId: string): int {
        return ZaloClient.conversationModel.rowOfConversation(convId);
    }

    function notifyLimit(): void {
        ZaloClient.showNotice(I18n.t("Chỉ chọn được tối đa %1 hội thoại cùng lúc", "You can select up to %1 conversations at a time")
                              .arg(selection.limit));
    }

    function toggle(convId: string): void {
        if (convId === "") return;
        selection.setAnchor(convId);
        if (!selection.selectionSet.toggle(convId)) selection.notifyLimit();
    }

    function selectRangeTo(convId: string): void {
        if (convId === "") return;
        if (!selection.selectionMode) {
            selection.enter(convId);
            return;
        }
        const fromRow = selection.rowOf(selection.anchorId);
        const toRow = selection.rowOf(convId);
        if (fromRow < 0 || toRow < 0) {
            selection.toggle(convId);
            return;
        }
        const rangeIds = ZaloClient.conversationModel.idsInRowRange(fromRow, toRow);
        const complete = selection.selectionSet.addAll(rangeIds);
        selection.cursorId = convId;
        if (!complete) selection.notifyLimit();
    }

    function extendBy(delta: int, rowCount: int): void {
        if (!selection.selectionMode || selection.anchorId === "" || selection.cursorId === "") return;
        const cursorId = selection.cursorId;
        const anchorRow = selection.rowOf(selection.anchorId);
        const cursorRow = selection.rowOf(cursorId);
        if (anchorRow < 0 || cursorRow < 0 || rowCount <= 0) return;
        const nextRow = Math.max(0, Math.min(rowCount - 1, cursorRow + delta));
        if (nextRow === cursorRow) return;
        const nextId = ZaloClient.conversationModel.idAtRow(nextRow);
        if (nextId === "") return;
        const widening = delta > 0 ? cursorRow >= anchorRow : cursorRow <= anchorRow;
        if (widening) {
            if (!selection.selectionSet.addAll(ZaloClient.conversationModel.idsInRowRange(anchorRow, nextRow))) {
                selection.notifyLimit();
                return;
            }
        } else {
            selection.selectionSet.remove(cursorId);
        }
        selection.cursorId = nextId;
    }

    function contains(convId: string): bool {
        return selection.selectionSet.count > 0 && selection.selectionSet.contains(convId);
    }

    function prune(): void {
        selection.selectionSet.replace(ZaloClient.selectableConversationIds(selection.selectionSet.ids()));
    }
}
