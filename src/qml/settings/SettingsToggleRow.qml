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
    signal toggled(bool value)

    Layout.fillWidth: true
    implicitHeight: Math.max(Theme.dp(48), toggleLayout.implicitHeight + Theme.dp(20))
    radius: Theme.radiusMedium
    color: ThemeManager.cardBackgroundColor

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
                font.weight: (toggleRow.subtitle.length > 0) ? Font.DemiBold : Font.Normal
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
