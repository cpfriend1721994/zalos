pragma ComponentBehavior: Bound
import QtQuick
import Zalos

TabStrip {
    id: tabs
    required property string currentTab
    required property int chatCount
    required property int peopleCount
    required property int messageCount
    signal tabSelected(string tab)
    spacing: Theme.dp(6)

    component SearchTab: Rectangle {
        id: stab
        property string tabKey: ""
        property string title: ""
        readonly property bool selected: tabs.currentTab === stab.tabKey
        required property int hits
        objectName: "searchTab_" + stab.tabKey
        anchors.verticalCenter: tabs.row.verticalCenter
        height: Theme.dp(28)
        width: stabRow.implicitWidth + Theme.dp(18)
        radius: Theme.radiusRound
        color: stab.selected ? Theme.zaloBlueLight : (stabMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor)
        border.width: stab.selected ? 1 : 0
        border.color: stab.selected ? Theme.zaloBlue : ThemeManager.borderColor

        Row {
            id: stabRow
            anchors.centerIn: parent
            spacing: Theme.dp(5)

            ZText {
                anchors.verticalCenter: stabRow.verticalCenter
                text: stab.title
                font.weight: stab.selected ? Font.DemiBold : Font.Normal
                font.pixelSize: Theme.fontSmall
                color: stab.selected ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
            }

            Rectangle {
                visible: stab.hits > 0
                anchors.verticalCenter: stabRow.verticalCenter
                width: Math.max(Theme.dp(18), stabHitText.implicitWidth + Theme.dp(8))
                height: Theme.dp(16)
                radius: Theme.radiusRound
                color: stab.selected ? Theme.zaloBlue : ThemeManager.controlFillColor

                ZText {
                    id: stabHitText
                    anchors.centerIn: parent
                    text: TextUtils.numberText(stab.hits)
                    font.pixelSize: Theme.fontMicro
                    font.weight: Font.DemiBold
                    color: stab.selected ? Theme.textOnColor : ThemeManager.secondaryTextColor
                }
            }
        }

        MouseArea {
            id: stabMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: tabs.tabSelected(stab.tabKey)
        }
    }

    SearchTab {
        tabKey: "chats"
        title: I18n.t("Trò chuyện", "Chats")
        hits: tabs.chatCount
    }

    SearchTab {
        tabKey: "people"
        title: I18n.t("Liên hệ & nhóm", "Contacts & groups")
        hits: tabs.peopleCount
    }

    SearchTab {
        tabKey: "messages"
        title: I18n.t("Tin nhắn", "Messages")
        hits: tabs.messageCount
    }
}
