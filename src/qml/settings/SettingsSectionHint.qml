pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZText {
    Layout.fillWidth: true
    font.pixelSize: Theme.fontSmall
    color: ThemeManager.secondaryTextColor
    wrapMode: Text.WordWrap
}
