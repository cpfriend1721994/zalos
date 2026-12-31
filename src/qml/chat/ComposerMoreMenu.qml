pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ZHoverMenu {
    property Item anchorItem: null
    property real anchoredX: 0
    property real anchoredY: 0
    required property bool toolsOnTop
    required property real composerTop
    required property Item composerBox
    required property bool attachHovered
    required property bool isFormattingActive

    signal repositionRequested()
    signal toolRequested(string toolId)

    id: composerMoreMenu
    objectName: "composerMoreMenu"
    triggerHovered: composerMoreMenu.attachHovered
    x: composerMoreMenu.toolsOnTop ? anchoredX : Theme.dp(12)
    y: composerMoreMenu.toolsOnTop ? anchoredY : Math.max(8, composerMoreMenu.composerTop - height - Theme.dp(12))
    onImplicitHeightChanged: composerMoreMenu.repositionIfOpen()

    function repositionIfOpen(): void {
        if (composerMoreMenu.opened) composerMoreMenu.repositionRequested();
    }
    Connections {
        target: composerMoreMenu.anchorItem
        ignoreUnknownSignals: true
        function onXChanged(): void { composerMoreMenu.repositionIfOpen(); }
        function onYChanged(): void { composerMoreMenu.repositionIfOpen(); }
        function onWidthChanged(): void { composerMoreMenu.repositionIfOpen(); }
        function onHeightChanged(): void { composerMoreMenu.repositionIfOpen(); }
    }
    Connections {
        target: composerMoreMenu.composerBox
        ignoreUnknownSignals: true
        function onYChanged(): void { composerMoreMenu.repositionIfOpen(); }
        function onHeightChanged(): void { composerMoreMenu.repositionIfOpen(); }
    }
    Connections {
        target: ZaloClient
        function onUserInputReceived(): void {
            if (composerMoreMenu.opened) composerMoreMenu.close();
        }
    }
    Repeater {
        model: ComposerToolModel {
            id: tools
            english: I18n.currentLanguage === "en"
            formatting: composerMoreMenu.isFormattingActive
            onToolRequested: function(toolId: string): void { composerMoreMenu.toolRequested(toolId); }
        }
        ZMenuRow {
            id: toolRow
            required property string toolId
            required property string glyph
            required property string title
            required property bool shown
            required property bool usable
            objectName: toolRow.toolId === "Note" ? "composerMoreCreateNote" : "composerMore" + toolRow.toolId + "Row"
            visible: toolRow.shown
            enabled: toolRow.usable
            icon: toolRow.glyph
            label: toolRow.title
            onTriggered: tools.run(toolRow.toolId)
        }
    }
}
