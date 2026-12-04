pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Text {
    Layout.fillWidth: true
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontSmall
    color: ThemeManager.secondaryTextColor
    wrapMode: Text.WordWrap
}
