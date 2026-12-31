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

        SettingsToggleRow {
            objectName: "showBusinessButtonRow"
            title: I18n.t("Công cụ zBusiness", "zBusiness tools")
            subtitle: I18n.t("Lối tắt danh mục sản phẩm và trả lời tự động",
                             "Shortcut to product catalog and auto-reply")
            checked: ZaloClient.settings.showBusinessButton
            onToggled: function(value: bool): void { ZaloClient.settings.showBusinessButton = value; }
        }

        SettingsToggleRow {
            objectName: "showKikiButtonRow"
            title: I18n.t("Trợ lý Kiki", "Kiki assistant")
            subtitle: I18n.t("Nút mở trợ lý Kiki ở cuối thanh điều hướng",
                             "Button to open the Kiki assistant at the bottom of the navigation bar")
            checked: ZaloClient.settings.showKikiButton
            onToggled: function(value: bool): void { ZaloClient.settings.showKikiButton = value; }
        }

        SettingsToggleRow {
            objectName: "showLabelFoldersRow"
            title: I18n.t("Thẻ phân loại", "Labels")
            subtitle: I18n.t("Ghim thẻ phân loại lên thanh điều hướng để lọc nhanh hội thoại",
                             "Pin labels to the navigation bar to filter chats quickly")
            checked: ZaloClient.settings.showLabelFolders
            onToggled: function(value: bool): void { ZaloClient.settings.showLabelFolders = value; }
        }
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

        SettingsToggleRow {
            objectName: "labelFolderCountRow"
            title: I18n.t("Hiện số hội thoại trên mỗi thẻ", "Show chat count on each label")
            checked: ZaloClient.settings.labelFolderShowCount
            onToggled: function(value: bool): void { ZaloClient.settings.labelFolderShowCount = value; }
        }

        SettingsRow {
            objectName: "labelFolderBadgeRow"
            title: I18n.t("Hiển thị bên trong thẻ", "Inside each label")
            SettingsSegmentedBar {
                objectName: "labelFolderBadgeOptions"
                maxOptionWidth: Theme.dp(112)
                value: ZaloClient.settings.labelFolderBadge
                onPicked: function(choice: string): void { ZaloClient.settings.labelFolderBadge = choice; }

                SettingsSegmentedOption {
                    objectName: "folderBadgeInitialsOption"
                    value: "initials"
                    label: I18n.t("Chữ viết tắt", "Initials")
                }

                SettingsSegmentedOption {
                    objectName: "folderBadgeTagOption"
                    value: "tag"
                    label: I18n.t("Biểu tượng thẻ", "Tag icon")
                    tip: label
                    icon: "label"
                }

                SettingsSegmentedOption {
                    objectName: "folderBadgeFolderOption"
                    value: "folder"
                    label: I18n.t("Biểu tượng ngăn", "Category icon")
                    tip: label
                    icon: "folder"
                }
            }
        }
    }
}
