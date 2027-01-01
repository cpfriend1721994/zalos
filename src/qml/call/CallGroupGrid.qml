pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: groupVideoGrid
    objectName: "groupVideoGrid"
    required property bool minimized
    required property string phase
    visible: !groupVideoGrid.minimized && groupVideoGrid.phase !== "ended" && ZaloClient.calls.groupTiles.count > 0
    readonly property real spacing: Theme.dp8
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

    function openLayoutMenu(anchor: Item): void {
        PopupPlacement.placeDropdownMenu(layoutMenu, anchor, ZOverlay.overlay, true, Theme.menuGap);
        layoutMenu.open();
    }

    component LayoutModeRow: ZMenuRow {
        id: modeRow
        required property string mode
        checkable: true
        checked: ZaloClient.calls.groupTiles.viewMode === modeRow.mode
        onTriggered: ZaloClient.calls.groupTiles.setLayoutMode(modeRow.mode)
    }

    ZPopupMenu {
        id: layoutMenu
        objectName: "callLayoutMenu"
        parent: ZOverlay.overlay
        contentItem: ColumnLayout {
            spacing: 0

            LayoutModeRow {
                objectName: "callLayoutAuto"
                mode: "auto"
                label: I18n.t("Tự động", "Auto")
            }
            LayoutModeRow {
                objectName: "callLayoutSpeaker"
                mode: "speaker"
                label: I18n.t("Người nói", "Speaker")
            }
            LayoutModeRow {
                objectName: "callLayoutGrid"
                mode: "grid"
                label: I18n.t("Lưới", "Grid")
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
            width: groupVideoGrid.spotlight ? (memberTile.isPinned ? groupVideoGrid.mainWidth : groupVideoGrid.stripWidth) : groupVideoGrid.cellWidth
            height: groupVideoGrid.spotlight ? (memberTile.isPinned ? groupVideoGrid.height : groupVideoGrid.stripCellHeight) : groupVideoGrid.cellHeight
            x: groupVideoGrid.spotlight ? (memberTile.isPinned ? 0 : groupVideoGrid.mainWidth + groupVideoGrid.spacing) : (memberTile.index % groupVideoGrid.columns) * (groupVideoGrid.cellWidth + groupVideoGrid.spacing)
            y: groupVideoGrid.spotlight ? (memberTile.isPinned ? 0 : memberTile.stripIndex * (groupVideoGrid.stripCellHeight + groupVideoGrid.spacing)) : Math.floor(memberTile.index / groupVideoGrid.columns) * (groupVideoGrid.cellHeight + groupVideoGrid.spacing)

            Rectangle {
                id: memberFill
                anchors.fill: memberTile
                radius: Theme.dp8
                color: "#3C4043"
                visible: !memberTile.hasVideo

                ZAvatar {
                    anchors.centerIn: memberFill
                    size: Math.min(memberFill.width, memberFill.height) * 0.4
                    avatarUrl: memberTile.avatar
                    name: memberTile.name
                }
            }

            CallVideoSlot {
                anchors.fill: memberTile
                feedSource: memberTile.sid
                shown: memberTile.hasVideo && !groupVideoGrid.minimized
            }

            Rectangle {
                anchors.fill: memberTile
                radius: Theme.dp8
                color: "#00000000"
                border.width: memberTile.isPinned || memberTile.speaking ? Theme.dp2 : 0
                border.color: memberTile.speaking ? Theme.onlineGreen : Theme.zaloBlue
            }

            MouseArea {
                anchors.fill: memberTile
                cursorShape: Qt.PointingHandCursor
                onClicked: ZaloClient.calls.groupTiles.pinTile(memberTile.sid)
            }

            ZText {
                id: notJoinedText
                visible: memberTile.memberState !== "incall"
                text: memberTile.memberState === "ringing" ? I18n.t("Đang đổ chuông...", "Ringing...")
                                                           : I18n.t("Chưa vào cuộc gọi", "Not joined yet")
                color: "#FFFFFF"
                x: (memberTile.width - notJoinedText.width) / 2
                y: memberTile.height / 2 + Math.min(memberTile.width, memberTile.height) * 0.3
            }

            Rectangle {
                id: badgeBox
                anchors.left: memberTile.left
                anchors.bottom: memberTile.bottom
                anchors.margins: Theme.dp8
                width: badgeRow.implicitWidth + Theme.dp14
                height: badgeRow.implicitHeight + Theme.dp6
                radius: badgeBox.height / 2
                color: "#99000000"
                Row {
                    id: badgeRow
                    anchors.centerIn: badgeBox
                    spacing: Theme.dp6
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
                        name: "video_off"
                        size: 14
                        color: "#FFFFFF"
                        anchors.verticalCenter: badgeRow.verticalCenter
                    }
                    ZText {
                        id: memberNameText
                        text: memberTile.shared ? I18n.t("Màn hình chia sẻ", "Shared screen") : (memberTile.sid === -1 ? I18n.t("Bạn", "You") : memberTile.name)
                        elide: Text.ElideRight
                        width: Math.min(memberNameText.implicitWidth, Theme.dp(160))
                        font.pixelSize: Theme.fontCaption
                        color: "#FFFFFF"
                        anchors.verticalCenter: badgeRow.verticalCenter
                    }
                }
            }
        }
    }
}
