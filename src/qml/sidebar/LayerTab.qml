pragma ComponentBehavior: Bound
import QtQuick
import Zalos

LayerTabItem {
    id: layerTab

    required title
    fontPx: Theme.fontBody

    Accessible.role: Accessible.PageTab
    Accessible.name: layerTab.title
    Accessible.onPressAction: layerTab.click()
}
