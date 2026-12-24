pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

Item {
    id: groupVideoGrid
    objectName: "groupVideoGrid"
    required property bool minimized
    required property string phase
    visible: !groupVideoGrid.minimized && groupVideoGrid.phase !== "ended" && ZaloClient.calls.groupTiles.count > 0
    readonly property real spacing: Theme.dp(8)
    readonly property int columns: Math.max(1, Math.ceil(Math.sqrt(ZaloClient.calls.groupTiles.count)))
    readonly property int rowsCount: Math.max(1, Math.ceil(ZaloClient.calls.groupTiles.count / groupVideoGrid.columns))
    readonly property int focusSid: ZaloClient.calls.groupTiles.focusSid
    readonly property bool spotlight: ZaloClient.calls.groupTiles.spotlight
    readonly property real mainWidth: groupVideoGrid.spotlight ? Math.round((groupVideoGrid.width - groupVideoGrid.spacing) * 0.74) : groupVideoGrid.width
    readonly property real stripWidth: groupVideoGrid.spotlight ? groupVideoGrid.width - groupVideoGrid.mainWidth - groupVideoGrid.spacing : 0
    readonly property real cellWidth: (groupVideoGrid.width - groupVideoGrid.spacing * (groupVideoGrid.columns - 1)) / groupVideoGrid.columns
    readonly property real cellHeight: (groupVideoGrid.height - groupVideoGrid.spacing * (groupVideoGrid.rowsCount - 1)) / groupVideoGrid.rowsCount
    readonly property int stripCount: Math.max(1, ZaloClient.calls.groupTiles.count - 1)
    readonly property real stripCellHeight: (groupVideoGrid.height - groupVideoGrid.spacing * (groupVideoGrid.stripCount - 1)) / groupVideoGrid.stripCount
    readonly property string viewMode: ZaloClient.calls.groupTiles.viewMode
    readonly property int pinnedSid: ZaloClient.calls.groupTiles.pinnedSid
    readonly property int presenterSid: ZaloClient.calls.groupTiles.presenterSid
    readonly property int featuredIndex: ZaloClient.calls.groupTiles.featuredIndex
    readonly property int featuredSid: ZaloClient.calls.groupTiles.featuredSid
    readonly property bool featuredHasVideo: ZaloClient.calls.groupTiles.featuredHasVideo

    function pinTile(sid: int): void {
        ZaloClient.calls.groupTiles.pinTile(sid);
    }

    function showAll(): void {
        ZaloClient.calls.groupTiles.showAll();
    }

    function setLayout(mode: string): void {
        ZaloClient.calls.groupTiles.setLayoutMode(mode);
    }

    function openLayoutMenu(anchor: Item): void {
        PopupPlacement.placeDropdownMenu(layoutMenu, anchor, T.Overlay.overlay, true, Theme.menuGap);
        layoutMenu.open();
    }

    ZPopupMenu {
        id: layoutMenu
        objectName: "callLayoutMenu"
        parent: T.Overlay.overlay
        contentItem: ColumnLayout {
            spacing: 0

            ZMenuRow {
                objectName: "callLayoutAuto"
                Layout.fillWidth: true
                label: I18n.t("Tự động", "Auto")
                checkable: true
                checked: groupVideoGrid.viewMode === "auto"
                onTriggered: {
                    groupVideoGrid.setLayout("auto");
                    layoutMenu.close();
                }
            }

            ZMenuRow {
                objectName: "callLayoutSpeaker"
                Layout.fillWidth: true
                label: I18n.t("Người nói", "Speaker")
                checkable: true
                checked: groupVideoGrid.viewMode === "speaker"
                onTriggered: {
                    groupVideoGrid.setLayout("speaker");
                    layoutMenu.close();
                }
            }

            ZMenuRow {
                objectName: "callLayoutGrid"
                Layout.fillWidth: true
                label: I18n.t("Lưới", "Grid")
                checkable: true
                checked: groupVideoGrid.viewMode === "grid"
                onTriggered: {
                    groupVideoGrid.setLayout("grid");
                    layoutMenu.close();
                }
            }
        }
    }

    Repeater {
        model: ZaloClient.calls.groupTiles
        delegate: Item {
            id: memberTile
            required property int index
            required property int sid
            required property string name
            required property string avatar
            required property bool hasVideo
            required property bool camOff
            required property bool shared
            required property string memberState
            required property bool muted
            required property int stripIndex
            required property bool speaking
            readonly property bool isPinned: groupVideoGrid.spotlight && memberTile.sid === groupVideoGrid.focusSid
            readonly property int src: memberTile.sid
            property int boundSid: 0
            function bindVideoSink(): void {
                if (!memberTile.memberVideoView) return;
                if (memberTile.boundSid !== 0 && memberTile.boundSid !== memberTile.sid) {
                    if (memberTile.boundSid === -1) ZaloClient.calls.capture.setLocalVideoSink(null);
                    else ZaloClient.calls.setMemberVideoSink(memberTile.boundSid, null);
                }
                memberTile.boundSid = memberTile.sid;
                if (memberTile.sid === -1) ZaloClient.calls.capture.setLocalVideoSink(memberTile.memberVideoView.videoSink);
                else ZaloClient.calls.setMemberVideoSink(memberTile.src, memberTile.memberVideoView.videoSink);
            }
            function unbindVideoSink(): void {
                if (memberTile.boundSid === 0) return;
                if (memberTile.boundSid === -1) ZaloClient.calls.capture.setLocalVideoSink(null);
                else ZaloClient.calls.setMemberVideoSink(memberTile.boundSid, null);
                memberTile.boundSid = 0;
            }
            function reportTileWidth(): void {
                if (!memberVideo.active || memberTile.sid <= 0) return;
                ZaloClient.calls.reportTileWidth(memberTile.sid, Math.round(memberTile.width * Screen.devicePixelRatio));
            }
            onSidChanged: {
                if (memberVideo.active && memberTile.memberVideoView) bindTileSinkTimer.restart();
                tileWidthTimer.restart();
            }
            onWidthChanged: tileWidthTimer.restart()
            readonly property ZVideoView memberVideoView: memberVideo.item as ZVideoView
            width: groupVideoGrid.spotlight ? (memberTile.isPinned ? groupVideoGrid.mainWidth : groupVideoGrid.stripWidth) : groupVideoGrid.cellWidth
            height: groupVideoGrid.spotlight ? (memberTile.isPinned ? groupVideoGrid.height : groupVideoGrid.stripCellHeight) : groupVideoGrid.cellHeight
            x: groupVideoGrid.spotlight ? (memberTile.isPinned ? 0 : groupVideoGrid.mainWidth + groupVideoGrid.spacing) : (memberTile.index % groupVideoGrid.columns) * (groupVideoGrid.cellWidth + groupVideoGrid.spacing)
            y: groupVideoGrid.spotlight ? (memberTile.isPinned ? 0 : memberTile.stripIndex * (groupVideoGrid.stripCellHeight + groupVideoGrid.spacing)) : Math.floor(memberTile.index / groupVideoGrid.columns) * (groupVideoGrid.cellHeight + groupVideoGrid.spacing)

            Rectangle {
                id: memberFill
                anchors.fill: memberTile
                radius: Theme.dp(8)
                color: "#3C4043"
                visible: !memberTile.hasVideo

                ZAvatar {
                    anchors.centerIn: memberFill
                    size: Math.min(memberFill.width, memberFill.height) * 0.4
                    avatarUrl: memberTile.avatar
                    name: memberTile.name
                }
            }

            Timer {
                id: bindTileSinkTimer
                interval: 0
                onTriggered: memberTile.bindVideoSink()
            }
            Timer {
                id: tileWidthTimer
                interval: 300
                onTriggered: memberTile.reportTileWidth()
            }
            Loader {
                id: memberVideo
                anchors.fill: memberTile
                active: memberTile.hasVideo && !groupVideoGrid.minimized
                source: "../common/ZVideoView.qml"
                onLoaded: bindTileSinkTimer.restart()
                onActiveChanged: {
                    if (!memberVideo.active) memberTile.unbindVideoSink();
                    else tileWidthTimer.restart();
                }
            }
            Connections {
                target: memberVideo.item
                function onVideoSinkChanged(): void {
                    memberTile.bindVideoSink();
                }
            }
            Component.onDestruction: memberTile.unbindVideoSink()

            Rectangle {
                anchors.fill: memberTile
                radius: Theme.dp(8)
                color: "#00000000"
                border.width: memberTile.isPinned || memberTile.speaking ? Theme.dp(2) : 0
                border.color: memberTile.speaking ? Theme.onlineGreen : Theme.zaloBlue
            }

            MouseArea {
                anchors.fill: memberTile
                cursorShape: Qt.PointingHandCursor
                onClicked: groupVideoGrid.pinTile(memberTile.sid)
            }

            ZText {
                id: notJoinedText
                visible: memberTile.memberState !== "incall"
                text: I18n.t("Chưa vào cuộc gọi", "Not joined yet")
                color: "#FFFFFF"
                x: (memberTile.width - notJoinedText.width) / 2
                y: memberTile.height / 2 + Math.min(memberTile.width, memberTile.height) * 0.3
            }

            Rectangle {
                id: badgeBox
                anchors.left: memberTile.left
                anchors.bottom: memberTile.bottom
                anchors.margins: Theme.dp(8)
                width: badgeRow.implicitWidth + Theme.dp(14)
                height: badgeRow.implicitHeight + Theme.dp(6)
                radius: badgeBox.height / 2
                color: "#99000000"
                Row {
                    id: badgeRow
                    anchors.centerIn: badgeBox
                    spacing: Theme.dp(6)
                    ZIcon {
                        visible: memberTile.shared
                        name: "screen_share"
                        size: 14
                        color: "#FFFFFF"
                        anchors.verticalCenter: badgeRow.verticalCenter
                    }
                    ZIcon {
                        visible: memberTile.muted
                        name: "mic_off"
                        size: 14
                        color: "#FFFFFF"
                        anchors.verticalCenter: badgeRow.verticalCenter
                    }
                    ZIcon {
                        visible: memberTile.camOff
                        name: "camera_off"
                        size: 14
                        color: "#FFFFFF"
                        anchors.verticalCenter: badgeRow.verticalCenter
                    }
                    ZText {
                        id: memberNameText
                        text: memberTile.shared ? I18n.t("Màn hình chia sẻ", "Shared screen") : (memberTile.sid === -1 ? I18n.t("Bạn", "You") : memberTile.name)
                        elide: Text.ElideRight
                        width: Math.min(memberNameText.implicitWidth, Theme.dp(160))
                        font.pixelSize: Theme.fontSmall
                        color: "#FFFFFF"
                        anchors.verticalCenter: badgeRow.verticalCenter
                    }
                }
            }
        }
    }
}
