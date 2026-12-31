pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ListView {
    id: strip

    signal thumbClicked(int index, int modifiers)

    reuseItems: true
    height: Theme.dp56
    orientation: ListView.Horizontal
    spacing: Theme.dp8
    clip: true
    model: ImageViewerState.items
    currentIndex: ImageViewerState.index
    highlightMoveDuration: 150
    onCurrentIndexChanged: strip.positionViewAtIndex(strip.currentIndex, ListView.Contain)

    delegate: Rectangle {
        id: thumbTile
        required property ImageViewerEntry modelData
        required property int index
        width: Theme.dp56
        height: Theme.dp56
        radius: Theme.dp6
        color: "transparent"
        border.width: thumbTile.index === ImageViewerState.index ? 2 : 0
        border.color: "#FFFFFF"
        opacity: thumbTile.index === ImageViewerState.index ? 1.0 : 0.55

        Image {
            anchors.fill: thumbTile
            anchors.margins: 2
            source: TextUtils.mediaSourceUrl(thumbTile.modelData.thumb !== "" ? thumbTile.modelData.thumb : thumbTile.modelData.url)
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            sourceSize.width: 112
            sourceSize.height: 112
        }
        Rectangle {
            visible: thumbTile.modelData.isVideo
            anchors.centerIn: thumbTile
            width: Theme.dp22
            height: Theme.dp22
            radius: width / 2
            color: "#99000000"
            ZIcon {
                anchors.centerIn: parent
                name: "play"
                size: 12
                color: "#FFFFFF"
            }
        }
        Rectangle {
            visible: ImageViewerState.selectedCount > 0 && ImageViewerState.isSelected(thumbTile.index)
            anchors.top: thumbTile.top
            anchors.right: thumbTile.right
            anchors.margins: Theme.dp3
            width: Theme.dp18
            height: Theme.dp18
            radius: width / 2
            color: Theme.zaloBlue
            ZIcon {
                anchors.centerIn: parent
                name: "check"
                size: 12
                color: "#FFFFFF"
            }
        }
        MouseArea {
            anchors.fill: thumbTile
            cursorShape: Qt.PointingHandCursor
            onClicked: function(mouse: MouseEvent): void {
                strip.thumbClicked(thumbTile.index, mouse.modifiers);
            }
        }
    }
}
