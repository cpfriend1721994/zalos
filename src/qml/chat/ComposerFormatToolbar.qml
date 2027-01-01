pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: rtfToolbar
    objectName: "formatToolbar"
    required property bool active
    required property string undoShortcut
    required property string redoShortcut
    signal actionTriggered(string st, Item anchor)
    signal closeRequested()
    Layout.preferredHeight: rtfToolbar.active ? Theme.dp34 : 0
    visible: rtfToolbar.active || Layout.preferredHeight > 0
    clip: true
    color: ThemeManager.cardBackgroundColor

    Behavior on Layout.preferredHeight {
        NumberAnimation { duration: 160 * Theme.motion; easing.type: Easing.OutCubic }
    }

    Loader {
        anchors.fill: rtfToolbar
        anchors.leftMargin: Theme.dp10
        anchors.rightMargin: Theme.dp10
        active: rtfToolbar.active || rtfToolbar.Layout.preferredHeight > 0
        sourceComponent: RowLayout {
            spacing: Theme.dp4

            FormatStateView {
                id: fmtView
                source: ZaloClient.composer.active
            }

            Repeater {
                model: PageList { name: "formatTools" }
                delegate: ZIconButton {
                    id: fmtButton
                    required property string key
                    required property string glyph
                    required property string label
                    readonly property string fmtColor: fmtView.color
                    readonly property bool on: fmtView.revision >= 0 && fmtView.isOn(fmtButton.key)
                    readonly property string keys: fmtButton.key === "undo" ? rtfToolbar.undoShortcut
                                                   : fmtButton.key === "redo" ? rtfToolbar.redoShortcut : ""
                    Layout.preferredWidth: Theme.dp26
                    Layout.preferredHeight: Theme.dp26
                    radius: Theme.dp4
                    color: fmtButton.on || fmtButton.pressed ? ThemeManager.selectedColor
                           : fmtButton.hovered ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    iconName: fmtButton.glyph
                    iconSize: 16
                    iconColor: fmtButton.key === "color" && fmtButton.fmtColor.length > 2
                               ? "#" + TextUtils.substring(fmtButton.fmtColor, 2, fmtButton.fmtColor.length)
                               : (fmtButton.on ? ThemeManager.textColor : ThemeManager.secondaryTextColor)
                    pressedScale: 1.0
                    activeFocusOnTab: false
                    tooltipDelay: 300
                    tooltip: fmtButton.keys !== "" ? fmtButton.label + " (" + fmtButton.keys + ")" : fmtButton.label
                    onClicked: rtfToolbar.actionTriggered(fmtButton.key, fmtButton)
                }
            }

            Item { Layout.fillWidth: true }

            ZIconButton {
                objectName: "formatToolbarClose"
                iconName: "close"
                iconSize: 14
                width: Theme.dp24
                height: Theme.dp24
                tooltip: I18n.t("Tắt định dạng tin nhắn", "Hide message formatting")
                onClicked: rtfToolbar.closeRequested()
            }
        }
    }
}
