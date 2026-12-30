pragma Singleton
pragma ComponentBehavior: Bound
import QtQuick
import Zalos

QtObject {
    property var window: null
    property bool anyModalOpen: false
    property bool isChatFocused: false
    property Item tooltipItem: null
    property string tooltipText: ""
    property int tooltipDelay: 350
    signal dismissMenusRequested()
    readonly property Window windowItem: window as Window
    readonly property bool showing: windowItem ? (windowItem.visible && windowItem.visibility !== Window.Minimized) : true

    function showTooltip(item: Item, text: string, delay: int): void {
        if (item === null || text === "") {
            hideTooltip(item);
            return;
        }
        tooltipItem = item;
        tooltipText = text;
        tooltipDelay = delay;
    }

    function hideTooltip(item: Item): void {
        if (item !== null && tooltipItem !== item) return;
        tooltipItem = null;
        tooltipText = "";
    }
}
