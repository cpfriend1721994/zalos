import QtQuick
import QtQuick.Layouts
import Zalos

Text {
    textFormat: Text.PlainText
    Layout.fillWidth: true
    Layout.leftMargin: Theme.dp(10)
    Layout.rightMargin: Theme.dp(10)
    Layout.topMargin: Theme.dp(4)
    Layout.bottomMargin: Theme.dp(4)
    elide: Text.ElideRight
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody
    font.weight: Font.DemiBold
    color: ThemeManager.textColor
}
