pragma ComponentBehavior: Bound
import QtQuick
import Zalos

QtObject {
    id: root

    property Item host: null
    property bool shown: false
    property int openDelay: 0
    property string text: ""

    function sync(): void {
        if (root.shown && root.host !== null && root.text !== "") {
            Tooltips.show(root.host, root.text, root.openDelay);
        } else {
            Tooltips.hide(root.host);
        }
    }

    onShownChanged: root.sync()
    onHostChanged: root.sync()
    onTextChanged: root.sync()
    Component.onDestruction: Tooltips.hide(root.host)
}
