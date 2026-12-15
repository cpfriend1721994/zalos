pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: urgencyChip
    objectName: "urgencyChip"
    required property int urgency
    signal clearRequested()
    color: "transparent"
    RowLayout {
        anchors.fill: urgencyChip
        anchors.leftMargin: 14
        anchors.rightMargin: 12
        spacing: 6
        Rectangle {
            id: urgencyBadge
            implicitWidth: urgencyChipText.implicitWidth + 12
            implicitHeight: 20
            radius: 10
            color: urgencyChip.urgency === 2 ? Theme.badgeRed : Theme.warningColor
            ZText {
                id: urgencyChipText
                anchors.centerIn: urgencyBadge
                text: urgencyChip.urgency === 2 ? I18n.t("Tin nhắn Khẩn cấp", "Urgent message")
                                                : I18n.t("Tin nhắn Quan trọng", "Important message")
                font.pixelSize: Theme.fontCaption
                font.weight: Font.DemiBold
                color: urgencyChip.urgency === 2 ? Theme.textOnColor : Theme.textOnWarning
            }
        }
        ZIconButton {
            iconName: "close"
            iconSize: 12
            tooltip: I18n.t("Bỏ đánh dấu", "Remove mark")
            onClicked: urgencyChip.clearRequested()
        }
        Item { Layout.fillWidth: true }
    }
}
