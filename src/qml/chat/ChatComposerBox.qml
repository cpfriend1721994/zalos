pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

Rectangle {
    id: composer
    objectName: "composerBox"

    required property ChatDraftAttachments drafts
    required property Component toolsRow
    required property bool moreMenuOpen
    required property real areaHeight

    property bool formattingActive: false
    property string draftConvId: ""
    readonly property ZTextArea input: msgInput
    readonly property bool toolsOnTop: ZaloClient.settings.composerToolsOnTop
    readonly property bool attachHovered: attachButton.hovered
    readonly property bool emojiHovered: emojiButton.hovered

    signal moreRequested(Item anchor)
    signal emojiRequested()
    signal formatMenuRequested(string kind, Item anchor)
    signal listPageRequested(int direction)
    signal listFocusRequested(KeyEvent event)
    signal escapePressed(KeyEvent event)

    readonly property bool shortWindow: (Window.window ? Window.window.height : 800) < Theme.dp(600)
    readonly property int lineHeight: Math.ceil(composerMetrics.height)
    readonly property real oneLineHeight: Math.round((composer.lineHeight + Theme.dp(16)) * 1.1)
    readonly property real maxTextHeight: composer.lineHeight * (composer.shortWindow ? 4 : 9) + Theme.dp(16)
    readonly property real textAreaHeight: Math.max(composer.oneLineHeight,
                                                    Math.min(composer.maxTextHeight, msgInput.contentHeight + Theme.dp(16)))
    readonly property real barsHeight: (composer.formattingActive ? Theme.dp(34) : 0) + (ZaloClient.composerUrgency > 0 ? Theme.dp(26) : 0) + (bankChipLoader.visible ? bankChipLoader.implicitHeight + Theme.dp(4) : 0)
    readonly property real calculatedHeight: (composer.toolsOnTop ? Theme.dp(32) : 0) + composer.barsHeight + composer.textAreaHeight + Theme.dp(4)
    readonly property bool hasDraft: !TextUtils.isBlank(msgInput.text) || !TextUtils.isBlank(msgInput.preeditText) || composer.drafts.count > 0
    readonly property string undoShortcut: ZaloClient.shortcuts.primaryText("edit.undo")
    readonly property string redoShortcut: ZaloClient.shortcuts.primaryText("edit.redo")

    property bool loadingDraft: false
    property int bankHintBin: 0
    property string bankHintName: ""
    property string bankHintNumber: ""
    property string bankHintHolder: ""

    height: calculatedHeight
    implicitHeight: calculatedHeight
    Layout.preferredHeight: calculatedHeight
    color: ThemeManager.chatChromeColor

    Behavior on Layout.preferredHeight {
        NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
    }

    TextMetrics {
        id: composerHintMetrics
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSubtitle
        text: ZaloClient.composerSendHint
    }
    FontMetrics { id: composerMetrics; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSubtitle }

    BankHintsView {
        id: bankHints
        directory: ZaloClient.bankDirectory
    }

    readonly property ChatComposerView suggestSource: ChatComposerView {
        client: ZaloClient
        groupId: ZaloClient.currentConversationId
    }
    ChatSuggestController {
        id: suggest
        source: composer.suggestSource
        isGroup: ZaloClient.currentConversationIsGroup
        allHint: I18n.t("Báo cho cả nhóm", "Notify everyone")
    }

    Timer {
        id: draftSaveTimer
        interval: 400
        onTriggered: if (composer.draftConvId !== "") ZaloClient.saveComposerDraft(composer.draftConvId, msgInput.text)
    }

    Connections {
        target: ZaloClient
        function onTextTooLong(): void { composerShake.restart(); }
        function onNavigationTabChanged(): void {
            if (ZaloClient.currentNavigationTab === "messages") composer.reloadDraft();
        }
        function onGroupMembersChanged(groupId: string): void {
            if (suggest.mode === "mention" && groupId === ZaloClient.currentConversationId) {
                suggest.invalidate();
                composer.updateSuggestions();
            }
        }
    }

    Connections {
        target: ZaloClient.composer
        function onSubmitRequested(): void { composer.handleSubmit(); }
    }

    function focusInput(): void {
        msgInput.forceActiveFocus();
    }

    function insertText(text: string): void {
        msgInput.insert(msgInput.cursorPosition, text);
    }

    function insertEmoji(emoji: string): void {
        const pos = msgInput.cursorPosition;
        let text = emoji;
        if (composer.suggestSource.isPrintableToken(emoji)) {
            const before = pos > 0 ? msgInput.getText(pos - 1, pos) : "";
            const after = msgInput.getText(pos, pos + 1);
            if (before.length > 0 && !composer.suggestSource.hasWhitespace(before)) text = " " + text;
            if (after.length === 0 || !composer.suggestSource.hasWhitespace(after)) text = text + " ";
        }
        msgInput.insert(pos, text);
        msgInput.forceActiveFocus();
    }

    function loadDraft(): void {
        draftSaveTimer.stop();
        composer.draftConvId = ZaloClient.currentConversationId;
        composer.loadingDraft = true;
        ZaloClient.composer.resetPreedit();
        msgInput.text = composer.draftConvId !== "" ? ZaloClient.draftFor(composer.draftConvId) : "";
        msgInput.cursorPosition = msgInput.text.length;
        ZaloClient.composer.clearFormatting(0, 0);
        ZaloClient.restoreDraftMentions(composer.draftConvId);
        composer.loadingDraft = false;
    }

    function reloadDraft(): void {
        if (composer.draftConvId === "") return;
        const d = ZaloClient.draftFor(composer.draftConvId);
        if (d === msgInput.text) return;
        composer.loadingDraft = true;
        msgInput.text = d;
        msgInput.cursorPosition = msgInput.text.length;
        ZaloClient.restoreDraftMentions(composer.draftConvId);
        composer.loadingDraft = false;
    }

    function flushDraft(): void {
        if (draftSaveTimer.running && composer.draftConvId !== "") ZaloClient.saveComposerDraft(composer.draftConvId, msgInput.text);
    }

    function closeSuggestions(): void {
        suggest.close();
    }

    function composedText(): string {
        return TextUtils.withPreedit(msgInput.text, msgInput.preeditText, msgInput.cursorPosition);
    }

    function cursorPos(): int {
        return msgInput.cursorPosition + (msgInput.preeditText ? msgInput.preeditText.length : 0);
    }

    function updateSuggestions(): void {
        suggest.update(composer.composedText(), composer.cursorPos());
    }

    function acceptSuggestion(at: int): void {
        suggest.accept(at, composer.composedText(), composer.cursorPos());
    }

    function refreshBankHint(): void {
        const text = msgInput.text;
        if (!composer.suggestSource.hasDigitRun(text, 6)) {
            composer.bankHintNumber = "";
            return;
        }
        bankHints.text = text;
        if (bankHints.count === 0) {
            composer.bankHintNumber = "";
            return;
        }
        const hint = bankHints.first;
        composer.bankHintBin = hint.bin;
        composer.bankHintName = hint.bankName;
        composer.bankHintHolder = hint.holderName;
        composer.bankHintNumber = hint.accountNumber;
    }

    function handleSubmit(): void {
        if (suggest.count > 0) {
            composer.acceptSuggestion(suggest.index);
            return;
        }
        if (suggest.mode === "gif") return;
        composer.send();
    }

    function handleReturn(event: KeyEvent): void {
        event.accepted = true;
        ZaloClient.composer.flushPreedit();
        if (ZaloClient.composer.sendsOnKey(event.key, event.modifiers)) {
            composer.handleSubmit();
            return;
        }
        msgInput.insert(msgInput.cursorPosition, "\n");
    }

    function send(): void {
        ZaloClient.composer.flushPreedit();
        const attachmentUrls = composer.drafts.urls();
        if (!ZaloClient.chatController.submitComposer(msgInput.text, attachmentUrls)) return;
        if (composer.drafts.count > 0) composer.drafts.clear();
        msgInput.text = "";
        suggest.close();
    }

    function applyStyle(st: string): void {
        if (!ZaloClient.composer.apply(st, msgInput.selectionStart, msgInput.selectionEnd))
            ZaloClient.showNotice(I18n.t("Chọn đoạn chữ cần định dạng", "Select the text to format"));
        msgInput.forceActiveFocus();
    }

    function toggleList(st: string): void {
        ZaloClient.composer.toggleList(st, msgInput.selectionStart, msgInput.selectionEnd);
        msgInput.forceActiveFocus();
    }

    function changeIndent(delta: int): void {
        ZaloClient.composer.changeIndent(delta, msgInput.selectionStart, msgInput.selectionEnd);
        msgInput.forceActiveFocus();
    }

    function clearFormatting(): void {
        ZaloClient.composer.clearFormatting(msgInput.selectionStart, msgInput.selectionEnd);
        msgInput.forceActiveFocus();
    }

    Loader {
        anchors.fill: composer
        z: 50
        active: ZaloClient.voiceRecorder.recording
        sourceComponent: ComposerRecordingBar {
            animate: composer.visible && UiWindow.showing
        }
    }

    ColumnLayout {
        anchors.fill: composer
        spacing: 0

        Loader {
            active: composer.toolsOnTop
            visible: active
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(32)
            sourceComponent: composer.toolsRow
        }

        Loader {
            id: bankChipLoader
            active: composer.bankHintNumber !== ""
            visible: active
            Layout.fillWidth: true
            Layout.leftMargin: Theme.dp(12)
            Layout.rightMargin: Theme.dp(12)
            Layout.topMargin: Theme.dp(4)
            Layout.preferredHeight: bankChipLoader.implicitHeight
            sourceComponent: ComposerBankChips {
                bin: composer.bankHintBin
                bankName: composer.bankHintName
                accountNumber: composer.bankHintNumber
                canSend: composer.bankHintBin > 0 && ZaloClient.currentConversationId !== ""
                onSendRequested: {
                    ZaloClient.sendBankCard(composer.bankHintBin, composer.bankHintNumber, composer.bankHintHolder);
                    msgInput.clear();
                }
                onSaveRequested: ZaloClient.ui.openBankAccounts(msgInput.text)
            }
        }

        ComposerUrgencyChip {
            id: urgencyChip
            visible: ZaloClient.composerUrgency > 0
            Layout.fillWidth: true
            Layout.preferredHeight: urgencyChip.visible ? 26 : 0
            urgency: ZaloClient.composerUrgency
            onClearRequested: ZaloClient.setComposerUrgency(0)
        }

        ComposerFormatToolbar {
            Layout.fillWidth: true
            active: composer.formattingActive
            undoShortcut: composer.undoShortcut
            redoShortcut: composer.redoShortcut
            onCloseRequested: composer.formattingActive = false
            onActionTriggered: function(st: string, anchor: Item): void {
                if (st === "size" || st === "color") composer.formatMenuRequested(st, anchor);
                else if (st === "lst_1" || st === "lst_2") composer.toggleList(st);
                else if (st === "ind_inc") composer.changeIndent(1);
                else if (st === "ind_dec") composer.changeIndent(-1);
                else if (st === "undo") { msgInput.undo(); msgInput.forceActiveFocus(); }
                else if (st === "redo") { msgInput.redo(); msgInput.forceActiveFocus(); }
                else if (st === "clear") composer.clearFormatting();
                else composer.applyStyle(st);
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            ZIconButton {
                id: attachButton
                objectName: "composerAttachButton"
                visible: !composer.toolsOnTop
                Layout.alignment: Qt.AlignVCenter
                Layout.leftMargin: Theme.dp(6)
                iconName: "more_horiz"
                iconFilled: false
                onHoveredChanged: if (attachButton.hovered && !composer.moreMenuOpen) composer.moreRequested(attachButton)
                onClicked: composer.moreRequested(attachButton)
            }

            Item {
                id: composerLayer
                Layout.fillWidth: true
                Layout.fillHeight: true

                MouseArea {
                    objectName: "msgInputPadding"
                    anchors.fill: composerLayer
                    cursorShape: Qt.IBeamCursor
                    acceptedButtons: Qt.LeftButton
                    onPressed: {
                        if (!msgInput.activeFocus) msgInput.cursorPosition = msgInput.length;
                        msgInput.forceActiveFocus();
                    }
                }

                Text {
                    visible: msgInput.length === 0 && msgInput.preeditText === ""
                        && composerLayer.width > composerHintMetrics.advanceWidth + Theme.dp(24)
                    x: flickArea.x
                    y: flickArea.y + msgInput.cursorRectangle.y
                    height: msgInput.cursorRectangle.height
                    verticalAlignment: Text.AlignVCenter
                    text: composerHintMetrics.text
                    color: ThemeManager.placeholderColor
                    font: msgInput.font
                    textFormat: Text.PlainText
                }

                Flickable {
                    id: flickArea
                    anchors.fill: composerLayer
                    anchors.leftMargin: Theme.dp(12)
                    anchors.rightMargin: Theme.dp(12)
                    transform: Translate { id: composerShift }
                    SequentialAnimation {
                        id: composerShake
                        NumberAnimation { target: composerShift; property: "x"; to: -Theme.dp(6); duration: 40 }
                        NumberAnimation { target: composerShift; property: "x"; to: Theme.dp(6); duration: 80 }
                        NumberAnimation { target: composerShift; property: "x"; to: -Theme.dp(4); duration: 70 }
                        NumberAnimation { target: composerShift; property: "x"; to: 0; duration: 60 }
                    }
                    anchors.topMargin: Math.max(Theme.dp(10), (composerLayer.height - msgInput.contentHeight) / 2)
                    anchors.bottomMargin: Math.max(Theme.dp(10), (composerLayer.height - msgInput.contentHeight) / 2)
                    contentWidth: width
                    clip: true
                    contentHeight: msgInput.contentHeight
                    objectName: "composerFlick"
                    boundsBehavior: Flickable.StopAtBounds
                    T.ScrollBar.vertical: ZScrollBar {
                        objectName: "composerScrollBar"
                        parent: composerLayer
                        x: composerLayer.width - width
                        y: flickArea.y
                        height: flickArea.height
                        visible: flickArea.contentHeight > flickArea.height + 1
                        policy: T.ScrollBar.AlwaysOn
                    }

                    ZTextArea {
                        id: msgInput
                        width: flickArea.width
                        height: Math.max(flickArea.height, msgInput.contentHeight)
                        ZEditMenuTap {
                            field: msgInput
                            formattingEnabled: true
                            onFormatStyleRequested: function(st: string): void { composer.applyStyle(st); }
                            onFormatListRequested: function(st: string): void { composer.toggleList(st); }
                            onClearFormattingRequested: composer.clearFormatting()
                        }
                        objectName: "msgInput"
                        wrapMode: TextEdit.Wrap
                        color: ThemeManager.textColor
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSubtitle
                        persistentSelection: true
                        Component.onCompleted: ZaloClient.composer.attach(msgInput.textDocument, msgInput)
                        onCursorRectangleChanged: {
                            const r = msgInput.cursorRectangle;
                            if (r.y < flickArea.contentY) flickArea.contentY = r.y;
                            else if (r.y + r.height > flickArea.contentY + flickArea.height)
                                flickArea.contentY = r.y + r.height - flickArea.height;
                        }
                        onSelectionStartChanged: ZaloClient.composer.refresh(msgInput.selectionStart, msgInput.selectionEnd)
                        onSelectionEndChanged: ZaloClient.composer.refresh(msgInput.selectionStart, msgInput.selectionEnd)
                        padding: 0
                        background: null

                        Keys.onPressed: function(event: KeyEvent): void {
                            if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_V) {
                                if (ZaloClient.pasteClipboardToDraft()) {
                                    event.accepted = true;
                                    return;
                                }
                            } else if (event.key === Qt.Key_Escape && composer.drafts.count > 0) {
                                composer.drafts.removeAt(composer.drafts.count - 1);
                                event.accepted = true;
                                return;
                            } else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_B) {
                                event.accepted = true;
                                composer.applyStyle("b");
                            } else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_I) {
                                event.accepted = true;
                                composer.applyStyle("i");
                            } else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_U) {
                                event.accepted = true;
                                composer.applyStyle("u");
                            } else if ((event.modifiers & Qt.ControlModifier) && (event.modifiers & Qt.ShiftModifier) && event.key === Qt.Key_X) {
                                event.accepted = true;
                                composer.applyStyle("s");
                            } else if ((event.modifiers & Qt.ControlModifier) && (event.modifiers & Qt.ShiftModifier) && event.key === Qt.Key_N) {
                                event.accepted = true;
                                composer.clearFormatting();
                            } else if ((event.modifiers & Qt.ControlModifier) && (event.modifiers & Qt.ShiftModifier) && event.key === Qt.Key_Z) {
                                event.accepted = true;
                                msgInput.redo();
                            } else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_Z) {
                                event.accepted = true;
                                msgInput.undo();
                            } else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_Y) {
                                event.accepted = true;
                                msgInput.redo();
                            } else if (event.modifiers === Qt.NoModifier && event.key === Qt.Key_PageUp) {
                                composer.listPageRequested(-1);
                                event.accepted = true;
                            } else if (event.modifiers === Qt.NoModifier && event.key === Qt.Key_PageDown) {
                                composer.listPageRequested(1);
                                event.accepted = true;
                            }
                        }

                        onTextChanged: {
                            composer.updateSuggestions();
                            composer.refreshBankHint();
                            if (msgInput.preeditText === "") {
                                ZaloClient.updateStickerSuggestions(msgInput.text);
                                ZaloClient.updatePhoneCardSuggestion(msgInput.text);
                            }
                            if (!composer.loadingDraft) {
                                draftSaveTimer.restart();
                                if (msgInput.activeFocus && (msgInput.text !== "" || msgInput.preeditText !== "")) {
                                    ZaloClient.notifyTyping();
                                }
                            }
                        }
                        onPreeditTextChanged: {
                            composer.updateSuggestions();
                            if (!composer.loadingDraft && msgInput.activeFocus && msgInput.preeditText !== "") {
                                ZaloClient.notifyTyping();
                            }
                        }
                        onCursorPositionChanged: {
                            ZaloClient.composer.refresh(msgInput.selectionStart, msgInput.selectionEnd);
                            if (suggest.mode !== "") composer.updateSuggestions();
                        }
                        Keys.onUpPressed: function(event: KeyEvent): void {
                            if (suggest.count === 0 && msgInput.text === "" && msgInput.preeditText === ""
                                    && event.modifiers === Qt.NoModifier) {
                                composer.listFocusRequested(event);
                                return;
                            }
                            if (suggest.count === 0) { event.accepted = false; return; }
                            suggest.index = (suggest.index + suggest.count - 1) % suggest.count;
                        }
                        Keys.onDownPressed: function(event: KeyEvent): void {
                            if (suggest.count === 0) { event.accepted = false; return; }
                            suggest.index = (suggest.index + 1) % suggest.count;
                        }
                        Keys.onTabPressed: function(event: KeyEvent): void {
                            if (suggest.count === 0) { event.accepted = false; return; }
                            composer.acceptSuggestion(suggest.index);
                        }

                        Keys.onReturnPressed: function(event: KeyEvent): void {
                            composer.handleReturn(event);
                        }
                        Keys.onEnterPressed: function(event: KeyEvent): void {
                            composer.handleReturn(event);
                        }
                        Keys.onEscapePressed: function(event: KeyEvent): void {
                            if (suggest.count > 0) {
                                event.accepted = true;
                                suggest.close();
                                return;
                            }
                            composer.escapePressed(event);
                        }
                    }
                }

                ChatGifSuggestPopup {
                    count: suggest.count
                    mode: suggest.mode
                    items: suggest.items
                    index: suggest.index
                    composerFocused: msgInput.activeFocus
                    composerY: composer.y
                    hostWidth: composerLayer.width
                    areaHeight: composer.areaHeight
                    onChosen: function(index: int): void { composer.acceptSuggestion(index); }
                }

                ChatSuggestPopup {
                    count: suggest.count
                    mode: suggest.mode
                    items: suggest.items
                    index: suggest.index
                    composerFocused: msgInput.activeFocus
                    composerY: composer.y
                    areaHeight: composer.areaHeight
                    onChosen: function(index: int): void { composer.acceptSuggestion(index); }
                }
            }

            ZIconButton {
                id: emojiButton
                objectName: "composerEmojiButton"
                Layout.alignment: Qt.AlignVCenter
                iconName: "sticker"
                onClicked: composer.emojiRequested()
            }

            ComposerSendButtons {
                Layout.alignment: Qt.AlignVCenter
                Layout.rightMargin: Theme.dp(6)
                hasDraft: composer.hasDraft
                onSendRequested: composer.send()
            }
        }
    }
}
