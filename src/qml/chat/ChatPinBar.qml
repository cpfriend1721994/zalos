pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: pinBar
    objectName: "pinBar"
    property bool expanded: false
    readonly property var topPin: ZaloClient.pins.pins.length > 0 ? ZaloClient.pins.pins[0] : ({})
    signal detailRequested(string topicId)
    signal menuRequested(var topic, Item anchor)
    visible: ZaloClient.pins.pins.length > 0
    height: Theme.dp56
    color: ThemeManager.pinBarColor
    onVisibleChanged: if (!pinBar.visible) pinBar.expanded = false
    PinTopicView {
        id: pinTopPin
        source: pinBar.topPin
    }
    Loader {
        anchors.fill: pinBar
        active: ZaloClient.pins.pins.length > 0
        sourceComponent: Item {
            id: pinBody
            PinTopicRow {
                anchors.left: pinBody.left
                anchors.right: pinBarActions.left
                anchors.top: pinBody.top
                anchors.bottom: pinBody.bottom
                topic: pinBar.topPin
                hoverColor: ThemeManager.hoverClearColor
                showMore: false
                subtleColor: ThemeManager.secondaryTextColor
                onClicked: pinBar.detailRequested(pinTopPin.topicId)
            }
            RowLayout {
                id: pinBarActions
                anchors.right: pinBody.right
                anchors.rightMargin: 10
                anchors.verticalCenter: pinBody.verticalCenter
                spacing: 6
                PinListToggle {
                    visible: ZaloClient.pins.pins.length > 1
                    text: I18n.t("+%1 ghim", "+%1 pins").arg(ZaloClient.pins.pins.length - 1)
                    onClicked: pinBar.expanded = true
                }
                PinMoreButton {
                    id: pinBarMore
                    onClicked: pinBar.menuRequested(pinBar.topPin, pinBarMore)
                }
            }
        }
    }
}
