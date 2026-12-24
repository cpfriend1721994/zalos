import QtQuick
import Zalos

Rectangle {
    id: root
    property int count: 0
    property real size: 18
    property real sidePadding: 5
    property alias fontPixelSize: label.font.pixelSize
    property alias fontWeight: label.font.weight

    visible: root.count > 0
    implicitWidth: Math.max(Theme.dp(root.size), label.implicitWidth + Theme.dp(root.sidePadding * 2))
    implicitHeight: Theme.dp(root.size)
    radius: height / 2
    color: Theme.badgeRed

    ZText {
        id: label
        anchors.centerIn: parent
        text: root.count > 99 ? "99+" : TextUtils.numberText(root.count)
        color: Theme.textOnColor
        font.pixelSize: Theme.fontCaption
        font.weight: Font.DemiBold
    }
}
