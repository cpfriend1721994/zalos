pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: card

    property string title: ""
    property string headerIcon: ""
    property bool showHeader: true
    property bool showClose: true
    property bool headerDivider: false
    property color headerDividerColor: ThemeManager.borderColor
    property real contentMargins: 20
    property real contentSpacing: 12
    property real closeButtonSize: Theme.dp(28)
    property real closeLayoutSize: -1
    property int closeIconSize: 16
    property color closeIconColor: ThemeManager.secondaryTextColor
    property bool leadingVisible: leadingSlot.children.length > 0
    readonly property real headerImplicitHeight: headerRow.implicitHeight
    readonly property real contentImplicitHeight: body.implicitHeight
    default property alias contentData: body.data
    property alias headerLeading: leadingSlot.data
    property alias headerTrailing: trailingSlot.data

    signal closeRequested()

    anchors.centerIn: parent
    radius: Theme.dp(12)
    color: ThemeManager.surfaceColor
    border.color: ThemeManager.borderColor
    border.width: 1

    MouseArea { anchors.fill: card }

    ColumnLayout {
        id: body
        anchors.fill: card
        anchors.margins: card.contentMargins
        spacing: card.contentSpacing

        RowLayout {
            id: headerRow
            visible: card.showHeader
            Layout.fillWidth: true
            spacing: 8

            RowLayout {
                id: leadingSlot
                visible: card.leadingVisible
                spacing: 8
            }

            ZIcon {
                visible: card.headerIcon !== ""
                name: card.headerIcon
                size: 20
                color: Theme.zaloBlue
            }

            ZText {
                Layout.fillWidth: true
                text: card.title
                font.pixelSize: Theme.fontTitle
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            RowLayout {
                id: trailingSlot
                visible: trailingSlot.children.length > 0
                spacing: 8
            }

            ZIconButton {
                visible: card.showClose
                Layout.preferredWidth: card.closeLayoutSize
                Layout.preferredHeight: card.closeLayoutSize
                width: card.closeButtonSize
                height: card.closeButtonSize
                iconName: "close"
                iconSize: card.closeIconSize
                iconColor: card.closeIconColor
                tooltip: I18n.t("Đóng", "Close")
                onClicked: card.closeRequested()
            }
        }

        Rectangle {
            visible: card.showHeader && card.headerDivider
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: card.headerDividerColor
        }
    }
}
