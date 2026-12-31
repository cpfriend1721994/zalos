pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZTile {
    id: reminderRow
    property string reminderId: ""
    property string reminderTitle: ""
    property real reminderTime: 0
    property int titleLines: 2
    property int minimumHeight: 42
    property int contentPadding: 8
    property bool showTip: false
    readonly property string dueText: TextUtils.dueLabel(reminderRow.reminderTime, I18n.currentLanguage === "en")
    signal removeRequested()

    readonly property real wantedHeight: Math.max(Theme.dp(reminderRow.minimumHeight), rowContent.implicitHeight + Theme.dp(reminderRow.contentPadding))
    Layout.preferredHeight: reminderRow.wantedHeight
    radius: Theme.dp6
    tooltip: reminderRow.showTip && reminderRow.reminderTitle !== "" ? reminderRow.reminderTitle + "\n" + reminderRow.dueText : ""
    tooltipDelay: 400
    onClicked: ZaloClient.reminderBoard.openDetail(reminderRow.reminderId)

    RowLayout {
        id: rowContent
        anchors.fill: reminderRow
        anchors.leftMargin: Theme.dp4
        anchors.rightMargin: Theme.dp4
        spacing: Theme.dp8

        ZIcon {
            name: "reminder"
            size: 16
            color: ThemeManager.iconColor
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            ZRichText {
                Layout.fillWidth: true
                source: reminderRow.reminderTitle
                wrapMode: Text.WordWrap
                maximumLineCount: reminderRow.titleLines
            }
            ZCaption {
                Layout.fillWidth: true
                visible: reminderRow.dueText !== ""
                text: reminderRow.dueText
            }
        }
        ZIconButton {
            id: removeButton
            Layout.preferredWidth: Theme.dp26
            Layout.preferredHeight: Theme.dp26
            opacity: reminderRow.hovered || removeButton.activeFocus || InputActivity.touchActive ? 1 : 0
            iconName: "trash"
            iconSize: 14
            iconColor: Theme.badgeRed
            pressTint: false
            pressedScale: 1.0
            onClicked: reminderRow.removeRequested()
        }
    }

}
