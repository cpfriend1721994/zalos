pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: stickerSuggestStrip
    objectName: "stickerSuggestStrip"
    required property var suggestions
    required property bool active
    signal stickerPicked(var sticker)
    visible: active && stickerSuggestList.count > 0
    height: visible ? Theme.dp64 : 0
    radius: Theme.dp8
    color: ThemeManager.inputFillColor

    ListView {
        id: stickerSuggestList
        objectName: "stickerSuggestList"
        anchors.fill: parent
        anchors.margins: Theme.dp4
        orientation: ListView.Horizontal
        spacing: Theme.dp4
        clip: true
        model: stickerSuggestStrip.suggestions
        ZSideWheel { list: stickerSuggestList }
        delegate: ZTile {
            id: suggestCell
            required property var modelData
            width: Theme.dp56
            height: ListView.view.height
            radius: Theme.dp8
            onClicked: stickerSuggestStrip.stickerPicked(suggestCell.modelData)

            ZSticker {
                anchors.fill: parent
                anchors.margins: Theme.dp4
                info: suggestCell.modelData
                playing: suggestCell.hovered
            }
        }
    }
}
