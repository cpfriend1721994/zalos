pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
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

    implicitHeight: Math.max(Theme.dp(reminderRow.minimumHeight), rowContent.implicitHeight + Theme.dp(reminderRow.contentPadding))
    radius: Theme.dp(6)
    color: rowHover.hovered ? ThemeManager.hoverColor : ThemeManager.hoverClearColor

    HoverHandler { id: rowHover }

    MouseArea {
        anchors.fill: reminderRow
        cursorShape: Qt.PointingHandCursor
        onClicked: ZaloClient.reminderBoard.openDetail(reminderRow.reminderId)
    }

    RowLayout {
        id: rowContent
        anchors.fill: reminderRow
        anchors.leftMargin: Theme.dp(4)
        anchors.rightMargin: Theme.dp(4)
        spacing: Theme.dp(8)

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
            ZText {
                Layout.fillWidth: true
                visible: reminderRow.dueText !== ""
                text: reminderRow.dueText
                font.pixelSize: Theme.fontCaption
                color: ThemeManager.secondaryTextColor
            }
        }
        ZIconButton {
            id: removeButton
            Layout.preferredWidth: Theme.dp(26)
            Layout.preferredHeight: Theme.dp(26)
            opacity: rowHover.hovered || removeButton.activeFocus || InputActivity.touchActive ? 1 : 0
            iconName: "trash"
            iconSize: 14
            iconColor: Theme.badgeRed
            pressTint: false
            pressedScale: 1.0
            onClicked: reminderRow.removeRequested()
        }
    }

    ZLazyTip {
        host: reminderRow
        shown: reminderRow.showTip && rowHover.hovered && reminderRow.reminderTitle !== ""
        openDelay: 400
        text: reminderRow.reminderTitle + "\n" + reminderRow.dueText
    }
}
