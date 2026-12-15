pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: runItem
    required property MediaRunView run
    required property real maxBubble
    required property real listWidth
    required property bool bubbleRight
    required property bool reusing
    required property bool inViewport

    signal menuRequested(Item item, var info, real mx, real my)
    signal viewerRequested(string msgId)

    readonly property real maxW: Math.max(150, Math.min(runItem.maxBubble, runItem.listWidth - 140))
    readonly property real maxH: Theme.dp(560)
    readonly property var runLayout: runItem.run.layoutRun(runItem.maxW, runItem.maxH)
    implicitWidth: VariantRoles.roleNumber(runItem.runLayout, "width")
    implicitHeight: VariantRoles.roleNumber(runItem.runLayout, "height")
    Column {
        id: runColumn
        spacing: 4
        Repeater {
            model: VariantRoles.roleValue(runItem.runLayout, "rows")
            delegate: Row {
                id: runRow
                required property var modelData
                width: runItem.width
                height: VariantRoles.roleNumber(runRow.modelData, "height")
                spacing: 4
                layoutDirection: runItem.bubbleRight ? Qt.RightToLeft : Qt.LeftToRight
                Repeater {
                    model: VariantRoles.roleValue(runRow.modelData, "cells")
                    delegate: Item {
                        id: tile
                        objectName: "mediaRunTile"
                        required property var modelData
                        readonly property MediaTileView media: VariantRoles.roleValue(tile.modelData, "tile")
                        readonly property bool sticker: tile.media.isSticker
                        width: VariantRoles.roleNumber(tile.modelData, "width")
                        height: VariantRoles.roleNumber(tile.modelData, "height")
                        ZRoundedImage {
                            id: tileImage
                            visible: !tile.sticker
                            anchors.fill: parent
                            cache: false
                            pooled: runItem.reusing
                            autoRetryRecent: tile.media.ts > 0 && (TextUtils.nowMs() - tile.media.ts) < 300000
                            animate: runItem.inViewport
                            source: tile.sticker ? "" : tile.media.mediaUrl
                            animatedSource: tile.sticker ? "" : tile.media.animatedUrl
                            errorGlyph: false
                            sourceSize.width: 320
                        }
                        ColumnLayout {
                            objectName: "mediaRunExpiredHint"
                            visible: !tile.sticker && tileImage.status === Image.Error
                            anchors.centerIn: parent
                            spacing: 6
                            ZIcon {
                                Layout.alignment: Qt.AlignHCenter
                                name: tile.media.messageType === "video" ? "video" : "image"
                                size: 24
                                color: ThemeManager.secondaryTextColor
                            }
                            ZText {
                                Layout.alignment: Qt.AlignHCenter
                                text: tile.media.messageType === "video" ? I18n.t("Không mở được video", "Couldn't open this video")
                                                                         : I18n.t("Không mở được ảnh", "Couldn't open this photo")
                                font.pixelSize: Theme.fontSmall
                                color: ThemeManager.secondaryTextColor
                            }
                            ZText {
                                Layout.alignment: Qt.AlignHCenter
                                visible: !ZaloClient.isMediaTooLarge(tile.media.mediaUrl)
                                text: I18n.t("Nhấn để thử lại", "Click to retry")
                                font.pixelSize: Theme.fontCaption
                                color: Theme.zaloBlue
                            }
                        }
                        ZSticker {
                            id: tileSticker
                            visible: tile.sticker
                            anchors.fill: parent
                            info: tile.media.stickerInfo
                            fallbackUrl: tile.sticker ? tile.media.mediaUrl : ""
                            playing: visible && runItem.inViewport
                        }
                        Rectangle {
                            anchors.fill: parent
                            visible: tile.sticker && tileSticker.status !== Image.Ready
                            radius: 12
                            color: Theme.mediaPlaceholder
                            ZIcon { anchors.centerIn: parent; name: "sticker"; size: 28; color: ThemeManager.secondaryTextColor }
                        }
                        Rectangle {
                            anchors.fill: parent
                            radius: 8
                            color: Theme.mediaHover
                            visible: tileMouse.containsMouse && !tile.sticker
                        }
                        MouseArea {
                            id: tileMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            onClicked: function(mouse: MouseEvent): void {
                                if (mouse.button === Qt.RightButton) {
                                    runItem.menuRequested(tile, tile.media.menuInfo, mouse.x, mouse.y);
                                } else if (tile.sticker) {
                                    if (tileSticker.status === Image.Ready)
                                        ImageViewerState.show(tile.media.viewerItems, 0);
                                } else if (tileImage.status === Image.Error
                                           && !ZaloClient.isMediaTooLarge(tile.media.mediaUrl)) {
                                    tileImage.retry();
                                } else {
                                    runItem.viewerRequested(tile.media.msgId);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
