pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: selectionBar
    objectName: "selectionBar"
    required property int selectedCount
    required property int limit
    required property bool offersRecall
    required property bool canRecall
    signal exitRequested()
    signal copyRequested()
    signal forwardRequested()
    signal saveRequested()
    signal recallRequested()
    signal deleteRequested()
    implicitHeight: Theme.dp44
    radius: Theme.dp8
    color: Theme.zaloBlueLight
    RowLayout {
        anchors.fill: selectionBar
        anchors.leftMargin: Theme.dp12
        anchors.rightMargin: Theme.dp6
        spacing: Theme.dp4
        ZText {
            objectName: "messageSelectionCount"
            Layout.fillWidth: true
            text: selectionBar.selectedCount > 0
                  ? I18n.t("Đã chọn %1/%2", "Selected %1/%2").arg(selectionBar.selectedCount).arg(selectionBar.limit)
                  : I18n.t("Bấm vào tin nhắn để chọn", "Click messages to select")
            elide: Text.ElideRight
            font.weight: Font.DemiBold
            color: Theme.zaloBlueTonalText
        }
        ZIconButton {
            objectName: "selectionCopyButton"
            implicitWidth: Theme.dp30
            implicitHeight: Theme.dp30
            enabled: selectionBar.selectedCount > 0
            opacity: selectionBar.selectedCount > 0 ? 1.0 : 0.45
            iconName: "copy"
            iconColor: Theme.zaloBlueTonalText
            tooltip: I18n.t("Sao chép", "Copy")
            onClicked: selectionBar.copyRequested()
        }
        ZIconButton {
            objectName: "selectionForwardButton"
            implicitWidth: Theme.dp30
            implicitHeight: Theme.dp30
            enabled: selectionBar.selectedCount > 0
            opacity: selectionBar.selectedCount > 0 ? 1.0 : 0.45
            iconName: "forward"
            iconColor: Theme.zaloBlueTonalText
            tooltip: I18n.t("Chuyển tiếp", "Forward")
            onClicked: selectionBar.forwardRequested()
        }
        ZIconButton {
            objectName: "selectionSaveButton"
            implicitWidth: Theme.dp30
            implicitHeight: Theme.dp30
            enabled: selectionBar.selectedCount > 0
            opacity: selectionBar.selectedCount > 0 ? 1.0 : 0.45
            iconName: "download"
            iconColor: Theme.zaloBlueTonalText
            tooltip: I18n.t("Lưu ảnh và tệp về máy", "Save pictures and files")
            onClicked: selectionBar.saveRequested()
        }
        ZIconButton {
            objectName: "selectionRecallButton"
            implicitWidth: Theme.dp30
            implicitHeight: Theme.dp30
            visible: selectionBar.offersRecall
            enabled: selectionBar.canRecall
            opacity: selectionBar.canRecall ? 1.0 : 0.45
            iconName: "undo"
            iconColor: Theme.zaloBlueTonalText
            tooltip: I18n.t("Thu hồi", "Recall")
            onClicked: selectionBar.recallRequested()
        }
        ZIconButton {
            objectName: "selectionDeleteButton"
            implicitWidth: Theme.dp30
            implicitHeight: Theme.dp30
            enabled: selectionBar.selectedCount > 0
            opacity: selectionBar.selectedCount > 0 ? 1.0 : 0.45
            iconName: "trash"
            iconColor: Theme.zaloBlueTonalText
            tooltip: I18n.t("Xóa ở phía tôi", "Delete for me")
            onClicked: selectionBar.deleteRequested()
        }
        ZButton {
            objectName: "selectionCancelButton"
            variant: "tonal"
            implicitHeight: Theme.dp30
            text: I18n.t("Hủy", "Cancel")
            onClicked: selectionBar.exitRequested()
        }
    }
}
