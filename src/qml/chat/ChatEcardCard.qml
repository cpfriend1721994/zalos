pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: ecardCard
    required property MessageExtraView extra
    required property string msgId
    required property string senderAvatar
    required property string senderName
    required property string text
    required property string linkifiedDesc
    required property real listWidth
    readonly property bool suggest: ecardCard.extra.suggestStickers
    readonly property var stickers: ecardCard.extra.stickers
    readonly property int stickerCount: ecardCard.extra.stickerCount
    readonly property string desc: ecardCard.extra.desc
    implicitWidth: Math.min(340, ecardCard.listWidth - 48)
    implicitHeight: ecardCol.implicitHeight + 24
    radius: 12
    color: ThemeManager.surfaceColor
    border.color: ThemeManager.borderColor
    border.width: 1
    function prefetch(): void {
        if (ecardCard.suggest) ZaloClient.stickers.loadBirthdayStickers();
        else if (ecardCard.stickerCount > 0) ZaloClient.prefetchStickers(ecardCard.stickers);
    }
    Component.onCompleted: ecardCard.prefetch()
    onMsgIdChanged: ecardCard.prefetch()
    onSuggestChanged: ecardCard.prefetch()
    onStickersChanged: if (!ecardCard.suggest && ecardCard.stickerCount > 0) ZaloClient.prefetchStickers(ecardCard.stickers)

    ColumnLayout {
        id: ecardCol
        anchors.left: ecardCard.left
        anchors.right: ecardCard.right
        anchors.top: ecardCard.top
        anchors.margins: 12
        spacing: 8

        ZAvatar {
            Layout.alignment: Qt.AlignHCenter
            size: 56
            avatarUrl: ecardCard.senderAvatar
            name: ecardCard.senderName
            showStatusDot: false
        }

        ZText {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: ecardCard.text
            font.pixelSize: Theme.fontBodyLarge
            font.weight: Font.DemiBold
        }

        Text {
            id: ecardDescText
            visible: ecardCard.desc !== ""
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: ecardCard.linkifiedDesc
            textFormat: Text.StyledText
            linkColor: Theme.linkColor
            onLinkActivated: function(link: string): void { ZaloClient.openLink(link); }
            HoverHandler { cursorShape: ecardDescText.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor }
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
        }

        ListView {
            id: ecardStickers
            visible: ecardCard.stickerCount > 0
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(64)
            orientation: ListView.Horizontal
            spacing: Theme.dp(6)
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: ecardCard.extra.stickerViews
            delegate: Rectangle {
                id: ecardSticker
                required property StickerEntryView modelData
                width: Theme.dp(64)
                height: Theme.dp(64)
                radius: Theme.dp(8)
                color: ecardStickerMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                Image {
                    anchors.fill: parent
                    anchors.margins: 4
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                    sourceSize.width: 128
                    sourceSize.height: 128
                    source: ZaloClient.stickerRevision >= 0 ? ZaloClient.stickerThumb(ecardSticker.modelData.id) : ""
                }
                MouseArea {
                    id: ecardStickerMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: ZaloClient.sendStickerItem(ecardSticker.modelData.numericId, ecardSticker.modelData.cateId, ecardSticker.modelData.type)
                }
            }
        }
    }
}
