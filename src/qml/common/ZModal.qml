pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: modal

    property string cardName: ""
    property real cardWidth: Theme.dp(480)
    property real cardHeight: body.implicitHeight + modal.contentMargins * 2
    property real cardRadius: Theme.dp(12)
    property real edgeMargin: Theme.dp(40)
    property string title: ""
    property real titleSize: Theme.fontTitle
    property string subtitle: ""
    property string titleBadge: ""
    property string headerIcon: ""
    property string headerBadge: ""
    property real headerBadgeSize: Theme.dp(36)
    property real headerHeight: -1
    property real headerLeftMargin: 0
    property real headerRightMargin: 0
    property bool showHeader: true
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
    readonly property real contentWidth: body.width
    default property alias contentData: body.data
    property alias headerLeading: leadingSlot.data
    property alias headerTrailing: trailingSlot.data
    property alias shade: scrim.shade

    signal closeRequested()

    anchors.fill: parent

    ZModalScrim {
        id: scrim
        onDismissed: modal.closeRequested()
    }

    ZSurface {
        id: card
        objectName: modal.cardName
        anchors.centerIn: modal
        width: Math.min(modal.width - Theme.dp(32), modal.cardWidth)
        height: Math.min(modal.height - modal.edgeMargin, modal.cardHeight)
        radius: modal.cardRadius

        MouseArea { anchors.fill: card }

        ColumnLayout {
            id: body
            anchors.fill: card
            anchors.margins: modal.contentMargins
            spacing: modal.contentSpacing

            RowLayout {
                id: headerRow
                visible: modal.showHeader
                Layout.fillWidth: true
                Layout.preferredHeight: modal.headerHeight
                Layout.leftMargin: modal.headerLeftMargin
                Layout.rightMargin: modal.headerRightMargin
                spacing: modal.subtitle !== "" ? Theme.dp(10) : 8

                RowLayout {
                    id: leadingSlot
                    visible: modal.leadingVisible
                    spacing: 8
                }

                ZIcon {
                    visible: modal.headerIcon !== ""
                    name: modal.headerIcon
                    size: 20
                    color: Theme.zaloBlue
                }

                ZIconBadge {
                    visible: modal.headerBadge !== ""
                    iconName: modal.headerBadge
                    size: modal.headerBadgeSize
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.maximumWidth: modal.titleBadge !== "" ? Math.ceil(titleText.implicitWidth) : card.width
                    spacing: 2

                    ZTitle {
                        id: titleText
                        Layout.fillWidth: true
                        text: modal.title
                        elide: Text.ElideRight
                        font.pixelSize: modal.titleSize
                    }

                    ZCaption {
                        visible: modal.subtitle !== ""
                        Layout.fillWidth: true
                        text: modal.subtitle
                        wrapMode: Text.WordWrap
                    }
                }

                ZPill {
                    id: badgePill
                    objectName: "modalTitleBadge"
                    visible: modal.titleBadge !== ""
                    text: modal.titleBadge
                    color: ThemeManager.inputFillColor
                    textColor: ThemeManager.secondaryTextColor
                }

                Item {
                    visible: badgePill.visible
                    Layout.fillWidth: true
                }

                RowLayout {
                    id: trailingSlot
                    visible: trailingSlot.children.length > 0
                    spacing: 8
                }

                ZIconButton {
                    Layout.alignment: modal.subtitle !== "" && modal.headerHeight < 0 ? Qt.AlignTop : Qt.AlignVCenter
                    Layout.preferredWidth: modal.closeLayoutSize
                    Layout.preferredHeight: modal.closeLayoutSize
                    width: modal.closeButtonSize
                    height: modal.closeButtonSize
                    iconName: "close"
                    iconSize: modal.closeIconSize
                    iconColor: modal.closeIconColor
                    tooltip: I18n.t("Đóng", "Close")
                    onClicked: modal.closeRequested()
                }
            }

            ZDivider {
                visible: modal.showHeader && modal.headerDivider
                color: modal.headerDividerColor
            }
        }
    }
}
