pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZTile {
    id: segmentedOption
    property string value: ""
    property string label: ""
    readonly property SettingsSegmentedBar bar: segmentedOption.parent ? (segmentedOption.parent.parent as SettingsSegmentedBar) : null
    property alias tip: segmentedOption.tooltip
    property alias icon: segmentedOption.iconName
    signal chosen()

    onChosen: if (segmentedOption.bar) segmentedOption.bar.picked(segmentedOption.value)
    onClicked: segmentedOption.chosen()
    selected: segmentedOption.bar !== null && segmentedOption.bar.value === segmentedOption.value
    tooltipDelay: 0
    Layout.preferredWidth: segmentedOption.bar ? segmentedOption.bar.optionWidth : -1
    Layout.preferredHeight: segmentedOption.icon !== "" ? Theme.dp28 : Math.max(Theme.dp28, segmentLabel.implicitHeight + Theme.dp8)
    Layout.fillWidth: true
    Layout.fillHeight: true
    radius: Theme.dp(7)
    selectedTextColor: Theme.zaloBlueTonalText
    opacity: segmentedOption.available ? 1 : 0.5
    Accessible.role: Accessible.RadioButton
    Accessible.name: segmentedOption.label
    Accessible.checkable: true
    Accessible.checked: segmentedOption.selected
    Accessible.description: segmentedOption.tip

    ZText {
        id: segmentLabel
        anchors.centerIn: parent
        visible: segmentedOption.icon === ""
        width: Math.max(0, segmentedOption.width - Theme.dp8)
        horizontalAlignment: Text.AlignHCenter
        text: segmentedOption.label
        font.pixelSize: Theme.fontCompact
        font.weight: segmentedOption.selected ? Font.DemiBold : Font.Medium
        color: segmentedOption.selected ? Theme.zaloBlueTonalText : ThemeManager.textColor
        wrapMode: Text.WordWrap
    }
}
