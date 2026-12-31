pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ZPopupBase {
    id: popup
    padding: Theme.dp12
    function snapEdges(): void {
        PopupPlacement.snapPopupBackground(popup);
    }
    Connections {
        target: UiWindow
        function onDismissMenusRequested(): void {
            if (!popup.modal && popup.visible) popup.close();
        }
    }
    onOpened: popup.snapEdges()
    onXChanged: if (popup.opened) popup.snapEdges()
    onYChanged: if (popup.opened) popup.snapEdges()
    onWidthChanged: if (popup.opened) popup.snapEdges()
    onHeightChanged: if (popup.opened) popup.snapEdges()
    background: ZSurface {
        border.color: ThemeManager.popupBorderColor
        radius: Theme.dp8
    }
}
