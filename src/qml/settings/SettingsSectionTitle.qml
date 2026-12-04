pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Text {
    Layout.fillWidth: true
    font.family: Theme.fontFamily
    font.weight: Font.DemiBold
    font.pixelSize: Theme.fontSubtitle
    color: ThemeManager.textColor
    wrapMode: Text.WordWrap
}
