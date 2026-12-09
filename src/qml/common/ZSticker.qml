pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import Zalos

Item {
    id: root
    property var info: ({})
    property string fallbackUrl: ""
    property bool playing: true
    readonly property bool windowShowing: UiWindow.showing

    StickerInfoView {
        id: stickerInfo
        source: root.info
    }

    readonly property string stillUrl: stickerInfo.url.length > 0 ? stickerInfo.url : root.fallbackUrl
    readonly property string animatedUrl: stickerInfo.animatedUrl
    readonly property string spriteUrl: stickerInfo.spriteUrl
    readonly property int frames: stickerInfo.frames
    readonly property int duration: stickerInfo.duration
    readonly property bool spriteMode: root.animatedUrl.length === 0 && root.spriteUrl.length > 0 && root.frames > 1
    readonly property AnimatedImage animatedItem: animLoader.item as AnimatedImage
    readonly property int status: animatedItem && animatedItem.status === Image.Ready ? Image.Ready
                                  : spriteImage.status === Image.Ready ? Image.Ready : stillImage.status
    property int frame: 0
    readonly property real side: Math.min(width, height)

    Rectangle {
        anchors.fill: parent
        radius: Theme.dp(8)
        color: Theme.mediaPlaceholder
        opacity: 0.55
        visible: root.status !== Image.Ready
    }

    Image {
        id: stillImage
        anchors.fill: parent
        source: root.stillUrl
        asynchronous: true
        cache: true
        fillMode: Image.PreserveAspectFit
        sourceSize.width: Math.max(1, Math.ceil(root.width))
        visible: !(root.animatedItem && root.animatedItem.status === Image.Ready)
                 && !(root.spriteMode && spriteImage.status === Image.Ready)
    }

    Loader {
        id: animLoader
        anchors.fill: parent
        active: root.animatedUrl.length > 0
        sourceComponent: AnimatedImage {
            source: root.animatedUrl
            cache: false
            fillMode: Image.PreserveAspectFit
            playing: root.playing && visible && root.windowShowing
            visible: status === Image.Ready
        }
    }

    Item {
        anchors.centerIn: parent
        width: root.side
        height: root.side
        clip: true
        visible: root.spriteMode && spriteImage.status === Image.Ready
        Image {
            id: spriteImage
            source: root.spriteMode ? root.spriteUrl : ""
            asynchronous: true
            cache: true
            height: root.side
            width: root.side * root.frames
            x: -root.frame * root.side
            fillMode: Image.Stretch
            sourceSize.height: Math.max(1, Math.ceil(root.side))
        }
    }
    Timer {
        interval: root.duration
        repeat: true
        running: root.spriteMode && root.playing && root.visible && root.windowShowing && spriteImage.status === Image.Ready
        onTriggered: root.frame = (root.frame + 1) % root.frames
    }
}
