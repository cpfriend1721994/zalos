pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Flow {
    id: tileFlow
    property int count: 1
    readonly property int fitting: Math.max(2, Math.min(tileFlow.count, Math.floor((tileFlow.width + tileFlow.spacing) / (Theme.dp96 + tileFlow.spacing))))
    readonly property int columns: tileFlow.count === 4 && tileFlow.fitting === 3 ? 2 : tileFlow.fitting
    readonly property real tileWidth: Math.max(0, (tileFlow.width - tileFlow.spacing * (tileFlow.columns - 1)) / tileFlow.columns - 0.01)
    Layout.fillWidth: true
    spacing: Theme.dp8
}
