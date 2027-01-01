pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: bar
    objectName: "conversationSelectionBar"

    required property bool selectionMode
    required property int count
    required property int limit
    signal actionsRequested(Item anchor)
    signal cancelRequested()

    visible: bar.selectionMode
    implicitHeight: Theme.dp44
    radius: Theme.dp8
    color: Theme.zaloBlueLight

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.dp12
        anchors.rightMargin: Theme.dp6
        spacing: Theme.dp6

        ZText {
            id: countLabel
            objectName: "conversationSelectionCount"
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.maximumWidth: countLabel.implicitWidth
            elide: Text.ElideRight
            text: I18n.t("Đã chọn %1/%2", "Selected %1/%2").arg(bar.count).arg(bar.limit)
            font.weight: Font.DemiBold
            color: Theme.zaloBlueTonalText
        }

        ZButton {
            objectName: "conversationSelectionCancel"
            variant: "tonal"
            implicitHeight: Theme.dp30
            text: I18n.t("Hủy", "Cancel")
            onClicked: bar.cancelRequested()
        }

        Item {
            Layout.fillWidth: true
        }

        ZButton {
            id: selectionActionsButton
            objectName: "conversationSelectionActions"
            variant: "primary"
            implicitHeight: Theme.dp30
            enabled: bar.count > 0
            text: I18n.t("Thao tác", "Actions")
            onClicked: bar.actionsRequested(selectionActionsButton)
        }
    }
}
