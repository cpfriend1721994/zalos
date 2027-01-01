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
    readonly property bool anySelected: selectionBar.selectedCount > 0

    component BarButton: ZIconButton {
        id: barButton
        implicitWidth: Theme.dp30
        implicitHeight: Theme.dp30
        enabled: selectionBar.anySelected
        opacity: barButton.enabled ? 1.0 : 0.45
        iconColor: Theme.zaloBlueTonalText
    }

    implicitHeight: Theme.dp44
    radius: Theme.dp8
    color: Theme.zaloBlueLight
    RowLayout {
        anchors.fill: selectionBar
        anchors.leftMargin: Theme.dp12
        anchors.rightMargin: Theme.dp6
        spacing: Theme.dp4
        ZText {
            id: countLabel
            objectName: "messageSelectionCount"
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.maximumWidth: countLabel.implicitWidth
            text: I18n.t("Đã chọn %1/%2", "Selected %1/%2").arg(selectionBar.selectedCount).arg(selectionBar.limit)
            elide: Text.ElideRight
            font.weight: Font.DemiBold
            color: Theme.zaloBlueTonalText
        }
        ZButton {
            objectName: "selectionCancelButton"
            variant: "tonal"
            implicitHeight: Theme.dp30
            text: I18n.t("Hủy", "Cancel")
            onClicked: selectionBar.exitRequested()
        }
        Item {
            Layout.fillWidth: true
        }
        BarButton {
            objectName: "selectionCopyButton"
            iconName: "copy"
            tooltip: I18n.t("Sao chép", "Copy")
            onClicked: selectionBar.copyRequested()
        }
        BarButton {
            objectName: "selectionForwardButton"
            iconName: "forward"
            tooltip: I18n.t("Chuyển tiếp", "Forward")
            onClicked: selectionBar.forwardRequested()
        }
        BarButton {
            objectName: "selectionSaveButton"
            iconName: "download"
            tooltip: I18n.t("Lưu ảnh và tệp về máy", "Save pictures and files")
            onClicked: selectionBar.saveRequested()
        }
        BarButton {
            objectName: "selectionRecallButton"
            visible: selectionBar.offersRecall
            enabled: selectionBar.canRecall
            iconName: "undo"
            tooltip: I18n.t("Thu hồi", "Recall")
            onClicked: selectionBar.recallRequested()
        }
        BarButton {
            objectName: "selectionDeleteButton"
            iconName: "trash"
            tooltip: I18n.t("Xóa ở phía tôi", "Delete for me")
            onClicked: selectionBar.deleteRequested()
        }
    }
}
