pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopup {
    required property int count
    required property string mode
    required property var items
    required property int index
    required property bool composerFocused
    required property real composerY
    required property real hostWidth
    required property real areaHeight
    signal chosen(int index)

    id: suggestPopup
    margins: Theme.dp8
    visible: suggestPopup.count > 0 && suggestPopup.mode !== "gif" && suggestPopup.composerFocused
    x: Theme.dp12
    y: Math.max(-suggestPopup.composerY + Theme.dp8, -suggestPopup.height - Theme.dp8)
    width: Math.min(Theme.dp(360), suggestPopup.hostWidth - Theme.dp24)
    height: Math.min(suggestList.contentHeight, Math.max(Theme.dp(120), suggestPopup.areaHeight - Theme.dp96), 8 * Theme.dp44) + Theme.dp8
    padding: Theme.dp4
    focus: false
    closePolicy: ZPopupBase.NoAutoClose
    ListView {
        id: suggestList
        ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
        anchors.fill: parent
        clip: true
        interactive: true
        boundsBehavior: Flickable.StopAtBounds
        model: suggestPopup.items
        currentIndex: suggestPopup.index
        onCurrentIndexChanged: positionViewAtIndex(currentIndex, ListView.Contain)
        delegate: PersonRowItem {
            id: sugRow
            required property var modelData
            required property int index
            readonly property bool mention: suggestPopup.mode === "mention"
            ChatItemView {
                id: sugView
                source: sugRow.modelData
            }
            width: suggestList.width
            height: Theme.dp44
            radius: Theme.dp6
            leftInset: Theme.dp8
            rightInset: Theme.dp8
            itemSpacing: Theme.dp8
            lineSpacing: 0
            highlighted: sugRow.index === suggestPopup.index
            avatarSize: sugRow.mention ? 28 : 0
            avatarUrl: sugView.avatar
            avatarIcon: sugView.uid === "-1" ? "mention" : ""
            personName: sugView.name
            colorKey: sugRow.mention && sugView.uid !== "-1" ? sugView.uid : ""
            title: sugRow.mention ? "@" + sugView.name : "/" + sugView.keyword
            titleBold: !sugRow.mention
            titleColor: sugRow.mention ? ThemeManager.textColor : Theme.linkColor
            detail: sugRow.mention ? sugView.hint : sugView.preview
            detailPixelSize: Theme.fontCaption
            onClicked: suggestPopup.chosen(sugRow.index)

            Accessible.role: Accessible.ListItem
            Accessible.name: sugRow.title
        }
    }
}
