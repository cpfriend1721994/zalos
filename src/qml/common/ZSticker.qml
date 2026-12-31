pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: root
    property var info: ({})
    property string fallbackUrl: ""
    property bool playing: true

    StickerInfoView {
        id: stickerInfo
        source: root.info
    }

    readonly property string stillUrl: stickerInfo.url !== "" ? stickerInfo.url : root.fallbackUrl
    readonly property string animatedUrl: stickerInfo.animatedUrl
    readonly property string spriteUrl: stickerInfo.spriteUrl
    readonly property int frames: stickerInfo.frames
    readonly property int duration: stickerInfo.duration
    readonly property bool spriteMode: root.animatedUrl === "" && root.spriteUrl !== "" && root.frames > 1
    readonly property AnimatedImage animatedItem: animLoader.item as AnimatedImage
    readonly property int status: animatedItem && animatedItem.status === Image.Ready ? Image.Ready
                                  : spriteImage.status === Image.Ready ? Image.Ready : stillImage.status
    property int frame: 0
    property int retryAttempt: 0
    property bool reloading: false
    readonly property int retryRevision: ZaloClient.imageRetryRevision
    readonly property real side: Math.min(width, height)

    onStillUrlChanged: root.retryAttempt = 0
    onRetryRevisionChanged: {
        root.retryAttempt = 0;
        if (stillImage.status === Image.Error) root.reload();
    }

    function reload(): void {
        root.reloading = true;
        root.reloading = false;
    }

    Timer {
        interval: root.retryAttempt === 0 ? 2000 : (root.retryAttempt === 1 ? 5000 : 15000)
        running: stillImage.status === Image.Error && root.status !== Image.Ready && root.retryAttempt < 3
                 && root.visible && UiWindow.showing
        onTriggered: {
            root.retryAttempt = root.retryAttempt + 1;
            root.reload();
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: Theme.dp8
        color: Theme.mediaPlaceholder
        opacity: 0.55
        visible: root.status !== Image.Ready
    }

    Image {
        id: stillImage
        anchors.fill: parent
        source: root.reloading ? "" : root.stillUrl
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
        active: root.animatedUrl !== "" && root.playing
        sourceComponent: AnimatedImage {
            source: root.animatedUrl
            asynchronous: true
            cache: false
            fillMode: Image.PreserveAspectFit
            playing: root.playing && visible && UiWindow.showing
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
            source: root.spriteMode && !root.reloading ? root.spriteUrl : ""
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
        running: root.spriteMode && root.playing && root.visible && UiWindow.showing && spriteImage.status === Image.Ready
        onTriggered: root.frame = (root.frame + 1) % root.frames
    }
}
