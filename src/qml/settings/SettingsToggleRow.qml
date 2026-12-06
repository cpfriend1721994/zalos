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
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: Theme.dp(16)
        anchors.rightMargin: Theme.dp(12)
        spacing: Theme.dp(12)

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(2)

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                text: toggleRow.title
                font.family: Theme.fontFamily
                font.weight: (toggleRow.subtitle.length > 0) ? Font.DemiBold : Font.Normal
                font.pixelSize: Theme.fontBody
                color: ThemeManager.textColor
                wrapMode: toggleRow.singleLine ? Text.NoWrap : Text.WordWrap
                elide: toggleRow.singleLine ? Text.ElideRight : Text.ElideNone
            }

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                visible: toggleRow.subtitle.length > 0
                text: toggleRow.subtitle
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
                color: ThemeManager.secondaryTextColor
                wrapMode: Text.WordWrap
            }
        }

        ZSwitch {
            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
            Layout.leftMargin: 12
            checked: toggleRow.checked
            onToggled: function(value) { toggleRow.toggled(value); }
        }
    }
}
