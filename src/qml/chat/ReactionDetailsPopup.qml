pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

ZDialog {
    id: reactionPopup
    required property string messageId
    required property ReactionDetailView view
    required property string tab
    required property real areaWidth
    required property real areaHeight
    signal tabSelected(string emoji)

    focus: true
    anchors.centerIn: parent
    width: Math.min(reactionPopup.areaWidth - 32, 360)
    height: Math.min(reactionPopup.areaHeight - 60, 420)
    padding: 14
    cornerRadius: 12
    contentSpacing: 10
    titlePixelSize: Theme.fontSubtitle
    title: I18n.t("Cảm xúc", "Reactions")

    Connections {
        target: ZaloClient.messageModel
        enabled: reactionPopup.opened
        function onDataChanged(): void { ZaloClient.reactionDetailView(reactionPopup.messageId); }
    }

    Flow {
        Layout.fillWidth: true
        spacing: Theme.dp(6)
        visible: reactionPopup.view.known
        Repeater {
            model: reactionPopup.view.tabs
            Rectangle {
                id: tabRect
                required property ReactionGroupView modelData
                readonly property bool active: reactionPopup.tab === tabRect.modelData.emoji
                height: Theme.dp(28)
                width: tabText.implicitWidth + Theme.dp(20)
                radius: height / 2
                color: tabRect.active ? ThemeManager.selectedColor : (tabMouse.containsMouse ? ThemeManager.inputFillHoverColor : ThemeManager.inputFillColor)
                ZText {
                    id: tabText
                    anchors.centerIn: tabRect
                    text: (tabRect.modelData.emoji !== "" ? tabRect.modelData.emoji : I18n.t("Tất cả", "All")) + " " + tabRect.modelData.count
                    font.pixelSize: Theme.fontSmall
                    font.weight: tabRect.active ? Font.DemiBold : Font.Normal
                }
                MouseArea {
                    id: tabMouse
                    anchors.fill: tabRect
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: reactionPopup.tabSelected(tabRect.modelData.emoji)
                }
            }
        }
    }
    ZText {
        visible: !reactionPopup.view.known
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: I18n.t("Chưa có danh sách người thả cảm xúc cho tin nhắn này (chỉ có với cảm xúc nhận được khi Zalos đang chạy).",
                     "Who reacted is not known for this message (only reactions received while Zalos is running).")
        font.pixelSize: Theme.fontSmall
        color: ThemeManager.secondaryTextColor
    }
    ListView {
        id: reactionList
        T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        reuseItems: true
        spacing: 2
        model: reactionPopup.view.shownPeople
        delegate: Rectangle {
            id: personRow
            required property ReactionPersonView modelData
            width: reactionList.width
            height: Math.max(Theme.dp(46), personRowLayout.implicitHeight + Theme.dp(8))
            radius: Theme.dp(8)
            color: personHover.hovered ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
            HoverHandler { id: personHover }
            RowLayout {
                id: personRowLayout
                anchors.fill: personRow
                anchors.leftMargin: Theme.dp(6)
                anchors.rightMargin: Theme.dp(6)
                spacing: Theme.dp(10)
                ZAvatar { size: 34; avatarUrl: personRow.modelData.avatar; name: personRow.modelData.name }
                ZText {
                    id: personName
                    Layout.fillWidth: true
                    text: personRow.modelData.name + (personRow.modelData.isMe ? I18n.t(" (Bạn)", " (You)") : "")
                    elide: Text.ElideRight
                    font.weight: Font.Normal
                    MouseArea {
                        anchors.fill: personName
                        enabled: !personRow.modelData.isMe
                        cursorShape: personRow.modelData.isMe ? Qt.ArrowCursor : Qt.PointingHandCursor
                        onClicked: { reactionPopup.close(); ZaloClient.viewProfile(personRow.modelData.uid); }
                    }
                }
                ZButton {
                    visible: personRow.modelData.isMe
                    variant: "secondary"
                    text: I18n.t("Gỡ", "Remove")
                    onClicked: ZaloClient.removeMyReaction(reactionPopup.messageId)
                }
                ZText {
                    text: reactionPopup.tab !== ""
                          ? reactionPopup.tab + " " + personRow.modelData.countOf(reactionPopup.tab)
                          : personRow.modelData.emojis + (personRow.modelData.count > 1 ? " " + personRow.modelData.count : "")
                    font.pixelSize: Theme.fontSubtitle
                    color: ThemeManager.secondaryTextColor
                }
            }
        }
    }
}
