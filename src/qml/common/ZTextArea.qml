pragma ComponentBehavior: Bound
import QtQuick
import Zalos

TextEdit {
    id: control
    property string placeholderText: ""
    property color placeholderTextColor: ThemeManager.placeholderColor
    property real leftPadding: 0
    property real rightPadding: 0
    property real topPadding: 0
    color: ThemeManager.textColor
    selectionColor: ThemeManager.accentColor
    selectedTextColor: ThemeManager.selectionTextColor
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody
    wrapMode: TextEdit.Wrap
    selectByMouse: true

    Text {
        x: control.leftPadding
        y: control.topPadding
        width: Math.max(0, control.width - control.leftPadding - control.rightPadding)
        clip: true
        visible: control.length === 0 && control.preeditText === "" && control.placeholderText !== ""
        text: control.placeholderText
        color: control.placeholderTextColor
        font: control.font
        elide: Text.ElideRight
        textFormat: Text.PlainText
    }
}
