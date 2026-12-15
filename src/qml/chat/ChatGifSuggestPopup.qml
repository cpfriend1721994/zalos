pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import Zalos

ZPopup {
    id: gifSuggestPopup
    required property int count
    required property string mode
    required property list<var> items
    required property int index
    required property bool composerFocused
    required property real composerY
    required property real hostWidth
    required property real areaHeight
    signal chosen(int index)

    margins: Theme.dp(8)
    visible: gifSuggestPopup.mode === "gif" && gifSuggestPopup.composerFocused
    x: Theme.dp(12)
    y: Math.max(-gifSuggestPopup.composerY + Theme.dp(8), -height - Theme.dp(8))
    width: Math.min(Theme.dp(360), gifSuggestPopup.hostWidth - Theme.dp(24))
    height: Math.max(Theme.dp(160), Math.min(Theme.dp(300), gifSuggestPopup.areaHeight - Theme.dp(96)))
    padding: Theme.dp(4)
    focus: false
    closePolicy: T.Popup.NoAutoClose
    background: Rectangle {
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
        radius: Theme.dp(8)
    }
    GridView {
        id: gifSuggestGrid
        objectName: "gifSuggestGrid"
        anchors.fill: gifSuggestPopup.contentItem
        clip: true
        reuseItems: true
        boundsBehavior: Flickable.StopAtBounds
        cellWidth: Math.floor(width / 2)
        cellHeight: Math.floor(cellWidth * 0.75)
        model: gifSuggestPopup.items
        currentIndex: gifSuggestPopup.index
        onCurrentIndexChanged: positionViewAtIndex(currentIndex, GridView.Contain)
        delegate: Rectangle {
            id: gifSugCell
            ChatItemView {
                id: gifSugView
                source: gifSugCell.modelData
            }
            required property var modelData
            required property int index
            width: GridView.view.cellWidth
            height: GridView.view.cellHeight
            radius: Theme.dp(6)
            clip: true
            color: gifSugCell.index === gifSuggestPopup.index || gifSugMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
            AnimatedImage {
                anchors.fill: gifSugCell
                anchors.margins: Theme.dp(4)
                source: gifSugView.preview
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                cache: false
                playing: gifSuggestPopup.visible && UiWindow.showing
            }
            MouseArea {
                id: gifSugMouse
                anchors.fill: gifSugCell
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: gifSuggestPopup.chosen(gifSugCell.index)
            }
        }
    }
    ZEmptyState {
        anchors.centerIn: gifSuggestPopup.contentItem
        width: gifSuggestPopup.width - Theme.dp(24)
        visible: gifSuggestPopup.count === 0
        busy: ZaloClient.gifLoading
        iconName: "gif"
        title: ZaloClient.gifLoading ? ""
               : !ZaloClient.isLoggedIn ? I18n.t("Cần kết nối tới Zalo để dùng ảnh GIF.", "Connect to Zalo to use GIFs.")
               : I18n.t("Không tìm thấy ảnh GIF phù hợp.", "No matching GIFs.")
    }
}
