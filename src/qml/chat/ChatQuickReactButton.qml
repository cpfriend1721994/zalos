pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: quickLikeButton
    required property string msgId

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
        text: ZaloClient.settings.defaultReactionEmoji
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
            ZaloClient.reactionBoard.react(quickLikeButton.msgId, ZaloClient.settings.defaultReaction);
            quickReactLazy.close();
        }
    }
    Timer {
        interval: 350
        running: quickLikeMouse.containsMouse && !quickReactLazy.opened
        onTriggered: quickReactLazy.open()
    }
    LazyPopup {
        id: quickReactLazy
        destroyOnClose: true
        ZPopupMenu {
            id: quickReactBar
            objectName: "quickReactBar"
            x: Math.round((quickLikeButton.width - quickReactBar.width) / 2)
            y: -quickReactBar.height - Theme.dp6
            minMenuWidth: 0
            margins: Theme.dp4
            padding: Theme.dp4
            cornerRadius: quickReactBar.height / 2
            onOpened: quickLikeButton.barOpened()
            onClosed: quickLikeButton.barClosed()
            Timer {
                interval: 250
                running: quickReactBar.visible && !quickLikeMouse.containsMouse && !quickReactBarHover.hovered
                onTriggered: quickReactBar.close()
            }
            contentItem: ChatReactionStrip {
                msgId: quickLikeButton.msgId
                onPicked: quickReactBar.close()
                HoverHandler { id: quickReactBarHover }
            }
        }
    }
}
