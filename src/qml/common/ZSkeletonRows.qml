pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: root

    property int rows: 8
    property real rowSpacing: Theme.dp14

    Column {
        id: skeletonColumn
        anchors.fill: parent
        anchors.margins: Theme.dp12
        spacing: root.rowSpacing

        SequentialAnimation on opacity {
            running: Theme.motion > 0 && root.visible && UiWindow.showing
            loops: Animation.Infinite
            NumberAnimation { to: 0.45; duration: 700; easing.type: Easing.InOutQuad }
            NumberAnimation { to: 1.0; duration: 700; easing.type: Easing.InOutQuad }
        }

        Repeater {
            model: root.rows
            delegate: Row {
                id: skeletonRow
                required property int index
                width: skeletonColumn.width
                spacing: Theme.dp12

                Rectangle {
                    id: avatarBlock
                    width: Theme.dp40
                    height: Theme.dp40
                    radius: width / 2
                    color: ThemeManager.inputFillColor
                }

                Column {
                    id: textCol
                    anchors.verticalCenter: avatarBlock.verticalCenter
                    width: skeletonRow.width - avatarBlock.width - skeletonRow.spacing
                    spacing: Theme.dp8

                    Rectangle {
                        width: skeletonRow.index % 3 === 0 ? textCol.width * 0.55 : textCol.width * 0.4
                        height: Theme.dp10
                        radius: height / 2
                        color: ThemeManager.inputFillColor
                    }

                    Rectangle {
                        width: skeletonRow.index % 2 === 0 ? textCol.width * 0.85 : textCol.width * 0.7
                        height: Theme.dp8
                        radius: height / 2
                        color: ThemeManager.inputFillColor
                    }
                }
            }
        }
    }
}
