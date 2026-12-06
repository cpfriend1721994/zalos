pragma Singleton
import QtQuick
import Zalos

QtObject {
    property var window: null
    signal shortcutsRequested()
    readonly property Window windowItem: window as Window
    readonly property bool showing: windowItem ? (windowItem.visible && windowItem.visibility !== Window.Minimized) : true
}
