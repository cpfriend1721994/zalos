pragma ComponentBehavior: Bound
import QtQuick
import Zalos

QtObject {
    id: selection
    property bool selectionMode: false
    property list<string> selectedIds: []

    function enter(msgId: string): void {
        selection.selectedIds = msgId.length > 0 ? [msgId] : [];
        selection.selectionMode = true;
    }

    function exit(): void {
        selection.selectionMode = false;
        selection.selectedIds = [];
    }

    function toggle(msgId: string): void {
        if (selection.selectedIds.indexOf(msgId) < 0 && selection.selectedIds.length >= 100) {
            ZaloClient.showNotice(I18n.t("Chỉ chọn được tối đa 100 tin nhắn cùng lúc", "You can select up to 100 messages at a time"));
            return;
        }
        selection.selectedIds = TextUtils.toggledString(selection.selectedIds, msgId);
    }

    function contains(msgId: string): bool {
        return selection.selectedIds.indexOf(msgId) >= 0;
    }
}
