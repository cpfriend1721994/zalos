import QtQuick.Templates as T
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopupMenu {
    id: menu
    property var target: null
    readonly property bool secret: target !== null && target.echoMode !== undefined && target.echoMode !== TextInput.Normal
    readonly property bool editable: target !== null && !target.readOnly
    readonly property bool hasSelection: target !== null && (target.selectedText || "").length > 0
    readonly property bool hasText: target !== null && (target.text || "").length > 0

    parent: T.Overlay.overlay

    function openAt(p: point): void {
        if (!menu.target) return;
        const q = menu.target.mapToItem(T.Overlay.overlay, p.x, p.y);
        const h = menu.height;
        menu.x = Math.max(8, Math.min(q.x, T.Overlay.overlay.width - menu.width - 8));
        menu.y = Math.max(8, q.y + h > T.Overlay.overlay.height - 8 ? q.y - h : q.y);
        menu.open();
    }

    function act(action: var): void {
        menu.target.forceActiveFocus();
        action();
        menu.close();
    }

    contentItem: ColumnLayout {
        id: menuCol
        spacing: Theme.dp(2)

        ZMenuRow {
            label: I18n.t("Hoàn tác", "Undo")
            shortcut: ZaloClient.shortcuts.primaryText("edit.undo")
            enabled: menu.editable && menu.target.canUndo
            onTriggered: menu.act(() => menu.target.undo())
        }
        ZMenuRow {
            label: I18n.t("Làm lại", "Redo")
            shortcut: ZaloClient.shortcuts.primaryText("edit.redo")
            enabled: menu.editable && menu.target.canRedo
            onTriggered: menu.act(() => menu.target.redo())
        }
        ZMenuDivider {}
        ZMenuRow {
            visible: !menu.secret
            label: I18n.t("Cắt", "Cut")
            shortcut: ZaloClient.shortcuts.primaryText("edit.cut")
            enabled: menu.editable && menu.hasSelection
            onTriggered: menu.act(() => menu.target.cut())
        }
        ZMenuRow {
            visible: !menu.secret
            label: I18n.t("Sao chép", "Copy")
            shortcut: ZaloClient.shortcuts.primaryText("edit.copy")
            enabled: menu.hasSelection
            onTriggered: menu.act(() => menu.target.copy())
        }
        ZMenuRow {
            label: I18n.t("Dán", "Paste")
            shortcut: ZaloClient.shortcuts.primaryText("edit.paste")
            enabled: menu.editable
            onTriggered: menu.act(() => menu.target.paste())
        }
        ZMenuRow {
            label: I18n.t("Xóa", "Delete")
            enabled: menu.editable && menu.hasSelection
            onTriggered: menu.act(() => menu.target.remove(menu.target.selectionStart, menu.target.selectionEnd))
        }
        ZMenuDivider {}
        ZMenuRow {
            label: I18n.t("Chọn tất cả", "Select all")
            shortcut: ZaloClient.shortcuts.primaryText("edit.selectAll")
            enabled: menu.hasText
            onTriggered: menu.act(() => menu.target.selectAll())
        }
    }
}
