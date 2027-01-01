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
        ZPill {
            implicitHeight: 20
            sidePadding: 6
            color: urgencyChip.urgency === 2 ? Theme.badgeRed : Theme.warningColor
            textColor: urgencyChip.urgency === 2 ? Theme.textOnColor : Theme.textOnWarning
            text: urgencyChip.urgency === 2 ? I18n.t("Tin nhắn Khẩn cấp", "Urgent message")
                                            : I18n.t("Tin nhắn Quan trọng", "Important message")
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
