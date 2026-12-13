pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

ZPopup {
    id: root
    property string title: ""
    property bool titleCentered: false
    property real titlePixelSize: Theme.fontTitle
    property bool showClose: true
    property bool closeEnabled: true
    property real cornerRadius: Theme.radiusLarge
    property real contentSpacing: Theme.dp(14)
    default property alias content: body.data

    modal: true
    padding: Theme.dp(22)
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside

    background: Rectangle {
        color: ThemeManager.surfaceColor
        radius: root.cornerRadius
        border.color: ThemeManager.borderColor
        border.width: 1
    }

    contentItem: ColumnLayout {
        id: body
        spacing: root.contentSpacing

        RowLayout {
            Layout.fillWidth: true
            visible: root.title !== "" || root.showClose
            spacing: Theme.dp(8)

            Item {
                visible: root.titleCentered && root.showClose
                Layout.preferredWidth: Theme.dp(32)
                Layout.preferredHeight: Theme.dp(32)
            }

            Text {
                Layout.fillWidth: true
                visible: root.title !== ""
                textFormat: Text.PlainText
                text: root.title
                wrapMode: Text.Wrap
                horizontalAlignment: root.titleCentered ? Text.AlignHCenter : Text.AlignLeft
                font.family: Theme.fontFamily
                font.pixelSize: root.titlePixelSize
                font.weight: Font.DemiBold
                color: ThemeManager.textColor
            }

            ZIconButton {
                objectName: "dialogCloseButton"
                visible: root.showClose
                enabled: root.closeEnabled
                opacity: root.closeEnabled ? 1.0 : 0.4
                iconName: "close"
                iconSize: 18
                tooltip: I18n.t("Đóng", "Close")
                onClicked: root.close()
            }
        }
    }
}
