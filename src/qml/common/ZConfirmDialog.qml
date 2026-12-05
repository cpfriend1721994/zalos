import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

ZPopup {
    id: root
    property string title: ""
    property string okText: I18n.t("Đồng ý", "OK")
    property string cancelText: I18n.t("Hủy", "Cancel")
    property bool danger: false
    property bool okEnabled: true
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

    parent: T.Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    width: (parent && parent.width > Theme.dp(24))
           ? Math.min(parent.width - Theme.dp(24), Math.max(Theme.dp(240), Theme.dp(root.maxWidth)))
           : Theme.dp(root.maxWidth)
    padding: Theme.spacingLarge
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside

    background: Rectangle {
        radius: Theme.dp(12)
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
    }

    contentItem: ColumnLayout {
        spacing: Theme.spacingMedium
        focus: true
        Keys.onReturnPressed: function(event) {
            if (!root.okEnabled || (root.danger && (event.modifiers & Qt.ControlModifier) === 0)) return;
            event.accepted = true;
            root.accept();
        }
        Keys.onEnterPressed: function(event) {
            if (!root.okEnabled || (root.danger && (event.modifiers & Qt.ControlModifier) === 0)) return;
            event.accepted = true;
            root.accept();
        }

        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            visible: root.title.length > 0
            text: root.title
            wrapMode: Text.Wrap
            color: ThemeManager.textColor
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontTitle
            font.weight: Font.DemiBold
        }

        ColumnLayout {
            id: body
            Layout.fillWidth: true
            spacing: Theme.dp(10)
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.spacingTiny
            spacing: Theme.dp(10)
            Item { Layout.fillWidth: true }
            ZButton {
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
