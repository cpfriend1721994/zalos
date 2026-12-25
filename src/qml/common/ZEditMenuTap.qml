pragma ComponentBehavior: Bound
import QtQuick
import Zalos

TapHandler {
    id: tap
    required property Item field
    property bool formattingEnabled: false
    property ZEditMenu menu: null
    signal formatStyleRequested(string style)
    signal formatListRequested(string listStyle)
    signal clearFormattingRequested()
    readonly property Component menuComponent: Component {
        ZEditMenu {
            objectName: "editMenu"
            target: tap.field
            formattingEnabled: tap.formattingEnabled
            onFormatStyleRequested: function(style: string): void { tap.formatStyleRequested(style); }
            onFormatListRequested: function(listStyle: string): void { tap.formatListRequested(listStyle); }
            onClearFormattingRequested: tap.clearFormattingRequested()
        }
    }
    function ensureMenu(): ZEditMenu {
        if (!tap.menu) tap.menu = tap.menuComponent.createObject(tap.field) as ZEditMenu;
        return tap.menu;
    }
    acceptedButtons: Qt.RightButton
    onTapped: function(point: QEventPoint): void {
        const x = point.position.x;
        const y = point.position.y;
        const popup = tap.ensureMenu();
        popup.openAt(Qt.point(x, y));
    }
}
