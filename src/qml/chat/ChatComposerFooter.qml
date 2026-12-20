pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: composerFooter
    required property bool composerCompact
    required property real hostWidth
    required property bool inputEngaged
    required property bool hasDraft
    signal sendRequested()
    Layout.fillWidth: true
    visible: !composerFooter.composerCompact
    Layout.preferredHeight: Theme.dp(32)
    color: "transparent"

    RowLayout {
        anchors.fill: composerFooter
        anchors.leftMargin: Theme.dp(12)
        anchors.rightMargin: Theme.dp(12)
        spacing: Theme.dp(8)

        ZText {
            Layout.fillWidth: true
            text: ZaloClient.composerSendHint
            elide: Text.ElideRight
            font.pixelSize: Theme.fontCaption
            color: ThemeManager.secondaryTextColor
            visible: composerFooter.hostWidth >= Theme.dp(420) && composerFooter.inputEngaged
        }

        Item { Layout.fillWidth: true }

        ComposerSendButtons {
            hasDraft: composerFooter.hasDraft
            onSendRequested: composerFooter.sendRequested()
        }
    }
}
