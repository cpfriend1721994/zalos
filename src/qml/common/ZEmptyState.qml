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

        Rectangle {
            objectName: "emptyStateIcon"
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Theme.dp(64)
            Layout.preferredHeight: Theme.dp(64)
            Layout.bottomMargin: Theme.spacingTiny
            radius: Theme.dp(32)
            visible: root.iconName !== "" && !root.busy
            color: Theme.zaloBlueLight

            ZIcon {
                anchors.centerIn: parent
                name: root.iconName
                size: 28
                color: Theme.zaloBlueTonalText
            }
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

        ZText {
            Layout.fillWidth: true
            visible: root.subtitle !== ""
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: root.subtitle
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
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
