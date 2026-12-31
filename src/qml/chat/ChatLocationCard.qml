pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: locCard
    property MessageExtraView extra
    property string href
    property bool isLocation
    property string mediaUrl
    property bool mine
    property string senderAvatar
    property string senderName
    property string text
    signal mapPickerRequested(Item anchor, real lat, real lng, string label, string fallbackHref)
    spacing: 8
    readonly property bool hasCoords: locCard.extra.hasCoords
    readonly property real lat: locCard.hasCoords ? locCard.extra.lat : 0
    readonly property real lng: locCard.hasCoords ? locCard.extra.lng : 0
    readonly property bool hasThumb: locCard.mediaUrl !== ""
    property bool thumbFailed: false
    readonly property string thumbKey: locCard.mediaUrl
    onThumbKeyChanged: locCard.thumbFailed = false
    readonly property bool thumbOk: locCard.hasThumb && !(locCard.thumbFailed && locCard.hasCoords)
    readonly property bool hasMap: locCard.hasThumb || locCard.hasCoords
    readonly property string markerAvatar: (locCard.senderAvatar !== "")
                                           ? locCard.senderAvatar
                                           : (locCard.mine ? ZaloClient.currentUserAvatar
                                                          : (ZaloClient.currentConversationIsGroup ? "" : ZaloClient.currentConversationAvatar))
    readonly property string markerName: (locCard.senderName !== "")
                                         ? locCard.senderName
                                         : (locCard.mine ? ZaloClient.currentUserName
                                                        : (ZaloClient.currentConversationIsGroup ? "" : ZaloClient.currentConversationName))
    function osmTileXf(lon: real): real {
        return (lon + 180.0) / 360.0 * 32768.0;
    }
    function osmTileYf(latitude: real): real {
        const clamped = Math.max(-85.0511, Math.min(85.0511, latitude));
        const rad = clamped * Math.PI / 180.0;
        return (1.0 - Math.log(Math.tan(rad) + 1.0 / Math.cos(rad)) / Math.PI) / 2.0 * 32768.0;
    }

    Rectangle {
        id: mapBox
        visible: locCard.hasMap
        Layout.fillWidth: true
        Layout.preferredHeight: 156
        radius: 8
        clip: true
        color: ThemeManager.cardBackgroundColor

        ZRoundedImage {
            visible: locCard.thumbOk
            anchors.fill: parent
            radius: 8
            source: locCard.thumbOk ? locCard.mediaUrl : ""
            onStatusChanged: if (status === Image.Error) locCard.thumbFailed = true
        }

        Item {
            id: osmGrid
            visible: !locCard.thumbOk && locCard.hasCoords
            anchors.fill: parent
            property int loadingTiles: 0
            property int readyTiles: 0
            readonly property bool failed: osmGrid.visible && osmGrid.loadingTiles === 0 && osmGrid.readyTiles === 0
            readonly property real xf: locCard.osmTileXf(locCard.lng)
            readonly property real yf: locCard.osmTileYf(locCard.lat)
            readonly property int tx: Math.floor(osmGrid.xf)
            readonly property int ty: Math.floor(osmGrid.yf)
            readonly property real fx: osmGrid.xf - osmGrid.tx
            readonly property real fy: osmGrid.yf - osmGrid.ty
            Loader {
                objectName: "mapBusyLoader"
                anchors.centerIn: osmGrid
                active: osmGrid.visible && osmGrid.loadingTiles > 0 && osmGrid.readyTiles === 0
                source: active ? Qt.resolvedUrl("../common/ZBusyIndicator.qml") : ""
            }
            ZText {
                objectName: "mapFailedText"
                visible: osmGrid.failed
                anchors.top: osmGrid.verticalCenter
                anchors.topMargin: Theme.dp(16)
                anchors.horizontalCenter: osmGrid.horizontalCenter
                text: I18n.t("Không tải được bản đồ", "Couldn't load the map")
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }
            Repeater {
                model: !locCard.thumbOk && locCard.hasCoords ? 9 : 0
                onItemRemoved: {
                    osmGrid.loadingTiles = 0;
                    osmGrid.readyTiles = 0;
                }
                Image {
                    id: tile
                    required property int index
                    readonly property int dx: (index % 3) - 1
                    readonly property int dy: Math.floor(index / 3) - 1
                    readonly property int tileX: (osmGrid.tx + dx + 32768) % 32768
                    readonly property int tileY: Math.max(0, Math.min(32767, osmGrid.ty + dy))
                    x: Math.round(mapBox.width / 2 - osmGrid.fx * 256 + dx * 256)
                    y: Math.round(mapBox.height / 2 - osmGrid.fy * 256 + dy * 256)
                    readonly property bool onMap: x + width > 0 && x < mapBox.width && y + height > 0 && y < mapBox.height
                    width: 256
                    height: 256
                    sourceSize.width: 256
                    sourceSize.height: 256
                    asynchronous: true
                    cache: false
                    property bool reloading: false
                    readonly property bool loading: tile.status === Image.Loading
                    readonly property bool ready: tile.status === Image.Ready
                    readonly property int retryRevision: ZaloClient.imageRetryRevision
                    onLoadingChanged: osmGrid.loadingTiles = osmGrid.loadingTiles + (tile.loading ? 1 : -1)
                    onReadyChanged: osmGrid.readyTiles = osmGrid.readyTiles + (tile.ready ? 1 : -1)
                    onRetryRevisionChanged: {
                        if (tile.status !== Image.Error) return;
                        tile.reloading = true;
                        tile.reloading = false;
                    }
                    source: onMap && !tile.reloading ? "image://media/" + TextUtils.urlEncode(
                        "https://tile.openstreetmap.org/15/" + tileX + "/" + tileY + ".png") : ""
                }
            }
        }

        Column {
            id: markerColumn
            anchors.horizontalCenter: mapBox.horizontalCenter
            anchors.bottom: mapBox.verticalCenter
            anchors.bottomMargin: -4
            spacing: 0
            Rectangle {
                anchors.horizontalCenter: markerColumn.horizontalCenter
                width: Theme.dp(36)
                height: Theme.dp(36)
                radius: width / 2
                color: Theme.zaloBlue
                border.color: "#FFFFFF"
                border.width: 2
                ZAvatar {
                    visible: locCard.markerAvatar !== "" || locCard.markerName !== ""
                    anchors.centerIn: parent
                    size: 30
                    avatarUrl: locCard.markerAvatar
                    name: locCard.markerName
                }
                ZIcon {
                    visible: locCard.markerAvatar === "" && locCard.markerName === ""
                    anchors.centerIn: parent
                    name: "location"
                    size: 18
                    color: "#FFFFFF"
                }
            }
            Rectangle {
                anchors.horizontalCenter: markerColumn.horizontalCenter
                width: 8
                height: 8
                radius: 4
                color: Theme.zaloBlue
                border.color: "#FFFFFF"
                border.width: 1.5
            }
        }

        Rectangle {
            visible: osmGrid.visible && osmGrid.readyTiles > 0
            anchors.right: mapBox.right
            anchors.bottom: mapBox.bottom
            anchors.margins: 4
            width: osmAttrText.implicitWidth + 8
            height: osmAttrText.implicitHeight + 4
            radius: 4
            color: "#8C000000"
            ZText {
                id: osmAttrText
                anchors.centerIn: parent
                text: "© OSM"
                font.pixelSize: Theme.fontMicro
                color: "#FFFFFF"
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(10)
        Rectangle {
            visible: !locCard.hasMap
            Layout.preferredWidth: Theme.dp(40)
            Layout.preferredHeight: Theme.dp(40)
            radius: width / 2
            color: Theme.zaloBlueLight
            ZIcon { anchors.centerIn: parent; name: "location"; size: 20; color: Theme.zaloBlueTonalText }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            ZText {
                Layout.fillWidth: true
                text: locCard.text
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                font.pixelSize: Theme.fontBodyLarge
                font.weight: Font.DemiBold
            }
            ZText {
                visible: text !== ""
                Layout.fillWidth: true
                text: locCard.isLocation ? (locCard.extra.locationDesc || locCard.extra.locationCoords) : ""
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }
            ZLinkText {
                id: chooseMapLink
                objectName: "locationChooseMapLink"
                visible: locCard.hasCoords || locCard.href !== ""
                z: 2
                text: I18n.t("Chọn bản đồ", "Choose map")
                onClicked: {
                    if (locCard.hasCoords)
                        locCard.mapPickerRequested(chooseMapLink, locCard.lat, locCard.lng, locCard.text, locCard.href);
                    else if (locCard.href !== "")
                        ZaloClient.links.openLink(locCard.href);
                }
            }
        }
    }

    TapHandler {
        onTapped: {
            if (chooseMapLink.hovered) return;
            if (locCard.hasCoords)
                ZaloClient.links.openLocationInMap(ZaloClient.settings.mapProvider, locCard.lat, locCard.lng, locCard.text, locCard.href);
            else if (locCard.href !== "")
                ZaloClient.links.openLink(locCard.href);
        }
    }
    HoverHandler { cursorShape: (locCard.hasCoords || locCard.href !== "") ? Qt.PointingHandCursor : Qt.ArrowCursor }
}
