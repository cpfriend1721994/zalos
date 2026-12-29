pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: mediaBox
    required property MessageExtraView extra
    required property string messageType
    required property string href
    required property string mediaUrl
    required property bool mediaTooLarge
    required property real ts
    required property real maxBubble
    required property real listWidth
    required property bool inViewport
    required property bool bubbleless

    signal menuRequested(Item item, real mx, real my)
    signal viewerRequested()

    readonly property bool hasVideoSource: mediaBox.messageType === "video" && mediaBox.href !== ""
    readonly property real declW: mediaBox.extra.mediaWidth
    readonly property real declH: mediaBox.extra.mediaHeight
    property real imgW: 0
    property real imgH: 0
    readonly property string sizeKey: mediaBox.mediaUrl
    onSizeKeyChanged: {
        imgW = 0;
        imgH = 0;
        captureSize();
    }
    function captureSize(): void {
        if (imgW > 0 || mediaImg.status !== Image.Ready) return;
        if (mediaImg.implicitImageWidth > 0 && mediaImg.implicitImageHeight > 0) {
            imgW = mediaImg.implicitImageWidth;
            imgH = mediaImg.implicitImageHeight;
        }
    }
    readonly property bool useDeclared: declW > 0 && declH > 0
        && (imgW <= 0 || imgH <= 0 || Math.abs(declW / declH - imgW / imgH) <= 0.03 * (imgW / imgH))
    readonly property real srcW: useDeclared ? declW : (imgW > 0 ? imgW : 240)
    readonly property real srcH: useDeclared ? declH : (imgH > 0 ? imgH : 180)
    readonly property real maxW: Math.max(150, Math.min(mediaBox.maxBubble, mediaBox.listWidth - 110))
    readonly property real fit: Math.min(maxW / srcW, 380 / srcH, 1.0)
    readonly property bool declared: declW > 0 && declH > 0
    readonly property real declFit: declared ? Math.min(maxW / declW, 380 / declH, 1.0) : 1.0
    implicitWidth: Math.max(120, Math.round(srcW * fit))
    implicitHeight: Math.max(48, Math.round(srcH * fit))

    ZRoundedImage {
        id: mediaImg
        anchors.fill: parent
        cache: false
        autoRetryRecent: mediaBox.ts > 0 && (TextUtils.nowMs() - mediaBox.ts) < 300000
        errorGlyph: false
        animate: mediaBox.inViewport
        source: mediaBox.mediaUrl
        animatedSource: mediaBox.extra.animatedUrl
        fillMode: Image.PreserveAspectFit
        sourceSize.width: Math.min(640, Math.max(240, Math.round(mediaBox.declW * mediaBox.declFit)))
        sourceSize.height: Math.min(480, Math.max(180, Math.round(mediaBox.declH * mediaBox.declFit)))
        topOnly: !mediaBox.bubbleless
        onStatusChanged: {
            measureTimer.restart();
            if (mediaImg.status === Image.Error) ZaloClient.noteMediaFailure(mediaBox.mediaUrl);
        }
        Component.onCompleted: mediaBox.captureSize()
    }
    Timer {
        id: measureTimer
        interval: 0
        onTriggered: mediaBox.captureSize()
    }
    Loader {
        anchors.centerIn: mediaBox
        active: mediaImg.status === Image.Error && !mediaBox.hasVideoSource
        sourceComponent: ColumnLayout {
            objectName: "mediaExpiredHint"
            spacing: 6
            ZIcon {
                Layout.alignment: Qt.AlignHCenter
                name: mediaBox.messageType === "video" ? "video" : "image"
                size: 24
                color: ThemeManager.secondaryTextColor
            }
            ZText {
                Layout.alignment: Qt.AlignHCenter
                text: mediaBox.mediaTooLarge
                      ? I18n.t("Ảnh quá lớn để hiển thị", "Photo too large to display")
                      : (mediaBox.messageType === "video" ? I18n.t("Không mở được video", "Couldn't open this video")
                                                          : I18n.t("Không mở được ảnh", "Couldn't open this photo"))
                font.pixelSize: Theme.fontSmall
            }
            ZText {
                Layout.alignment: Qt.AlignHCenter
                visible: !mediaBox.mediaTooLarge
                text: I18n.t("Nhấn để thử lại", "Click to retry")
                font.pixelSize: Theme.fontCaption
                color: Theme.zaloBlue
            }
        }
    }
    Rectangle {
        anchors.fill: parent
        radius: 8
        color: Theme.mediaHover
        visible: mediaMouse.containsMouse
    }
    Loader {
        anchors.centerIn: mediaBox
        active: mediaBox.messageType === "video" && (mediaBox.hasVideoSource || mediaImg.status !== Image.Error)
        sourceComponent: Rectangle {
            id: playBadge
            implicitWidth: Theme.dp(44)
            implicitHeight: Theme.dp(44)
            radius: playBadge.width / 2
            color: "#8C000000"
            ZIcon { anchors.centerIn: playBadge; name: "play"; size: 26; color: "#FFFFFF" }
        }
    }
    MouseArea {
        id: mediaMouse
        objectName: "mediaClickArea"
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: function(mouse: MouseEvent): void {
            if (mouse.button === Qt.RightButton) {
                mediaBox.menuRequested(mediaMouse, mouse.x, mouse.y);
            } else if (mediaImg.status === Image.Error && !mediaBox.hasVideoSource
                       && !mediaBox.mediaTooLarge) {
                mediaImg.retry();
            } else {
                mediaBox.viewerRequested();
            }
        }
        ZLazyTip {
            host: mediaMouse
            shown: mediaMouse.containsMouse && mediaBox.messageType === "video"
            openDelay: 600
            text: I18n.t("Xem video", "Watch video")
        }
    }
}
