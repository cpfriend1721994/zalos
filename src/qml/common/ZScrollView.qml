import QtQuick
import QtQuick.Templates as T
import Zalos

T.ScrollView {
    id: control

    T.ScrollBar.vertical: ZScrollBar {
        parent: control
        x: control.mirrored ? 0 : control.width - width
        y: control.topPadding
        height: control.availableHeight
    }

    T.ScrollBar.horizontal: ZScrollBar {
        parent: control
        x: control.leftPadding
        y: control.height - height
        width: control.availableWidth
    }
}
