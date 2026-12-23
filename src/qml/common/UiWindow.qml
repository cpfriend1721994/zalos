pragma Singleton
pragma ComponentBehavior: Bound
import QtQuick
import Zalos

QtObject {
    property var window: null
    property bool anyModalOpen: false
    property bool isChatFocused: false
    signal shortcutsRequested()
    signal dismissMenusRequested()
    readonly property Window windowItem: window as Window
    readonly property bool showing: windowItem ? (windowItem.visible && windowItem.visibility !== Window.Minimized) : true
}
