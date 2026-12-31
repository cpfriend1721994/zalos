pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopup {
    id: root
    property string title: ""
    property string message: ""
    property string okText: I18n.t("Đồng ý", "OK")
    property string cancelText: I18n.t("Hủy", "Cancel")
    property bool danger: false
    property bool okEnabled: true
    property bool showCancel: true
    property real maxWidth: 360
    default property alias content: body.data
    signal accepted()
    signal rejected()

    function accept(): void {
        root.close();
        root.accepted();
    }
    function reject(): void {
        root.close();
        root.rejected();
    }

    parent: ZOverlay.overlay
    x: ZOverlay.overlay ? Math.round((ZOverlay.overlay.width - root.width) / 2) : 0
    y: ZOverlay.overlay ? Math.round((ZOverlay.overlay.height - root.height) / 2) : 0
    modal: true
    focus: true
    width: (ZOverlay.overlay && ZOverlay.overlay.width > Theme.dp(24))
           ? Math.min(ZOverlay.overlay.width - Theme.dp(24), Math.max(Theme.dp(240), Theme.dp(root.maxWidth)))
           : Theme.dp(root.maxWidth)
    padding: Theme.spacingLarge
    closePolicy: ZPopupBase.CloseOnEscape | ZPopupBase.CloseOnPressOutside

    background: ZSurface {
        border.color: ThemeManager.popupBorderColor
        radius: Theme.dp(12)
    }

    contentItem: ColumnLayout {
        spacing: Theme.spacingMedium
        focus: true
        Keys.onReturnPressed: function(event: KeyEvent) {
            if (!root.okEnabled || (root.danger && (event.modifiers & Qt.ControlModifier) === 0)) return;
            event.accepted = true;
            root.accept();
        }
        Keys.onEnterPressed: function(event: KeyEvent) {
            if (!root.okEnabled || (root.danger && (event.modifiers & Qt.ControlModifier) === 0)) return;
            event.accepted = true;
            root.accept();
        }

        ZTitle {
            Layout.fillWidth: true
            visible: root.title !== ""
            text: root.title
            wrapMode: Text.Wrap
        }

        ColumnLayout {
            id: body
            Layout.fillWidth: true
            spacing: Theme.dp(10)

            ZText {
                Layout.fillWidth: true
                visible: root.message !== ""
                wrapMode: Text.Wrap
                text: root.message
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.spacingTiny
            spacing: Theme.dp(10)
            Item { Layout.fillWidth: true }
            ZButton {
                visible: root.showCancel
                variant: "secondary"
                text: root.cancelText
                onClicked: root.reject()
            }
            ZButton {
                variant: root.danger ? "danger" : "primary"
                text: root.okText
                enabled: root.okEnabled
                onClicked: root.accept()
            }
        }
    }
}
