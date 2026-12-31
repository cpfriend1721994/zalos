pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: noteBlock
    required property string part
    required property real maxWidth
    property string bodyText: ""
    property string noteText: ""
    property bool isDone: false
    default property alias actions: actionFlow.data

    spacing: Theme.dp4

    ZDivider {}

    ZText {
        objectName: noteBlock.part + "Text"
        visible: noteBlock.isDone
        Layout.fillWidth: true
        Layout.maximumWidth: noteBlock.maxWidth
        text: noteBlock.bodyText
        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
        font.pixelSize: Theme.fontBodyLarge
    }

    ZHint {
        objectName: noteBlock.part + "Note"
        Layout.fillWidth: true
        Layout.maximumWidth: noteBlock.maxWidth
        text: noteBlock.noteText
        wrapMode: Text.Wrap
    }

    Flow {
        id: actionFlow
        Layout.fillWidth: true
        Layout.maximumWidth: noteBlock.maxWidth
        spacing: Theme.dp12
    }
}
