pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: toggleRow
    property string title: ""
    property string subtitle: ""
    property bool checked: false
    property bool singleLine: false
    property bool grouped: false
    signal toggled(bool value)

    Layout.fillWidth: true
    implicitHeight: toggleRow.grouped ? Math.max(Theme.dp(42), toggleLayout.implicitHeight + Theme.dp(16))
                                      : Math.max(Theme.dp(48), toggleLayout.implicitHeight + Theme.dp(20))
    radius: toggleRow.grouped ? 0 : Theme.radiusMedium
    color: toggleRow.grouped ? ThemeManager.hoverClearColor : ThemeManager.cardBackgroundColor

    Rectangle {
        antialiasing: true
        visible: toggleRow.grouped && toggleRow.y > 0
        x: Theme.dp(16)
        width: Math.max(0, toggleRow.width - Theme.dp(28))
        height: 1
        color: ThemeManager.dividerColor
    }

    RowLayout {
        id: toggleLayout
        anchors.left: toggleRow.left
        anchors.right: toggleRow.right
        anchors.verticalCenter: toggleRow.verticalCenter
        anchors.leftMargin: Theme.dp(16)
        anchors.rightMargin: Theme.dp(12)
        spacing: Theme.dp(12)

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(2)

            ZText {
                Layout.fillWidth: true
                text: toggleRow.title
                font.weight: toggleRow.subtitle.length > 0 && !toggleRow.grouped ? Font.DemiBold : Font.Normal
                wrapMode: toggleRow.singleLine ? Text.NoWrap : Text.WordWrap
                elide: toggleRow.singleLine ? Text.ElideRight : Text.ElideNone
            }

            ZText {
                Layout.fillWidth: true
                visible: toggleRow.subtitle.length > 0
                text: toggleRow.subtitle
                font.pixelSize: Theme.fontCaption
                color: ThemeManager.secondaryTextColor
                wrapMode: Text.WordWrap
            }
        }

        ZSwitch {
            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
            Layout.leftMargin: 12
            checked: toggleRow.checked
            onToggled: function(value: bool): void { toggleRow.toggled(value); }
        }
    }
}
