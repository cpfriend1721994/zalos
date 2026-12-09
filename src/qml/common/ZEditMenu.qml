pragma ComponentBehavior: Bound
import QtQuick.Templates as T
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopupMenu {
    id: menu
    property var target: null
    property bool formattingEnabled: false
    signal formatStyleRequested(string style)
    signal formatListRequested(string listStyle)
    signal clearFormattingRequested()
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
    onClosed: {
        const sub = formatSubMenuLoader.item as ZPopupMenu;
        if (sub !== null) sub.close();
    }

    function openAt(p: point): void {
        if (!menu.target) return;
        const q = menu.itemTarget.mapToItem(T.Overlay.overlay, p.x, p.y);
        const h = menu.height;
        menu.x = Math.max(8, Math.min(q.x, T.Overlay.overlay.width - menu.width - 8));
        menu.y = Math.max(8, q.y + h > T.Overlay.overlay.height - 8 ? q.y - h : q.y);
        menu.open();
    }

    function positionFormatSubMenu(): void {
        if (!menu.formattingEnabled || !menu.editable) return;
        const sub = formatSubMenuLoader.item as ZPopupMenu;
        if (sub === null) return;
        const overlay = T.Overlay.overlay;
        if (overlay === null) return;
        const gap = Theme.dp(4);
        const dp6 = Theme.dp(6);
        const overlayW = overlay.width;
        const overlayH = overlay.height;
        const parentX = menu.x;
        const parentW = menu.width;
        const subW = Math.max(sub.width, sub.implicitWidth);
        const subH = Math.max(sub.height, sub.implicitHeight);
        const p = formatParentRow.mapToItem(overlay, 0, 0);
        const rightX = parentX + parentW + gap;
        const leftX = parentX - subW - gap;
        if (rightX + subW <= overlayW - 8) {
            sub.x = rightX;
        } else if (leftX >= 8) {
            sub.x = leftX;
        } else if (parentW + gap + subW <= overlayW - 16) {
            const shiftedX = Math.max(8, overlayW - 8 - subW - gap - parentW);
            menu.x = shiftedX;
            sub.x = shiftedX + parentW + gap;
        } else {
            sub.x = Math.max(8, Math.min(rightX, overlayW - subW - 8));
        }
        sub.y = Math.max(8, Math.min(p.y - dp6, overlayH - subH - 8));
    }

    function openFormatSubMenu(): void {
        if (!menu.formattingEnabled || !menu.editable) return;
        const sub = formatSubMenuLoader.item as ZPopupMenu;
        if (sub === null) return;
        const subOpened = sub.opened;
        menu.positionFormatSubMenu();
        if (!subOpened) {
            sub.open();
            menu.positionFormatSubMenu();
        }
    }

    function closeFormatSubMenu(): void {
        const sub = formatSubMenuLoader.item as ZPopupMenu;
        if (sub !== null) sub.close();
    }

    function applyFormatStyle(st: string): void {
        menu.closeFormatSubMenu();
        menu.close();
        menu.formatStyleRequested(st);
    }

    function applyFormatList(st: string): void {
        menu.closeFormatSubMenu();
        menu.close();
        menu.formatListRequested(st);
    }

    function applyClearFormatting(): void {
        menu.closeFormatSubMenu();
        menu.close();
        menu.clearFormattingRequested();
    }

    Timer {
        id: formatSubLeaveTimer
        interval: 220
        onTriggered: if (!formatParentHover.hovered && !menu.formatSubHovered) menu.closeFormatSubMenu()
    }
    property bool formatSubHovered: false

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

    Loader {
        id: formatSubMenuLoader
        active: menu.formattingEnabled
        sourceComponent: ZPopupMenu {
            id: formatSubMenu
            objectName: "editMenuFormatSubmenu"
            parent: T.Overlay.overlay
            z: menu.z + 1
            onWidthChanged: if (formatSubMenu.opened) menu.positionFormatSubMenu()
            onHeightChanged: if (formatSubMenu.opened) menu.positionFormatSubMenu()

            contentItem: ColumnLayout {
                spacing: Theme.dp(2)
                HoverHandler {
                    onHoveredChanged: {
                        menu.formatSubHovered = hovered;
                        if (!hovered) formatSubLeaveTimer.restart();
                    }
                }
                ZMenuRow {
                    objectName: "editFormatBold"
                    icon: "format_bold"
                    label: I18n.t("In đậm", "Bold")
                    shortcut: "Ctrl+B"
                    enabled: menu.hasSelection
                    onTriggered: menu.applyFormatStyle("b")
                }
                ZMenuRow {
                    objectName: "editFormatItalic"
                    icon: "format_italic"
                    label: I18n.t("In nghiêng", "Italic")
                    shortcut: "Ctrl+I"
                    enabled: menu.hasSelection
                    onTriggered: menu.applyFormatStyle("i")
                }
                ZMenuRow {
                    objectName: "editFormatUnderline"
                    icon: "format_underlined"
                    label: I18n.t("Gạch chân", "Underline")
                    shortcut: "Ctrl+U"
                    enabled: menu.hasSelection
                    onTriggered: menu.applyFormatStyle("u")
                }
                ZMenuRow {
                    objectName: "editFormatStrike"
                    icon: "format_strikethrough"
                    label: I18n.t("Gạch ngang", "Strikethrough")
                    shortcut: "Ctrl+Shift+X"
                    enabled: menu.hasSelection
                    onTriggered: menu.applyFormatStyle("s")
                }
                ZMenuDivider {}
                ZMenuRow {
                    icon: "format_size"
                    label: I18n.t("Chữ lớn", "Large text")
                    enabled: menu.hasSelection
                    onTriggered: menu.applyFormatStyle("f_18")
                }
                ZMenuRow {
                    icon: "format_size"
                    label: I18n.t("Chữ nhỏ", "Small text")
                    enabled: menu.hasSelection
                    onTriggered: menu.applyFormatStyle("f_13")
                }
                ZMenuDivider {}
                ZMenuRow {
                    icon: "format_list_bulleted"
                    label: I18n.t("Danh sách gạch đầu dòng", "Bulleted list")
                    enabled: menu.editable
                    onTriggered: menu.applyFormatList("lst_1")
                }
                ZMenuRow {
                    icon: "format_list_numbered"
                    label: I18n.t("Danh sách đánh số", "Numbered list")
                    enabled: menu.editable
                    onTriggered: menu.applyFormatList("lst_2")
                }
                ZMenuDivider {}
                ZMenuRow {
                    objectName: "editFormatClear"
                    icon: "format_clear"
                    label: I18n.t("Xóa định dạng", "Clear formatting")
                    shortcut: "Ctrl+Shift+N"
                    enabled: menu.hasText
                    onTriggered: menu.applyClearFormatting()
                }
            }
        }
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
        ZMenuDivider {
            visible: menu.formattingEnabled && menu.editable
        }
        ZMenuRow {
            id: formatParentRow
            objectName: "editMenuFormatting"
            visible: menu.formattingEnabled && menu.editable
            label: I18n.t("Định dạng", "Formatting")
            hasSubmenu: true
            onTriggered: menu.openFormatSubMenu()
            HoverHandler {
                id: formatParentHover
                onHoveredChanged: {
                    if (hovered) menu.openFormatSubMenu();
                    else formatSubLeaveTimer.restart();
                }
            }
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
