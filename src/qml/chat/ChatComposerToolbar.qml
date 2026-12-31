pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: bar
    objectName: "composerToolbar"
    property bool overflow: false
    property bool formattingActive: false
    property bool moreMenuOpen: false
    signal toolRequested(string toolId)
    signal moreRequested(Item anchor)
    color: "transparent"

    component ComposerButton: ZIconButton {
        id: tool
        property bool active: false
        property int alert: 0
        width: Theme.dp(28)
        height: Theme.dp(28)
        radius: Theme.dp(4)
        color: "transparent"
        pressedScale: 0.94
        iconColor: tool.alert === 2 ? Theme.badgeRed
                 : tool.alert === 1 ? Theme.warningColor
                 : tool.active ? Theme.zaloBlue
                 : tool.pressed ? Theme.zaloBlueHover
                 : tool.hovered ? Theme.zaloBlue : ThemeManager.secondaryTextColor
    }

    ComposerToolModel {
        id: tools
        english: I18n.currentLanguage === "en"
        formatting: bar.formattingActive
        onToolRequested: function(toolId: string): void { bar.toolRequested(toolId); }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.dp(6)
        anchors.rightMargin: Theme.dp(12)
        spacing: Theme.dp(6)

        Repeater {
            model: tools
            ComposerButton {
                id: toolButton
                required property string toolId
                required property string glyph
                required property string tip
                required property bool shown
                required property bool pinned
                required property bool usable
                required property bool lit
                required property int urgency
                objectName: toolButton.toolId === "Urgency" ? "urgencyButton" : "composer" + toolButton.toolId + "Button"
                visible: toolButton.shown && (toolButton.pinned || !bar.overflow)
                opacity: toolButton.usable ? 1.0 : 0.45
                active: toolButton.lit
                alert: toolButton.urgency
                iconName: toolButton.glyph
                tooltip: toolButton.tip
                onClicked: tools.run(toolButton.toolId)
            }
        }

        ComposerButton {
            id: tbMore
            objectName: "composerMoreButton"
            visible: bar.overflow
            active: bar.moreMenuOpen
            iconName: "more_horiz"
            tooltip: I18n.t("Thêm công cụ", "More tools")
            onClicked: bar.moreRequested(tbMore)
        }

        Item { Layout.fillWidth: true }
    }
}
