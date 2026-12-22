pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Rectangle {
    id: bar
    objectName: "inChatSearchBar"
    property real availableHeight: 0
    property list<string> hits: []
    property int cursor: -1
    readonly property string focusId: bar.cursor >= 0 && bar.cursor < bar.hits.length ? bar.hits[bar.cursor] : ""
    readonly property bool resultsOpen: searchResultsPopup.visible
    signal hitRequested()
    signal closeRequested()

    ChatSearchHitModel {
        id: hitResultsModel
        active: searchResultsPopup.visible
    }

    function focusInput(): void {
        inChatSearchInput.forceActiveFocus();
        inChatSearchInput.selectAll();
    }

    function reset(): void {
        searchResultsPopup.close();
        inChatSearchInput.text = "";
        hitResultsModel.clear();
        bar.hits = [];
        bar.cursor = -1;
    }

    function closeResults(): void {
        searchResultsPopup.close();
    }

    function runSearch(): void {
        const pre = inChatSearchInput.preeditText;
        const pos = Math.max(0, Math.min(inChatSearchInput.cursorPosition, inChatSearchInput.length));
        const q = (pre !== "")
                  ? TextUtils.substring(inChatSearchInput.text, 0, pos) + pre + TextUtils.substring(inChatSearchInput.text, pos, inChatSearchInput.length)
                  : inChatSearchInput.text;
        ZaloClient.requestConversationHits(q);
    }

    function applyHits(hits: var): void {
        hitResultsModel.setHitsReversed(hits);
        bar.hits = hitResultsModel.msgIds;
        bar.cursor = bar.hits.length > 0 ? bar.hits.length - 1 : -1;
        if (bar.hits.length === 0) searchResultsPopup.close();
        bar.hitRequested();
    }

    Connections {
        target: ZaloClient
        function onConversationHitsReady(hits: var): void {
            bar.applyHits(hits);
        }
    }

    function openSearchHitAt(listIndex: int): void {
        const cursor = bar.hits.length - 1 - listIndex;
        if (cursor < 0 || cursor >= bar.hits.length) return;
        bar.cursor = cursor;
        searchResultsPopup.close();
        bar.hitRequested();
    }

    function stepSearch(delta: int): void {
        if (bar.hits.length === 0) return;
        bar.cursor = (bar.cursor + delta + bar.hits.length) % bar.hits.length;
        bar.hitRequested();
    }
    color: ThemeManager.chatChromeColor

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.dp(16)
        anchors.rightMargin: Theme.dp(16)
        spacing: Theme.dp(10)

        ZIcon { name: "search"; size: 16; color: Theme.zaloBlue }

        TextInput {
            id: inChatSearchInput
            selectionColor: ThemeManager.accentColor
            selectedTextColor: ThemeManager.selectionTextColor
            ZEditMenu {
                id: inChatSearchInputEditMenu
                target: inChatSearchInput
            }
            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: function(point: QEventPoint): void { inChatSearchInputEditMenu.openAt(point.position); }
            }
            objectName: "inChatSearchInput"
            Layout.fillWidth: true
            color: ThemeManager.textColor
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            clip: true

            onTextChanged: searchDebounce.restart()
            onPreeditTextChanged: searchDebounce.restart()
            Keys.onReturnPressed: function(event: KeyEvent): void {
                event.accepted = true;
                InputMethodControl.commit();
                bar.stepSearch((event.modifiers & Qt.ShiftModifier) ? 1 : -1);
            }
            Keys.onEnterPressed: function(event: KeyEvent): void {
                event.accepted = true;
                InputMethodControl.commit();
                bar.stepSearch((event.modifiers & Qt.ShiftModifier) ? 1 : -1);
            }
            Keys.onEscapePressed: {
                if (searchResultsPopup.visible) searchResultsPopup.close();
                else bar.closeRequested();
            }
            Timer { id: searchDebounce; interval: 200; onTriggered: bar.runSearch() }

            ZText {
                text: I18n.t("Tìm tin nhắn trong cuộc trò chuyện (không cần dấu)...",
                             "Search messages in this conversation...")
                color: ThemeManager.secondaryTextColor
                visible: inChatSearchInput.length === 0 && inChatSearchInput.preeditText === "" && !inChatSearchInput.activeFocus
                anchors.verticalCenter: inChatSearchInput.verticalCenter
            }
        }

        ZText {
            visible: !TextUtils.isBlank(inChatSearchInput.text) || !TextUtils.isBlank(inChatSearchInput.preeditText)
            text: bar.hits.length === 0
                  ? I18n.t("Không có kết quả trong tin đã tải", "No results in loaded messages")
                  : (bar.hits.length - bar.cursor) + "/" + bar.hits.length
            font.pixelSize: Theme.fontCaption
            color: bar.hits.length === 0 ? ThemeManager.secondaryTextColor : Theme.zaloBlue
        }

        ListModel {
            id: searchStepModel
            ListElement { icon: "arrow_up"; step: -1; vi: "Kết quả trước"; en: "Previous result" }
            ListElement { icon: "arrow_down"; step: 1; vi: "Kết quả sau"; en: "Next result" }
        }
        Repeater {
            model: searchStepModel
            Rectangle {
                id: searchStepBtn
                required property string icon
                required property int step
                required property string vi
                required property string en
                visible: bar.hits.length > 1
                width: Theme.dp(24)
                height: Theme.dp(24)
                radius: width / 2
                color: stepMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                ZIcon { anchors.centerIn: parent; name: searchStepBtn.icon; size: 14; color: ThemeManager.secondaryTextColor }
                MouseArea {
                    id: stepMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: bar.stepSearch(searchStepBtn.step)
                    ZTip {
                        shown: stepMouse.containsMouse
                        openDelay: 400
                        text: I18n.t(searchStepBtn.vi, searchStepBtn.en)
                    }
                }
            }
        }

        ZIconButton {
            objectName: "searchResultsButton"
            visible: bar.hits.length > 0
            width: Theme.dp(24)
            height: Theme.dp(24)
            radius: width / 2
            iconName: searchResultsPopup.visible ? "eye_off" : "eye"
            iconSize: 16
            highlighted: searchResultsPopup.visible
            iconColor: searchResultsPopup.visible ? Theme.zaloBlue : ThemeManager.secondaryTextColor
            tooltip: searchResultsPopup.visible ? I18n.t("Ẩn danh sách kết quả", "Hide result list")
                                                : I18n.t("Xem danh sách kết quả", "Show result list")
            onClicked: {
                if (searchResultsPopup.visible) searchResultsPopup.close();
                else searchResultsPopup.open();
            }
        }

        ZIconButton {
            width: Theme.dp(24)
            height: Theme.dp(24)
            iconName: "close"
            iconSize: 14
            iconColor: ThemeManager.secondaryTextColor
            tooltip: I18n.t("Đóng", "Close")
            onClicked: bar.closeRequested()
        }
    }

    ZPopup {
        id: searchResultsPopup
        objectName: "searchResultsPopup"
        x: Theme.dp(8)
        y: bar.height + Theme.dp(4)
        width: bar.width - Theme.dp(16)
        height: Math.min(resultsHeader.implicitHeight + searchResultsList.contentHeight + 24,
                         Math.max(160, bar.availableHeight * 0.55))
        padding: 1
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent
        background: ZSurface {
            radius: Theme.dp(8)
            color: ThemeManager.elevatedSurfaceColor
            border.color: ThemeManager.popupBorderColor
        }
        onOpened: searchResultsList.positionViewAtIndex(Math.max(0, bar.hits.length - 1 - bar.cursor),
                                                         ListView.Contain)

        contentItem: ColumnLayout {
            spacing: 0

            ZText {
                id: resultsHeader
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                Layout.topMargin: 12
                Layout.bottomMargin: 10
                text: I18n.t("%1 kết quả trong cuộc trò chuyện", "%1 results in this conversation").arg(bar.hits.length)
                font.pixelSize: Theme.fontSmall
                font.weight: Font.DemiBold
                color: ThemeManager.secondaryTextColor
            }

            ListView {
                id: searchResultsList
                objectName: "searchResultsList"
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                reuseItems: true
                boundsBehavior: Flickable.StopAtBounds
                model: hitResultsModel
                delegate: Rectangle {
                    id: resultRow
                    required property int index
                    required property string avatar
                    required property string senderName
                    required property string text
                    required property real ts
                    readonly property bool current: bar.hits.length - 1 - bar.cursor === resultRow.index
                    width: searchResultsList.width
                    height: Theme.dp(60)
                    bottomLeftRadius: resultRow.index === searchResultsList.count - 1 ? Theme.dp(7) : 0
                    bottomRightRadius: resultRow.index === searchResultsList.count - 1 ? Theme.dp(7) : 0
                    color: resultRow.current ? ThemeManager.selectedColor
                           : (resultHover.hovered ? ThemeManager.hoverColor : ThemeManager.hoverClearColor)
                    HoverHandler { id: resultHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: bar.openSearchHitAt(resultRow.index) }
                    SearchHitRow {
                        anchors.fill: parent
                        avatarUrl: resultRow.avatar
                        title: resultRow.senderName
                        subtitle: resultRow.text
                        dateText: TextUtils.searchDate(resultRow.ts)
                    }
                }
            }
        }
    }
}
