pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: navTab
    property bool compact: false
    spacing: Theme.dp(8)

    component PreviewLabel: LabelFolderItem {
        enabled: false
        size: 22
        badge: ZaloClient.settings.labelFolderBadge
    }

    component LabelStyleTile: ColumnLayout {
        id: tile
        property string styleMode: "classic"
        property string label: ""
        readonly property bool selected: ZaloClient.settings.labelFolderStyle === tile.styleMode

        Layout.fillWidth: true
        spacing: Theme.dp(6)

        Rectangle {
            id: tileBox
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(50)
            radius: Theme.radiusMedium
            color: ThemeManager.railBackgroundColor
            clip: true

            Row {
                anchors.centerIn: parent
                spacing: Theme.dp(12)

                PreviewLabel { style: tile.styleMode; dotColor: "#E5484D"; initials: "CV"; count: ZaloClient.settings.labelFolderShowCount ? 3 : 0; active: true }
                PreviewLabel { style: tile.styleMode; dotColor: "#2B974F"; initials: "KH"; count: ZaloClient.settings.labelFolderShowCount ? 2 : 0 }
            }

            Rectangle {
                anchors.fill: parent
                radius: tileBox.radius
                color: "transparent"
                border.color: tile.selected ? Theme.zaloBlue : ThemeManager.borderColor
                border.width: tile.selected ? 2 : 1
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: ZaloClient.settings.labelFolderStyle = tile.styleMode
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            Layout.maximumWidth: tile.width
            spacing: Theme.dp(4)

            ZRadio {
                checked: tile.selected
                onClicked: ZaloClient.settings.labelFolderStyle = tile.styleMode
            }

            ZText {
                Layout.fillWidth: true
                text: tile.label
                font.pixelSize: Theme.fontSmall
                font.weight: tile.selected ? Font.DemiBold : Font.Normal
                wrapMode: Text.WordWrap
            }
        }
    }

    SettingsSectionTitle { text: I18n.t("Tiện ích trên thanh điều hướng", "Navigation shortcuts") }

    SettingsGroupCard {
        objectName: "navigationShortcutsGroup"

        SettingToggle { setting: "showBusinessButtonRow" }
        SettingToggle { setting: "showKikiButtonRow" }

        SettingToggle { setting: "showLabelFoldersRow" }
    }

    SettingsSectionTitle {
        Layout.topMargin: Theme.dp(12)
        visible: ZaloClient.settings.showLabelFolders
        text: I18n.t("Giao diện thẻ phân loại", "Label style")
    }

    GridLayout {
        visible: ZaloClient.settings.showLabelFolders
        Layout.fillWidth: true
        columns: navTab.compact ? 2 : 4
        uniformCellWidths: true
        columnSpacing: Theme.dp(8)
        rowSpacing: Theme.dp(8)

        LabelStyleTile {
            objectName: "folderStyleClassicOption"
            styleMode: "classic"
            label: I18n.t("Cổ điển", "Classic")
        }

        LabelStyleTile {
            objectName: "folderStyleSquircleOption"
            styleMode: "squircle"
            label: I18n.t("Bo góc", "Squircle")
        }

        LabelStyleTile {
            objectName: "folderStyleOutlineOption"
            styleMode: "outline"
            label: I18n.t("Viền màu", "Ring")
        }

        LabelStyleTile {
            objectName: "folderStyleGlassOption"
            styleMode: "glass"
            label: I18n.t("Kính mờ", "Frosted")
        }
    }

    SettingsGroupCard {
        objectName: "labelFolderGroup"
        Layout.topMargin: Theme.dp(4)
        visible: ZaloClient.settings.showLabelFolders

        SettingToggle { setting: "labelFolderCountRow" }
        SettingChoice { setting: "labelFolderBadgeRow" }
    }
}
