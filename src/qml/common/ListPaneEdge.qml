pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

PaneSplitterItem {
    z: 5
    objectName: "listPaneEdge"
    chosen: ZaloClient.settings.sidebarWidth
    Layout.leftMargin: -Theme.dp2
    Layout.rightMargin: -Theme.dp6
    Layout.fillHeight: true
    onResized: function(width: int): void { ZaloClient.settings.sidebarWidth = width; }
}
