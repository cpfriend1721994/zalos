pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Loader {
    id: root

    property string iconName: ""
    property string title: ""
    property string subtitle: ""
    property string actionText: ""
    property bool busy: false

    signal actionTriggered()

    active: root.visible
    sourceComponent: ColumnLayout {
        spacing: Theme.spacingSmall

        ZIconBadge {
            objectName: "emptyStateIcon"
            Layout.alignment: Qt.AlignHCenter
            Layout.bottomMargin: Theme.spacingTiny
            visible: root.iconName !== "" && !root.busy
            size: Theme.dp(64)
            iconName: root.iconName
            iconSize: 28
        }

        ZBusyIndicator {
            Layout.alignment: Qt.AlignHCenter
            visible: root.busy
            running: visible && (root.Window.window ? (root.Window.window.visible && root.Window.window.visibility !== Window.Minimized) : true)
        }

        ZText {
            Layout.fillWidth: true
            visible: root.title !== ""
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: root.title
            font.pixelSize: Theme.fontBodyLarge
            font.weight: Font.DemiBold
        }

        ZNote {
            visible: root.subtitle !== ""
            horizontalAlignment: Text.AlignHCenter
            text: root.subtitle
        }

        ZButton {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 4
            visible: root.actionText !== ""
            variant: "tonal"
            text: root.actionText
            onClicked: root.actionTriggered()
        }
    }
}
