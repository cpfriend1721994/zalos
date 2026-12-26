pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: segmentedOption
    property string label: ""
    property bool selected: false
    property bool plain: false
    property bool available: true
    property string tip: ""
    property string icon: ""
    signal chosen()

    Layout.fillWidth: true
    implicitHeight: Math.max(Theme.dp(34), segmentLabel.implicitHeight + Theme.dp(10))
    radius: Theme.radiusRound
    Accessible.role: Accessible.RadioButton
    Accessible.name: segmentedOption.label
    Accessible.checkable: true
    Accessible.checked: segmentedOption.selected
    Accessible.description: segmentedOption.tip
    Accessible.onPressAction: if (segmentedOption.available) segmentedOption.chosen()
    opacity: segmentedOption.available ? 1 : 0.5
    readonly property color idleColor: segmentedOption.plain ? "#00000000" : ThemeManager.hoverClearColor
    color: selected ? Theme.zaloBlueLight
                    : (segmentMouse.containsMouse && segmentedOption.available ? ThemeManager.hoverColor : segmentedOption.idleColor)
    border.width: segmentedOption.plain && !segmentedOption.selected ? 1 : 0
    border.color: ThemeManager.borderColor

    ZText {
        id: segmentLabel
        anchors.centerIn: parent
        visible: segmentedOption.icon === ""
        width: Math.max(0, segmentedOption.width - Theme.dp(8))
        horizontalAlignment: Text.AlignHCenter
        text: segmentedOption.label
        font.weight: segmentedOption.selected ? Font.DemiBold : Font.Normal
        color: segmentedOption.selected ? Theme.zaloBlueTonalText : ThemeManager.textColor
        wrapMode: Text.WordWrap
    }

    ZIcon {
        anchors.centerIn: parent
        visible: segmentedOption.icon !== ""
        name: segmentedOption.icon
        size: 16
        color: segmentedOption.selected ? Theme.zaloBlueTonalText : ThemeManager.textColor
    }

    MouseArea {
        id: segmentMouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: segmentedOption.available ? Qt.PointingHandCursor : Qt.ForbiddenCursor
        onClicked: if (segmentedOption.available) segmentedOption.chosen()

        Loader {
            anchors.fill: segmentMouse
            active: segmentMouse.containsMouse && segmentedOption.tip !== ""
            sourceComponent: ZTip {
                id: optionTip
                objectName: "optionTip"
                width: Math.min(optionTip.implicitWidth, Theme.dp(300))
                margins: Theme.dp(6)
                shown: true
                text: segmentedOption.tip
            }
        }
    }
}
