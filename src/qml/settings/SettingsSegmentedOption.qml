pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: segmentedOption
    property string label: ""
    property bool selected: false
    property bool plain: false
    signal chosen()

    Layout.fillWidth: true
    implicitHeight: Math.max(Theme.dp(34), segmentLabel.implicitHeight + Theme.dp(10))
    radius: Theme.radiusRound
    Accessible.role: Accessible.RadioButton
    Accessible.name: segmentedOption.label
    Accessible.checkable: true
    Accessible.checked: segmentedOption.selected
    Accessible.onPressAction: segmentedOption.chosen()
    readonly property color idleColor: segmentedOption.plain ? "#00000000" : ThemeManager.hoverClearColor
    color: selected ? Theme.zaloBlueLight
                    : (segmentMouse.containsMouse ? ThemeManager.hoverColor : segmentedOption.idleColor)
    border.width: segmentedOption.plain && !segmentedOption.selected ? 1 : 0
    border.color: ThemeManager.borderColor

    Text {
        textFormat: Text.PlainText
        id: segmentLabel
        anchors.centerIn: parent
        width: Math.max(0, parent.width - Theme.dp(8))
        horizontalAlignment: Text.AlignHCenter
        text: segmentedOption.label
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBody
        font.weight: segmentedOption.selected ? Font.DemiBold : Font.Normal
        color: segmentedOption.selected ? Theme.zaloBlueTonalText : ThemeManager.textColor
        wrapMode: Text.WordWrap
    }

    MouseArea {
        id: segmentMouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: segmentedOption.chosen()
    }
}
