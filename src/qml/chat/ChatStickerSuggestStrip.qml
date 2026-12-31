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
    height: visible ? Theme.dp(64) : 0
    radius: Theme.dp(8)
    color: ThemeManager.inputFillColor

    ListView {
        id: stickerSuggestList
        objectName: "stickerSuggestList"
        anchors.fill: parent
        anchors.margins: Theme.dp(4)
        orientation: ListView.Horizontal
        spacing: Theme.dp(4)
        clip: true
        model: stickerSuggestStrip.suggestions
        ZSideWheel { list: stickerSuggestList }
        delegate: Rectangle {
            id: suggestCell
            required property var modelData
            width: Theme.dp(56)
            height: ListView.view.height
            radius: Theme.dp(8)
            color: suggestMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor

            ZSticker {
                anchors.fill: parent
                anchors.margins: Theme.dp(4)
                info: suggestCell.modelData
                playing: suggestMouse.containsMouse
            }

            MouseArea {
                id: suggestMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: stickerSuggestStrip.stickerPicked(suggestCell.modelData)
            }
        }
    }
}
