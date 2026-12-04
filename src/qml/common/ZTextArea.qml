import QtQuick
import QtQuick.Templates as T
import Zalos

T.TextArea {
    id: control
    color: ThemeManager.textColor
    placeholderTextColor: ThemeManager.placeholderColor
    selectionColor: ThemeManager.accentColor
    selectedTextColor: "#FFFFFF"
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody
    wrapMode: TextEdit.Wrap
    padding: 0
    background: null
}
