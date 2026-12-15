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
    color: ThemeManager.surfaceColor
    onVisibleChanged: if (!pinBar.visible) pinBar.expanded = false
    PinTopicView {
        id: pinTopPin
        source: pinBar.topPin
    }
    Rectangle {
        anchors.left: pinBar.left
        anchors.right: pinBar.right
        anchors.bottom: pinBar.bottom
        height: 1
        color: ThemeManager.borderColor
    }
    PinTopicRow {
        anchors.left: pinBar.left
        anchors.right: pinBarActions.left
        anchors.top: pinBar.top
        anchors.bottom: pinBar.bottom
        anchors.bottomMargin: 1
        topic: pinBar.topPin
        hoverable: false
        showMore: false
        onActivated: pinBar.detailRequested(pinTopPin.topicId)
    }
    RowLayout {
        id: pinBarActions
        anchors.right: pinBar.right
        anchors.rightMargin: 10
        anchors.verticalCenter: pinBar.verticalCenter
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
