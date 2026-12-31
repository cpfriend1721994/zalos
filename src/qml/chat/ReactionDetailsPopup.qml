pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopupMenu {
    id: reactionPopup
    required property string messageId
    required property ReactionDetailView view
    required property string tab
    required property real areaWidth
    required property real areaHeight
    property ChatReactionPill pill: null
    property string closedId: ""
    readonly property real gap: Theme.dp(6)
    readonly property real roomAbove: reactionPopup.view.anchorTop - reactionPopup.gap - Theme.dp(8)
    readonly property real roomBelow: reactionPopup.areaHeight - reactionPopup.view.anchorBottom - reactionPopup.gap - Theme.dp(8)
    readonly property bool below: reactionPopup.roomAbove < Theme.dp(160) && reactionPopup.roomBelow > reactionPopup.roomAbove
    readonly property real listLimit: Math.max(Theme.dp(46), Math.min(Theme.dp(240), (reactionPopup.below ? reactionPopup.roomBelow : reactionPopup.roomAbove)
                                                                      - reactionTabs.implicitHeight - reactionContent.spacing
                                                                      - reactionPopup.topPadding - reactionPopup.bottomPadding))
    readonly property real othersWidth: reactionPopup.view.othersTextWidth + Theme.dp(6)
    readonly property real ownWidth: reactionPopup.view.ownTextWidth > 0
                                     ? reactionPopup.view.ownTextWidth + removeSize.implicitWidth + 2 * Theme.dp(10) : 0
    readonly property real rowsWidth: Math.ceil(Math.max(reactionPopup.othersWidth, reactionPopup.ownWidth)) + Theme.dp(34) + Theme.dp(10)
                                      + 2 * Theme.dp(6) + 2 + reactionPopup.leftPadding + reactionPopup.rightPadding
    signal tabSelected(string emoji)

    function openAt(target: ChatReactionPill, center: real, top: real, bottom: real): void {
        if (InputActivity.touchActive
                && reactionPopup.view.justClosed(reactionPopup.messageId, reactionPopup.closedId, reactionPopup.hiddenAt)) return;
        if (reactionPopup.pill !== null && reactionPopup.pill !== target) reactionPopup.pill.detailsOpen = false;
        reactionPopup.pill = target;
        reactionPopup.view.placeAt(InputActivity.touchActive, target !== null && target.hovered, center, top, bottom);
        reactionPopup.open();
        if (target !== null) target.detailsOpen = true;
    }

    objectName: "reactionDetailsPopup"
    closePolicy: reactionPopup.pill !== null && reactionPopup.pill.hovered
                 ? ZPopupBase.CloseOnEscape : ZPopupBase.CloseOnEscape | ZPopupBase.CloseOnPressOutside
    minMenuWidth: Math.min(reactionPopup.areaWidth - Theme.dp(16), Math.max(Theme.dp(240), reactionPopup.rowsWidth))
    maxMenuWidth: reactionPopup.minMenuWidth
    cornerRadius: Theme.dp(16)
    x: Math.round(Math.max(Theme.dp(8), Math.min(reactionPopup.areaWidth - reactionPopup.width - Theme.dp(8),
                                                 reactionPopup.view.anchorCenter - reactionPopup.width / 2)))
    y: Math.round(reactionPopup.below ? reactionPopup.view.anchorBottom + reactionPopup.gap
                                      : reactionPopup.view.anchorTop - reactionPopup.height - reactionPopup.gap)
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
        running: reactionPopup.opened && !reactionPopup.view.pinned && !popupHover.hovered
                 && reactionPopup.pill !== null && !reactionPopup.pill.hovered
        onTriggered: reactionPopup.close()
    }

    contentItem: ColumnLayout {
        id: reactionContent
        spacing: Theme.dp(6)
        HoverHandler { id: popupHover; margin: Theme.dp(6) }
        ZButton {
            id: removeSize
            visible: false
            variant: "secondary"
            fontPx: Theme.fontBodyLarge
            text: I18n.t("Gỡ", "Remove")
        }

        Flow {
            id: reactionTabs
            Layout.fillWidth: true
            spacing: Theme.dp(6)
            visible: reactionPopup.view.known
            Repeater {
                model: reactionPopup.view.tabs
                ZButton {
                    id: tabChip
                    required property ReactionGroupView modelData
                    objectName: "reactionTab"
                    variant: "chip"
                    fontPx: Theme.fontBodyLarge
                    active: reactionPopup.tab === tabChip.modelData.emoji
                    text: (tabChip.modelData.emoji !== "" ? tabChip.modelData.emoji : I18n.t("Tất cả", "All")) + " " + tabChip.modelData.count
                    onClicked: reactionPopup.tabSelected(tabChip.modelData.emoji)
                }
            }
        }
        ZHint {
            visible: !reactionPopup.view.known
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            font.pixelSize: Theme.fontBodyLarge
            text: I18n.t("Chưa có danh sách người thả cảm xúc cho tin nhắn này (chỉ có với cảm xúc nhận được khi Zalos đang chạy).",
                         "Who reacted is not known for this message (only reactions received while Zalos is running).")
        }
        ListView {
            id: reactionList
            objectName: "reactionPeopleList"
            ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(reactionList.contentHeight, reactionPopup.listLimit)
            visible: reactionPopup.view.known
            clip: true
            reuseItems: true
            spacing: 2
            model: reactionPopup.view.shownPeople
            delegate: PersonRowItem {
                id: personRow
                required property ReactionPersonView modelData
                readonly property string reactionText: reactionPopup.tab !== ""
                    ? reactionPopup.tab + " " + personRow.modelData.countOf(reactionPopup.tab)
                    : personRow.modelData.emojis + (personRow.modelData.count > 1 ? " " + personRow.modelData.count : "")
                width: reactionList.width
                height: Math.max(Theme.dp(46), personRow.contentHeight + Theme.dp(8))
                radius: Theme.dp(8)
                avatarSize: 34
                leftInset: Theme.dp(6)
                rightInset: Theme.dp(6)
                itemSpacing: Theme.dp(10)
                interactive: !personRow.modelData.isMe
                avatarUrl: personRow.modelData.avatar
                personName: personRow.modelData.name
                title: personRow.modelData.name + (personRow.modelData.isMe ? I18n.t(" (Bạn)", " (You)") : "")
                note: personRow.modelData.isMe ? "" : personRow.reactionText
                titlePixelSize: Theme.fontBodyLarge
                notePixelSize: Theme.fontBodyLarge
                trailingWidth: ownReaction.width
                onClicked: {
                    if (personRow.modelData.isMe) return;
                    reactionPopup.close();
                    ZaloClient.viewProfile(personRow.modelData.uid);
                }

                Accessible.role: Accessible.ListItem
                Accessible.name: personRow.title + ". " + personRow.reactionText

                Loader {
                    id: ownReaction
                    active: personRow.modelData.isMe
                    x: personRow.width - personRow.rightInset - ownReaction.width
                    y: Math.round((personRow.height - ownReaction.height) / 2)
                    sourceComponent: Row {
                        id: ownRow
                        spacing: personRow.itemSpacing
                        ZButton {
                            variant: "secondary"
                            fontPx: Theme.fontBodyLarge
                            text: I18n.t("Gỡ", "Remove")
                            onClicked: ZaloClient.reactionBoard.removeMine(reactionPopup.messageId)
                        }
                        ZText {
                            anchors.verticalCenter: ownRow.verticalCenter
                            text: personRow.reactionText
                            font.pixelSize: Theme.fontBodyLarge
                            color: ThemeManager.secondaryTextColor
                        }
                    }
                }
            }
        }
    }
}
