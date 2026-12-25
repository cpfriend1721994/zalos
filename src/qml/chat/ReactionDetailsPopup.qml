pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

ZPopupMenu {
    id: reactionPopup
    required property string messageId
    required property ReactionDetailView view
    required property string tab
    required property real areaWidth
    required property real areaHeight
    property ChatReactionPill pill: null
    property bool pinned: false
    property string closedId: ""
    property real anchorCenter: 0
    property real anchorTop: 0
    property real anchorBottom: 0
    readonly property real gap: Theme.dp(6)
    readonly property real roomAbove: reactionPopup.anchorTop - reactionPopup.gap - Theme.dp(8)
    readonly property real roomBelow: reactionPopup.areaHeight - reactionPopup.anchorBottom - reactionPopup.gap - Theme.dp(8)
    readonly property bool below: reactionPopup.roomAbove < Theme.dp(160) && reactionPopup.roomBelow > reactionPopup.roomAbove
    readonly property real listLimit: Math.max(Theme.dp(46), Math.min(Theme.dp(240), (reactionPopup.below ? reactionPopup.roomBelow : reactionPopup.roomAbove)
                                                                      - reactionTabs.implicitHeight - reactionContent.spacing
                                                                      - reactionPopup.topPadding - reactionPopup.bottomPadding))
    signal tabSelected(string emoji)

    function openAt(target: ChatReactionPill, center: real, top: real, bottom: real): void {
        if (InputActivity.touchActive && reactionPopup.closedId === reactionPopup.messageId
                && TextUtils.nowMs() - reactionPopup.hiddenAt < 300) return;
        if (reactionPopup.pill !== null && reactionPopup.pill !== target) reactionPopup.pill.detailsOpen = false;
        reactionPopup.pill = target;
        reactionPopup.pinned = InputActivity.touchActive || target === null || !target.hovered;
        reactionPopup.anchorCenter = center;
        reactionPopup.anchorTop = top;
        reactionPopup.anchorBottom = bottom;
        reactionPopup.open();
        if (target !== null) target.detailsOpen = true;
    }

    objectName: "reactionDetailsPopup"
    closePolicy: reactionPopup.pill !== null && reactionPopup.pill.hovered
                 ? T.Popup.CloseOnEscape : T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    minMenuWidth: Math.min(reactionPopup.areaWidth - Theme.dp(16), Theme.dp(240))
    maxMenuWidth: reactionPopup.minMenuWidth
    cornerRadius: Theme.dp(16)
    x: Math.round(Math.max(Theme.dp(8), Math.min(reactionPopup.areaWidth - reactionPopup.width - Theme.dp(8),
                                                 reactionPopup.anchorCenter - reactionPopup.width / 2)))
    y: Math.round(reactionPopup.below ? reactionPopup.anchorBottom + reactionPopup.gap
                                      : reactionPopup.anchorTop - reactionPopup.height - reactionPopup.gap)
    onPillChanged: if (reactionPopup.pill === null) reactionPopup.close()
    onClosed: {
        reactionPopup.closedId = reactionPopup.messageId;
        if (reactionPopup.pill !== null) reactionPopup.pill.detailsOpen = false;
        reactionPopup.pill = null;
    }

    Connections {
        target: ZaloClient.messageModel
        enabled: reactionPopup.opened
        function onDataChanged(): void { ZaloClient.reactionBoard.detailView(reactionPopup.messageId); }
    }
    Timer {
        interval: 250
        running: reactionPopup.opened && !reactionPopup.pinned && !popupHover.hovered
                 && reactionPopup.pill !== null && !reactionPopup.pill.hovered
        onTriggered: reactionPopup.close()
    }

    contentItem: ColumnLayout {
        id: reactionContent
        spacing: Theme.dp(6)
        HoverHandler { id: popupHover; margin: Theme.dp(6) }

        Flow {
            id: reactionTabs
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
            Layout.preferredHeight: Math.min(reactionList.contentHeight, reactionPopup.listLimit)
            visible: reactionPopup.view.known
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
                        onClicked: ZaloClient.reactionBoard.removeMine(reactionPopup.messageId)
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
}
