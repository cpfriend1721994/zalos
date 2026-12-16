pragma ComponentBehavior: Bound
import QtQuick
import Zalos

QtObject {
    id: selection
    property bool selectionMode: false
    readonly property SelectionSet selectionSet: SelectionSet {
        maxCount: 100
    }
    property list<string> selectedIds: []

    readonly property Connections selectionConnections: Connections {
        target: selection.selectionSet
        function onChanged(): void {
            selection.selectedIds = selection.selectionSet.ids();
        }
    }

    function enter(msgId: string): void {
        selection.selectionSet.clear();
        if (msgId !== "") selection.selectionSet.add(msgId);
        selection.selectionMode = true;
    }

    function exit(): void {
        selection.selectionMode = false;
        selection.selectionSet.clear();
    }

    function toggle(msgId: string): void {
        if (msgId === "") return;
        if (!selection.selectionSet.toggle(msgId)) {
            ZaloClient.showNotice(I18n.t("Chỉ chọn được tối đa 100 tin nhắn cùng lúc", "You can select up to 100 messages at a time"));
        }
    }

    function contains(msgId: string): bool {
        return selection.selectionSet.count > 0 && selection.selectionSet.contains(msgId);
    }
}
