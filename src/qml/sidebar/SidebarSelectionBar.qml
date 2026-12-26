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
    implicitHeight: Theme.dp(44)
    radius: Theme.dp(8)
    color: Theme.zaloBlueLight

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.dp(12)
        anchors.rightMargin: Theme.dp(6)
        spacing: Theme.dp(6)

        ZText {
            objectName: "conversationSelectionCount"
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: bar.count > 0
                  ? I18n.t("Đã chọn %1/%2", "Selected %1/%2").arg(bar.count).arg(bar.limit)
                  : I18n.t("Bấm vào hội thoại để chọn", "Click conversations to select")
            font.weight: Font.DemiBold
            color: Theme.zaloBlueTonalText
        }

        ZButton {
            id: selectionActionsButton
            objectName: "conversationSelectionActions"
            variant: "primary"
            implicitHeight: Theme.dp(30)
            enabled: bar.count > 0
            text: I18n.t("Thao tác", "Actions")
            onClicked: bar.actionsRequested(selectionActionsButton)
        }

        ZButton {
            objectName: "conversationSelectionCancel"
            variant: "tonal"
            implicitHeight: Theme.dp(30)
            text: I18n.t("Hủy", "Cancel")
            onClicked: bar.cancelRequested()
        }
    }
}
