pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

ZPopup {
    required property int count
    required property string mode
    required property var items
    required property int index
    required property bool composerFocused
    required property real composerY
    required property real areaHeight
    signal chosen(int index)

    id: suggestPopup
    margins: Theme.dp(8)
    visible: suggestPopup.count > 0 && suggestPopup.mode !== "gif" && suggestPopup.composerFocused
    x: Theme.dp(12)
    y: Math.max(-suggestPopup.composerY + Theme.dp(8), -height - Theme.dp(8))
    width: Math.min(Theme.dp(360), parent.width - Theme.dp(24))
    height: Math.min(suggestList.contentHeight, Math.max(Theme.dp(120), suggestPopup.areaHeight - Theme.dp(96)), 8 * Theme.dp(44)) + Theme.dp(8)
    padding: Theme.dp(4)
    focus: false
    closePolicy: T.Popup.NoAutoClose
    background: Rectangle {
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
        radius: Theme.dp(8)
    }
    ListView {
        id: suggestList
        T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
        anchors.fill: parent
        clip: true
        interactive: true
        boundsBehavior: Flickable.StopAtBounds
        model: suggestPopup.items
        currentIndex: suggestPopup.index
        onCurrentIndexChanged: positionViewAtIndex(currentIndex, ListView.Contain)
        delegate: Rectangle {
            id: sugRow
            required property var modelData
            required property int index
            width: suggestList.width
            height: Theme.dp(44)
            clip: true
            radius: Theme.dp(6)
            color: sugRow.index === suggestPopup.index || sugMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(8)
                anchors.rightMargin: Theme.dp(8)
                spacing: Theme.dp(8)
                ZAvatar {
                    visible: suggestPopup.mode === "mention"
                    size: 28
                    avatarUrl: JsonField.str(sugRow.modelData, "avatar")
                    name: JsonField.str(sugRow.modelData, "name")
                    showStatusDot: false
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Text {
                        Layout.fillWidth: true
                        text: suggestPopup.mode === "mention" ? "@" + JsonField.str(sugRow.modelData, "name") : "/" + JsonField.str(sugRow.modelData, "keyword")
                        textFormat: Text.PlainText
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        font.weight: (suggestPopup.mode === "quick") ? Font.DemiBold : Font.Normal
                        color: suggestPopup.mode === "quick" ? Theme.zaloBlue : ThemeManager.textColor
                        elide: Text.ElideRight
                    }
                    Text {
                        visible: text.length > 0
                        Layout.fillWidth: true
                        text: suggestPopup.mode === "mention" ? JsonField.str(sugRow.modelData, "hint") : JsonField.str(sugRow.modelData, "preview")
                        textFormat: Text.PlainText
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        color: ThemeManager.secondaryTextColor
                        wrapMode: Text.NoWrap
                        maximumLineCount: 1
                        elide: Text.ElideRight
                    }
                }
            }
            MouseArea {
                id: sugMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: suggestPopup.chosen(sugRow.index)
            }
        }
    }
}
