pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: groupVideoGrid
    objectName: "groupVideoGrid"
    required property bool minimized
    required property string phase
    visible: !groupVideoGrid.minimized && groupVideoGrid.phase !== "ended" && groupTiles.count > 0
    readonly property real spacing: Theme.dp(8)
    readonly property int columns: Math.max(1, Math.ceil(Math.sqrt(groupTiles.count)))
    readonly property int rowsCount: Math.max(1, Math.ceil(groupTiles.count / groupVideoGrid.columns))
    readonly property int focusSid: viewMode === "spotlight" ? pinnedSid : (viewMode === "auto" ? presenterSid : 0)
    readonly property bool spotlight: focusSid !== 0
    readonly property real mainWidth: spotlight ? Math.round((width - spacing) * 0.74) : width
    readonly property real stripWidth: spotlight ? width - mainWidth - spacing : 0
    readonly property real cellWidth: (width - spacing * (columns - 1)) / columns
    readonly property real cellHeight: (height - spacing * (rowsCount - 1)) / rowsCount
    readonly property int stripCount: Math.max(1, groupTiles.count - 1)
    readonly property real stripCellHeight: (height - spacing * (stripCount - 1)) / stripCount
    property string viewMode: "auto"
    property int pinnedSid: 0
    property int presenterSid: 0
    property string lastSids: ""
    property int featuredIndex: 0
    property int featuredSid: 0
    property bool featuredHasVideo: false

    function pinTile(sid: int): void {
        groupVideoGrid.pinnedSid = sid;
        groupVideoGrid.viewMode = "spotlight";
        groupVideoGrid.rebuildTiles();
    }

    function showAll(): void {
        groupVideoGrid.viewMode = "grid";
        groupVideoGrid.pinnedSid = 0;
        groupVideoGrid.rebuildTiles();
    }

    function computeFeaturedIndex(): int {
        if (groupVideoGrid.spotlight) {
            for (let i = 0; i < groupTiles.count; ++i) {
                if (groupTiles.get(i).sid === groupVideoGrid.focusSid) return i;
            }
        }
        for (let i = 0; i < groupTiles.count; ++i) {
            if (groupTiles.get(i).shared) return i;
        }
        for (let i = 0; i < groupTiles.count; ++i) {
            if (groupTiles.get(i).hasVideo) return i;
        }
        return 0;
    }

    ListModel {
        id: groupTiles
    }

    function putTile(index: int, sid: int, name: string, avatar: string, hasVideo: bool, camOff: bool, shared: bool, memberState: string, muted: bool, stripIndex: int, sameLayout: bool): void {
        const row = { sid: sid, name: name, avatar: avatar, hasVideo: hasVideo, camOff: camOff, shared: shared, memberState: memberState, muted: muted, stripIndex: stripIndex };
        if (sameLayout) groupTiles.set(index, row);
        else groupTiles.append(row);
    }

    function rebuildTiles(): void {
        const rows = ZaloClient.calls.groupTileRows();
        const sids = ZaloClient.calls.groupTileKey();
        const sameLayout = groupVideoGrid.lastSids === sids && groupTiles.count === rows.length;
        groupVideoGrid.lastSids = sids;
        if (!sameLayout) groupTiles.clear();
        let presenter = 0;
        let pinnedFound = false;
        for (let i = 0; i < rows.length; ++i) {
            if (rows[i].shared && presenter === 0) presenter = rows[i].sid;
            if (rows[i].sid === groupVideoGrid.pinnedSid) pinnedFound = true;
        }
        if (presenter !== 0 && presenter !== groupVideoGrid.presenterSid) {
            groupVideoGrid.pinnedSid = 0;
            groupVideoGrid.viewMode = "auto";
        }
        groupVideoGrid.presenterSid = presenter;
        if (!pinnedFound && groupVideoGrid.pinnedSid !== 0) {
            groupVideoGrid.pinnedSid = 0;
            groupVideoGrid.viewMode = "auto";
        }
        let stripCounter = 0;
        for (let i = 0; i < rows.length; ++i) {
            const row = rows[i];
            const isStrip = groupVideoGrid.spotlight && row.sid !== groupVideoGrid.focusSid;
            const stripIndex = isStrip ? stripCounter : 0;
            if (isStrip) stripCounter += 1;
            groupVideoGrid.putTile(i, row.sid, row.name, row.avatar, row.hasVideo, row.camOff, row.shared, row.memberState, row.muted, stripIndex, sameLayout);
        }
        groupVideoGrid.featuredIndex = groupVideoGrid.computeFeaturedIndex();
        const fi = groupVideoGrid.featuredIndex;
        groupVideoGrid.featuredSid = groupTiles.count > 0 ? groupTiles.get(fi).sid : 0;
        groupVideoGrid.featuredHasVideo = groupTiles.count > 0 && groupTiles.get(fi).hasVideo;
    }

    Connections {
        target: ZaloClient.calls
        function onStateChanged(): void { groupVideoGrid.rebuildTiles(); }
        function onGroupVideoChanged(): void { groupVideoGrid.rebuildTiles(); }
        function onCameraStateChanged(): void { groupVideoGrid.rebuildTiles(); }
    }
    Component.onCompleted: rebuildTiles()

    Repeater {
        model: groupTiles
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
            readonly property bool isPinned: groupVideoGrid.spotlight && memberTile.sid === groupVideoGrid.focusSid
            readonly property int src: memberTile.sid
            function bindVideoSink(): void {
                if (!memberTile.memberVideoView) return;
                if (memberTile.sid === -1) ZaloClient.calls.setLocalVideoSink(memberTile.memberVideoView.videoSink);
                else ZaloClient.calls.setMemberVideoSink(memberTile.src, memberTile.memberVideoView.videoSink);
            }
            function unbindVideoSink(): void {
                if (memberTile.sid === -1) ZaloClient.calls.setLocalVideoSink(null);
                else ZaloClient.calls.setMemberVideoSink(memberTile.src, null);
            }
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
            Loader {
                id: memberVideo
                anchors.fill: memberTile
                active: memberTile.hasVideo && !groupVideoGrid.minimized
                source: "../common/ZVideoView.qml"
                onLoaded: bindTileSinkTimer.restart()
                onActiveChanged: if (!active) memberTile.unbindVideoSink()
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
                border.width: memberTile.isPinned ? Theme.dp(2) : 0
                border.color: Theme.zaloBlue
            }

            MouseArea {
                anchors.fill: memberTile
                cursorShape: Qt.PointingHandCursor
                onClicked: groupVideoGrid.pinTile(memberTile.sid)
            }

            ZText {
                visible: memberTile.memberState !== "incall"
                text: I18n.t("Chưa vào cuộc gọi", "Not joined yet")
                color: "#FFFFFF"
                x: (memberTile.width - width) / 2
                y: memberTile.height / 2 + Math.min(memberTile.width, memberTile.height) * 0.3
            }

            Rectangle {
                id: badgeBox
                anchors.left: memberTile.left
                anchors.bottom: memberTile.bottom
                anchors.margins: Theme.dp(8)
                width: badgeRow.implicitWidth + Theme.dp(14)
                height: badgeRow.implicitHeight + Theme.dp(6)
                radius: height / 2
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
                        width: Math.min(implicitWidth, Theme.dp(160))
                        font.pixelSize: Theme.fontSmall
                        color: "#FFFFFF"
                        anchors.verticalCenter: badgeRow.verticalCenter
                    }
                }
            }
        }
    }
}
