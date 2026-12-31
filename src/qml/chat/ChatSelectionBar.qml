pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: selectionBar
    objectName: "selectionBar"
    required property int selectedCount
    required property bool offersRecall
    required property bool canRecall
    signal exitRequested()
    signal copyRequested()
    signal forwardRequested()
    signal saveRequested()
    signal recallRequested()
    signal deleteRequested()
    color: ThemeManager.surfaceColor
    Rectangle { anchors.left: selectionBar.left; anchors.right: selectionBar.right; anchors.top: selectionBar.top; height: 1; color: ThemeManager.dividerColor }
    RowLayout {
        anchors.fill: selectionBar
        anchors.leftMargin: Theme.dp12
        anchors.rightMargin: Theme.dp12
        spacing: Theme.dp8
        ZIconButton {
            iconName: "close"
            iconSize: 16
            tooltip: I18n.t("Thoát chế độ chọn", "Exit selection")
            onClicked: selectionBar.exitRequested()
        }
        ZText {
            Layout.fillWidth: true
            text: I18n.t("Đã chọn %1", "%1 selected").arg(selectionBar.selectedCount)
            elide: Text.ElideRight
            font.pixelSize: Theme.fontBodyLarge
            font.weight: Font.DemiBold
        }
        ZIconButton {
            objectName: "selectionCopyButton"
            enabled: selectionBar.selectedCount > 0
            iconName: "copy"
            tooltip: I18n.t("Sao chép", "Copy")
            onClicked: selectionBar.copyRequested()
        }
        ZIconButton {
            objectName: "selectionForwardButton"
            enabled: selectionBar.selectedCount > 0
            iconName: "forward"
            tooltip: I18n.t("Chuyển tiếp", "Forward")
            onClicked: selectionBar.forwardRequested()
        }
        ZIconButton {
            objectName: "selectionSaveButton"
            enabled: selectionBar.selectedCount > 0
            iconName: "download"
            tooltip: I18n.t("Lưu ảnh và tệp về máy", "Save pictures and files")
            onClicked: selectionBar.saveRequested()
        }
        ZIconButton {
            objectName: "selectionRecallButton"
            visible: selectionBar.offersRecall
            enabled: selectionBar.canRecall
            iconName: "undo"
            tooltip: I18n.t("Thu hồi", "Recall")
            onClicked: selectionBar.recallRequested()
        }
        ZIconButton {
            objectName: "selectionDeleteButton"
            enabled: selectionBar.selectedCount > 0
            iconName: "trash"
            tooltip: I18n.t("Xóa ở phía tôi", "Delete for me")
            onClicked: selectionBar.deleteRequested()
        }
    }
}
