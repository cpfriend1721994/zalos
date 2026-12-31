pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: segmentedOption
    property string label: ""
    property bool selected: false
    property bool available: true
    property string tip: ""
    property string icon: ""
    signal chosen()

    Layout.fillWidth: true
    Layout.fillHeight: true
    implicitHeight: segmentedOption.icon !== "" ? Theme.dp(28) : Math.max(Theme.dp(28), segmentLabel.implicitHeight + Theme.dp(8))
    radius: Theme.dp(7)
    Accessible.role: Accessible.RadioButton
    Accessible.name: segmentedOption.label
    Accessible.checkable: true
    Accessible.checked: segmentedOption.selected
    Accessible.description: segmentedOption.tip
    Accessible.onPressAction: if (segmentedOption.available) segmentedOption.chosen()
    opacity: segmentedOption.available ? 1 : 0.5
    color: selected ? ThemeManager.selectedColor
                    : (segmentMouse.containsMouse && segmentedOption.available ? ThemeManager.hoverColor : ThemeManager.hoverClearColor)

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
    }

    ZLazyTip {
        host: segmentedOption
        shown: segmentMouse.containsMouse
        text: segmentedOption.tip
    }
}
