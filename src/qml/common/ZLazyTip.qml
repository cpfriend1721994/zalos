import QtQuick
import Zalos

QtObject {
    id: root

    property Item host: null
    property bool shown: false
    property int openDelay: 0
    property string text: ""
    property ZTip tip: null

    function sync(): void {
        if (root.shown && root.tip === null && root.host !== null) {
            const component = Qt.createComponent("Zalos", "ZTip");
            const created = component.createObject(root.host) as ZTip;
            if (created === null) return;
            created.openDelay = root.openDelay;
            created.text = root.text;
            created.shown = true;
            root.tip = created;
        } else if (!root.shown && root.tip !== null) {
            root.tip.destroy();
            root.tip = null;
        }
    }

    onShownChanged: root.sync()
    onHostChanged: root.sync()
    onTextChanged: {
        if (root.tip !== null) root.tip.text = root.text;
    }
    Component.onDestruction: {
        if (root.tip !== null) root.tip.destroy();
    }
}
