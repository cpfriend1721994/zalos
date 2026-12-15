pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: quickLikeButton
    required property string msgId
    required property bool reusing

    signal barOpened()
    signal barClosed()

    implicitWidth: 22
    implicitHeight: 22
    radius: 11
    color: quickLikeMouse.containsMouse ? ThemeManager.inputFillHoverColor : Theme.reactionBackground
    border.color: ThemeManager.borderColor
    border.width: 1
    Text {
        textFormat: Text.PlainText
        objectName: "quickReactEmoji"
        anchors.centerIn: parent
        opacity: quickLikeMouse.containsMouse ? 1.0 : 0.45
        text: ZaloClient.defaultReactionEmoji
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        renderType: Text.NativeRendering
    }
    MouseArea {
        id: quickLikeMouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: {
            ZaloClient.reactToMessage(quickLikeButton.msgId, ZaloClient.defaultReaction);
            quickReactBar.close();
        }
    }
    Timer {
        interval: 350
        running: quickLikeMouse.containsMouse && !quickReactBar.visible
        onTriggered: quickReactBar.open()
    }
    Timer {
        interval: 250
        running: quickReactBar.visible && !quickLikeMouse.containsMouse && !quickReactBarHover.hovered
        onTriggered: quickReactBar.close()
    }
    ZPopupMenu {
        id: quickReactBar
        objectName: "quickReactBar"
        x: Math.round((quickLikeButton.width - width) / 2)
        y: -height - Theme.dp(6)
        minMenuWidth: 0
        margins: Theme.dp(4)
        padding: Theme.dp(4)
        cornerRadius: height / 2
        onOpened: quickLikeButton.barOpened()
        onClosed: quickLikeButton.barClosed()
        contentItem: Row {
            spacing: Theme.dp(2)
            HoverHandler { id: quickReactBarHover }
            Repeater {
                model: TextUtils.sliceList(ZaloClient.defaultReactionOptions(), 0, 6)
                delegate: Rectangle {
                    id: quickReactItem
                    ReactionOptionView {
                        id: quickReactView
                        source: quickReactItem.modelData
                    }
                    required property var modelData
                    objectName: "quickReactOption"
                    width: Theme.dp(32)
                    height: Theme.dp(32)
                    radius: width / 2
                    color: quickReactItemMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    Text {
                        textFormat: Text.PlainText
                        anchors.centerIn: parent
                        text: quickReactView.emoji
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontTitle
                        scale: quickReactItemMouse.containsMouse ? 1.2 : 1.0
                        Behavior on scale { enabled: !quickLikeButton.reusing; NumberAnimation { duration: 120; easing.type: Easing.OutQuad } }
                    }
                    MouseArea {
                        id: quickReactItemMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            ZaloClient.reactToMessage(quickLikeButton.msgId, quickReactView.key);
                            quickReactBar.close();
                        }
                    }
                }
            }
        }
    }
}
