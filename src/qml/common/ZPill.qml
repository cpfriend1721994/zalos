pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: pill

    property string text: ""
    property color textColor: Theme.zaloBlueTonalText
    property real textSize: Theme.fontCaption
    property int textWeight: Font.DemiBold
    readonly property real textHeight: label.implicitHeight
    property real sidePadding: Theme.dp8

    implicitWidth: label.implicitWidth + pill.sidePadding * 2
    implicitHeight: Theme.dp20
    radius: pill.height / 2
    color: Theme.zaloBlueLight

    ZText {
        id: label
        anchors.centerIn: pill
        text: pill.text
        font.pixelSize: pill.textSize
        font.weight: pill.textWeight
        color: pill.textColor
    }
}
