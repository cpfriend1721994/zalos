pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: badge

    property string iconName: ""
    property int iconSize: 18
    property color iconColor: Theme.zaloBlueTonalText
    property real size: Theme.dp(36)

    implicitWidth: badge.size
    implicitHeight: badge.size
    radius: badge.size / 2
    color: Theme.zaloBlueLight

    ZIcon {
        anchors.centerIn: badge
        name: badge.iconName
        size: badge.iconSize
        color: badge.iconColor
    }
}
