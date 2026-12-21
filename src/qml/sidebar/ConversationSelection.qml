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
    }

    function exit(): void {
        selection.selectionMode = false;
        selection.selectionSet.clear();
    }

    function toggle(convId: string): void {
        if (convId === "") return;
        if (!selection.selectionSet.toggle(convId)) {
            ZaloClient.showNotice(I18n.t("Chỉ chọn được tối đa %1 hội thoại cùng lúc", "You can select up to %1 conversations at a time")
                                  .arg(selection.limit));
        }
    }

    function contains(convId: string): bool {
        return selection.selectionSet.count > 0 && selection.selectionSet.contains(convId);
    }

    function prune(): void {
        selection.selectionSet.replace(ZaloClient.selectableConversationIds(selection.selectionSet.ids()));
    }
}
