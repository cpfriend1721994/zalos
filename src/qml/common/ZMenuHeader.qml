pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZText {
    id: header
    Layout.fillWidth: true
    Layout.preferredHeight: Math.ceil(header.implicitHeight)
    Layout.leftMargin: Theme.dp(10)
    Layout.rightMargin: Theme.dp(10)
    Layout.topMargin: Theme.dp(4)
    Layout.bottomMargin: Theme.dp(4)
    elide: Text.ElideRight
    font.weight: Font.DemiBold
}
