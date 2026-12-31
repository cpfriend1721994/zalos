pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Text {
    Layout.fillWidth: true
    wrapMode: Text.WordWrap
    textFormat: Text.PlainText
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontSmall
    color: ThemeManager.secondaryTextColor
}
