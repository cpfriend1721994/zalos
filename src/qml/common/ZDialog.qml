pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopup {
    id: root
    property string title: ""
    property string headerIcon: ""
    property bool headerDivider: false
    property bool titleCentered: false
    property real titlePixelSize: Theme.fontTitle
    property bool showClose: true
    property bool closeEnabled: true
    property real cornerRadius: Theme.radiusLarge
    property real contentSpacing: Theme.dp14
    default property alias content: body.data
    property alias headerTrailing: trailingSlot.data

    modal: true
    focus: true
    padding: Theme.dp22
    closePolicy: ZPopupBase.CloseOnEscape | ZPopupBase.CloseOnPressOutside

    background: ZSurface {
        border.color: ThemeManager.popupBorderColor
        radius: root.cornerRadius
    }

    contentItem: ColumnLayout {
        id: body
        spacing: root.contentSpacing

        RowLayout {
            Layout.fillWidth: true
            visible: root.title !== "" || root.showClose
            spacing: Theme.dp8

            Item {
                visible: root.titleCentered && root.showClose
                Layout.preferredWidth: Theme.dp32
                Layout.preferredHeight: Theme.dp32
            }

            ZIcon {
                visible: root.headerIcon !== ""
                name: root.headerIcon
                size: 20
                color: Theme.linkColor
            }

            ZText {
                Layout.fillWidth: true
                visible: root.title !== ""
                text: root.title
                wrapMode: Text.Wrap
                horizontalAlignment: root.titleCentered ? Text.AlignHCenter : Text.AlignLeft
                font.pixelSize: root.titlePixelSize
                font.weight: Font.DemiBold
            }

            RowLayout {
                id: trailingSlot
                visible: trailingSlot.children.length > 0
                spacing: Theme.dp4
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

        ZDivider {
            visible: root.headerDivider
            color: ThemeManager.dividerColor
        }
    }
}
