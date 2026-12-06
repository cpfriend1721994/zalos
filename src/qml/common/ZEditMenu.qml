import QtQuick.Templates as T
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopupMenu {
    id: menu
    property var target: null
    readonly property TextInput inputTarget: menu.target as TextInput
    readonly property TextEdit editTarget: menu.target as TextEdit
    readonly property Item itemTarget: menu.target as Item
    readonly property bool secret: inputTarget !== null && inputTarget.echoMode !== TextInput.Normal
    readonly property bool editable: (inputTarget !== null && !inputTarget.readOnly) || (editTarget !== null && !editTarget.readOnly)
    readonly property string selectedText: inputTarget !== null ? inputTarget.selectedText : (editTarget !== null ? editTarget.selectedText : "")
    readonly property string plainText: inputTarget !== null ? inputTarget.text : (editTarget !== null ? editTarget.text : "")
    readonly property bool canUndo: (inputTarget !== null && inputTarget.canUndo) || (editTarget !== null && editTarget.canUndo)
    readonly property bool canRedo: (inputTarget !== null && inputTarget.canRedo) || (editTarget !== null && editTarget.canRedo)
    readonly property bool hasSelection: itemTarget !== null && selectedText.length > 0
    readonly property bool hasText: itemTarget !== null && plainText.length > 0

    parent: T.Overlay.overlay

    function openAt(p: point): void {
        if (!menu.target) return;
        const q = menu.itemTarget.mapToItem(T.Overlay.overlay, p.x, p.y);
        const h = menu.height;
        menu.x = Math.max(8, Math.min(q.x, T.Overlay.overlay.width - menu.width - 8));
        menu.y = Math.max(8, q.y + h > T.Overlay.overlay.height - 8 ? q.y - h : q.y);
        menu.open();
    }

    function act(kind: string): void {
        menu.itemTarget.forceActiveFocus();
        if (menu.inputTarget !== null) {
            if (kind === "undo") menu.inputTarget.undo();
            else if (kind === "redo") menu.inputTarget.redo();
            else if (kind === "cut") menu.inputTarget.cut();
            else if (kind === "copy") menu.inputTarget.copy();
            else if (kind === "paste") menu.inputTarget.paste();
            else if (kind === "delete") menu.inputTarget.remove(menu.inputTarget.selectionStart, menu.inputTarget.selectionEnd);
            else if (kind === "selectAll") menu.inputTarget.selectAll();
        } else if (menu.editTarget !== null) {
            if (kind === "undo") menu.editTarget.undo();
            else if (kind === "redo") menu.editTarget.redo();
            else if (kind === "cut") menu.editTarget.cut();
            else if (kind === "copy") menu.editTarget.copy();
            else if (kind === "paste") menu.editTarget.paste();
            else if (kind === "delete") menu.editTarget.remove(menu.editTarget.selectionStart, menu.editTarget.selectionEnd);
            else if (kind === "selectAll") menu.editTarget.selectAll();
        }
        menu.close();
    }

    contentItem: ColumnLayout {
        id: menuCol
        spacing: Theme.dp(2)

        ZMenuRow {
            label: I18n.t("Hoàn tác", "Undo")
            shortcut: ZaloClient.shortcuts.primaryText("edit.undo")
            enabled: menu.editable && menu.canUndo
            onTriggered: menu.act("undo")
        }
        ZMenuRow {
            label: I18n.t("Làm lại", "Redo")
            shortcut: ZaloClient.shortcuts.primaryText("edit.redo")
            enabled: menu.editable && menu.canRedo
            onTriggered: menu.act("redo")
        }
        ZMenuDivider {}
        ZMenuRow {
            visible: !menu.secret
            label: I18n.t("Cắt", "Cut")
            shortcut: ZaloClient.shortcuts.primaryText("edit.cut")
            enabled: menu.editable && menu.hasSelection
            onTriggered: menu.act("cut")
        }
        ZMenuRow {
            visible: !menu.secret
            label: I18n.t("Sao chép", "Copy")
            shortcut: ZaloClient.shortcuts.primaryText("edit.copy")
            enabled: menu.hasSelection
            onTriggered: menu.act("copy")
        }
        ZMenuRow {
            label: I18n.t("Dán", "Paste")
            shortcut: ZaloClient.shortcuts.primaryText("edit.paste")
            enabled: menu.editable
            onTriggered: menu.act("paste")
        }
        ZMenuRow {
            label: I18n.t("Xóa", "Delete")
            enabled: menu.editable && menu.hasSelection
            onTriggered: menu.act("delete")
        }
        ZMenuDivider {}
        ZMenuRow {
            label: I18n.t("Chọn tất cả", "Select all")
            shortcut: ZaloClient.shortcuts.primaryText("edit.selectAll")
            enabled: menu.hasText
            onTriggered: menu.act("selectAll")
        }
    }
}
