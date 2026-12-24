pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: thumbnail
    required property color railColor
    required property color dotColor
    required property color chatColor
    required property color bubbleColor

    anchors.fill: parent

    Rectangle {
        id: rail
        x: 4; y: 4
        width: 22
        height: thumbnail.height - 8
        radius: Theme.radiusSmall
        color: thumbnail.railColor

        Rectangle {
            width: 10; height: 10; radius: width / 2
            color: thumbnail.dotColor
            anchors.top: rail.top
            anchors.topMargin: 4
            anchors.horizontalCenter: rail.horizontalCenter
        }
    }

    Rectangle {
        id: chat
        x: 30; y: 4
        width: thumbnail.width - 34
        height: thumbnail.height - 8
        radius: Theme.radiusSmall
        color: thumbnail.chatColor

        Rectangle {
            width: Math.min(44, chat.width - 16); height: 18; radius: Theme.radiusSmall
            color: thumbnail.bubbleColor
            anchors.bottom: chat.bottom
            anchors.bottomMargin: 8
            anchors.right: chat.right
            anchors.rightMargin: 8
        }
    }
}
