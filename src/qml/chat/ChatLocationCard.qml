pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: locCard
    property var extra
    property string href
    property bool isLocation
    property string mediaUrl
    property bool mine
    property string senderAvatar
    property string senderName
    property string text
    signal mapPickerRequested(Item anchor, real lat, real lng, string label, string fallbackHref)
    spacing: 8
    readonly property bool hasCoords: JsonField.flag(locCard.extra, "hasCoords")
    readonly property real lat: locCard.hasCoords ? JsonField.num(locCard.extra, "lat") : 0
    readonly property real lng: locCard.hasCoords ? JsonField.num(locCard.extra, "lng") : 0
    readonly property bool hasThumb: locCard.mediaUrl.length > 0
    property bool thumbFailed: false
    readonly property string thumbKey: locCard.mediaUrl
    onThumbKeyChanged: locCard.thumbFailed = false
    readonly property bool thumbOk: locCard.hasThumb && !(locCard.thumbFailed && locCard.hasCoords)
    readonly property bool hasMap: locCard.hasThumb || locCard.hasCoords
    readonly property string markerAvatar: (locCard.senderAvatar && locCard.senderAvatar.length > 0)
                                           ? locCard.senderAvatar
                                           : (locCard.mine ? ZaloClient.currentUserAvatar
                                                          : (ZaloClient.currentConversationIsGroup ? "" : ZaloClient.currentConversationAvatar))
    readonly property string markerName: (locCard.senderName && locCard.senderName.length > 0)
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
        border.color: ThemeManager.borderColor
        border.width: 1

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
            property int readyTiles: 0
            readonly property real xf: locCard.osmTileXf(locCard.lng)
            readonly property real yf: locCard.osmTileYf(locCard.lat)
            readonly property int tx: Math.floor(osmGrid.xf)
            readonly property int ty: Math.floor(osmGrid.yf)
            readonly property real fx: osmGrid.xf - osmGrid.tx
            readonly property real fy: osmGrid.yf - osmGrid.ty
            onTxChanged: osmGrid.readyTiles = 0
            onTyChanged: osmGrid.readyTiles = 0
            Loader {
                anchors.centerIn: parent
                active: osmGrid.visible && osmGrid.readyTiles === 0
                source: active ? Qt.resolvedUrl("../common/ZBusyIndicator.qml") : ""
            }
            Repeater {
                model: !locCard.thumbOk && locCard.hasCoords ? 9 : 0
                Image {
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
                    onStatusChanged: if (status === Image.Ready) osmGrid.readyTiles = osmGrid.readyTiles + 1
                    source: onMap ? "image://media/" + TextUtils.urlEncode(
                        "https://tile.openstreetmap.org/15/" + tileX + "/" + tileY + ".png") : ""
                }
            }
        }

        Column {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.verticalCenter
            anchors.bottomMargin: -4
            spacing: 0
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                width: Theme.dp(36)
                height: Theme.dp(36)
                radius: width / 2
                color: Theme.zaloBlue
                border.color: "#FFFFFF"
                border.width: 2
                ZAvatar {
                    visible: locCard.markerAvatar.length > 0 || locCard.markerName.length > 0
                    anchors.centerIn: parent
                    size: 30
                    avatarUrl: locCard.markerAvatar
                    name: locCard.markerName
                }
                ZIcon {
                    visible: locCard.markerAvatar.length === 0 && locCard.markerName.length === 0
                    anchors.centerIn: parent
                    name: "location"
                    size: 18
                    color: "#FFFFFF"
                }
            }
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 8
                height: 8
                radius: 4
                color: Theme.zaloBlue
                border.color: "#FFFFFF"
                border.width: 1.5
            }
        }

        Rectangle {
            visible: !locCard.thumbOk && locCard.hasCoords
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 4
            width: osmAttrText.implicitWidth + 8
            height: osmAttrText.implicitHeight + 4
            radius: 4
            color: Qt.rgba(0, 0, 0, 0.55)
            Text {
                id: osmAttrText
                anchors.centerIn: parent
                text: "© OSM"
                font.family: Theme.fontFamily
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
            Text {
                Layout.fillWidth: true
                text: locCard.text
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBodyLarge
                font.weight: Font.DemiBold
                color: ThemeManager.textColor
            }
            Text {
                visible: text.length > 0
                Layout.fillWidth: true
                text: locCard.isLocation ? (JsonField.str(locCard.extra, "desc") || JsonField.str(locCard.extra, "coords")) : ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }
            Item {
                id: chooseMapLink
                objectName: "locationChooseMapLink"
                visible: locCard.hasCoords || locCard.href.length > 0
                Layout.preferredWidth: chooseMapText.implicitWidth
                Layout.preferredHeight: chooseMapText.implicitHeight
                z: 2
                Text {
                    id: chooseMapText
                    text: I18n.t("Chọn bản đồ", "Choose map")
                    textFormat: Text.PlainText
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                    font.underline: chooseMapMouse.containsMouse
                    color: Theme.linkColor
                }
                MouseArea {
                    id: chooseMapMouse
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (locCard.hasCoords)
                            locCard.mapPickerRequested(chooseMapLink, locCard.lat, locCard.lng, locCard.text, locCard.href);
                        else if (locCard.href.length > 0)
                            ZaloClient.openLink(locCard.href);
                    }
                }
            }
        }
    }

    TapHandler {
        onTapped: {
            if (chooseMapMouse.containsMouse) return;
            if (locCard.hasCoords)
                ZaloClient.openLocationInMap(ZaloClient.mapProvider, locCard.lat, locCard.lng, locCard.text, locCard.href);
            else if (locCard.href.length > 0)
                ZaloClient.openLink(locCard.href);
        }
    }
    HoverHandler { cursorShape: (locCard.hasCoords || locCard.href.length > 0) ? Qt.PointingHandCursor : Qt.ArrowCursor }
}
