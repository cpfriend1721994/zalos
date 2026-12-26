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
    height: Theme.dp(56)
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
                hoverable: false
                showMore: false
                subtleColor: ThemeManager.secondaryTextColor
                onActivated: pinBar.detailRequested(pinTopPin.topicId)
            }
            RowLayout {
                id: pinBarActions
                anchors.right: pinBody.right
                anchors.rightMargin: 10
                anchors.verticalCenter: pinBody.verticalCenter
                spacing: 6
                Rectangle {
                    id: pinMoreBox
                    visible: ZaloClient.pins.pins.length > 1
                    Layout.preferredHeight: 26
                    Layout.preferredWidth: pinMoreLabel.implicitWidth + 34
                    radius: 4
                    border.color: ThemeManager.borderColor
                    color: pinMoreMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    ZText {
                        id: pinMoreLabel
                        anchors.left: pinMoreBox.left
                        anchors.leftMargin: 10
                        anchors.verticalCenter: pinMoreBox.verticalCenter
                        text: I18n.t("+%1 ghim", "+%1 pins").arg(ZaloClient.pins.pins.length - 1)
                        font.pixelSize: Theme.fontSmall
                        font.weight: Font.Normal
                    }
                    ZIcon {
                        anchors.right: pinMoreBox.right
                        anchors.rightMargin: 6
                        anchors.verticalCenter: pinMoreBox.verticalCenter
                        name: "chevron_down"
                        size: 16
                        color: ThemeManager.iconColor
                    }
                    MouseArea {
                        id: pinMoreMouse
                        anchors.fill: pinMoreBox
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: pinBar.expanded = true
                    }
                }
                PinMoreButton {
                    id: pinBarMore
                    onClicked: pinBar.menuRequested(pinBar.topPin, pinBarMore)
                }
            }
        }
    }
}
