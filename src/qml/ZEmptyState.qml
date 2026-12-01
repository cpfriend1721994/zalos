import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: root

    property string iconName: ""
    property string title: ""
    property string subtitle: ""
    property string actionText: ""
    property bool busy: false

    signal actionTriggered()

    spacing: Theme.spacingSmall

    Rectangle {
        objectName: "emptyStateIcon"
        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: Theme.dp(64)
        Layout.preferredHeight: Theme.dp(64)
        Layout.bottomMargin: Theme.spacingTiny
        radius: Theme.dp(32)
        visible: root.iconName.length > 0 && !root.busy
        color: Theme.zaloBlueLight

        ZIcon {
            anchors.centerIn: parent
            name: root.iconName
            size: 28
            color: Theme.zaloBlueTonalText
        }
    }

    BusyIndicator {
        Layout.alignment: Qt.AlignHCenter
        visible: root.busy
        running: visible && (root.Window.window ? (root.Window.window.visible && root.Window.window.visibility !== Window.Minimized) : true)
    }

    Text {
        textFormat: Text.PlainText
        Layout.fillWidth: true
        visible: root.title.length > 0
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        text: root.title
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBodyLarge
        font.weight: Font.DemiBold
        color: ThemeManager.textColor
    }

    Text {
        textFormat: Text.PlainText
        Layout.fillWidth: true
        visible: root.subtitle.length > 0
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        text: root.subtitle
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSmall
        color: ThemeManager.secondaryTextColor
    }

    ZButton {
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: 4
        visible: root.actionText.length > 0
        variant: "tonal"
        text: root.actionText
        onClicked: root.actionTriggered()
    }
}
