pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: segmentedBar
    property string value: ""
    property int columns: 4
    property real maxOptionWidth: Theme.dp(110)
    readonly property SettingsRow hostRow: segmentedBar.parent ? (segmentedBar.parent.parent as SettingsRow) : null
    readonly property int optionCount: Math.max(1, optionGrid.children.length)
    readonly property real optionWidth: segmentedBar.hostRow
        ? Math.min(segmentedBar.maxOptionWidth, (segmentedBar.hostRow.width - Theme.dp(32 + 2 * segmentedBar.optionCount)) / segmentedBar.optionCount)
        : -1
    default property alias options: optionGrid.data
    signal picked(string choice)

    implicitWidth: optionGrid.implicitWidth + Theme.dp(6)
    implicitHeight: optionGrid.implicitHeight + Theme.dp(6)
    radius: Theme.radiusMedium
    color: ThemeManager.controlFillColor

    GridLayout {
        id: optionGrid
        x: Theme.dp(3)
        y: Theme.dp(3)
        width: segmentedBar.width - Theme.dp(6)
        columns: segmentedBar.columns
        columnSpacing: Theme.dp(2)
        rowSpacing: Theme.dp(2)
    }
}
