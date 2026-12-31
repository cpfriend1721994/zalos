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
            grouped: true
            title: I18n.t("Công cụ zBusiness", "zBusiness tools")
            subtitle: I18n.t("Lối tắt danh mục sản phẩm và trả lời tự động",
                             "Shortcut to product catalog and auto-reply")
            checked: ZaloClient.settings.showBusinessButton
            onToggled: function(value: bool): void { ZaloClient.settings.showBusinessButton = value; }
        }

        SettingsToggleRow {
            objectName: "showKikiButtonRow"
            grouped: true
            title: I18n.t("Trợ lý Kiki", "Kiki assistant")
            subtitle: I18n.t("Nút mở trợ lý Kiki ở cuối thanh điều hướng",
                             "Button to open the Kiki assistant at the bottom of the navigation bar")
            checked: ZaloClient.settings.showKikiButton
            onToggled: function(value: bool): void { ZaloClient.settings.showKikiButton = value; }
        }

        SettingsToggleRow {
            objectName: "showLabelFoldersRow"
            grouped: true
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
            grouped: true
            title: I18n.t("Hiện số hội thoại trên mỗi thẻ", "Show chat count on each label")
            checked: ZaloClient.settings.labelFolderShowCount
            onToggled: function(value: bool): void { ZaloClient.settings.labelFolderShowCount = value; }
        }

        SettingsRow {
            id: insideRow
            objectName: "labelFolderBadgeRow"
            grouped: true
            title: I18n.t("Hiển thị bên trong thẻ", "Inside each label")
            readonly property real optionWidth: Math.min(Theme.dp(112), (insideRow.width - Theme.dp(38)) / 3)

            SettingsSegmentedBar {
                objectName: "labelFolderBadgeOptions"

                SettingsSegmentedOption {
                    objectName: "folderBadgeInitialsOption"
                    Layout.preferredWidth: insideRow.optionWidth
                    label: I18n.t("Chữ viết tắt", "Initials")
                    selected: ZaloClient.settings.labelFolderBadge === "initials"
                    onChosen: ZaloClient.settings.labelFolderBadge = "initials"
                }

                SettingsSegmentedOption {
                    objectName: "folderBadgeTagOption"
                    Layout.preferredWidth: insideRow.optionWidth
                    label: I18n.t("Biểu tượng thẻ", "Tag icon")
                    tip: label
                    icon: "label"
                    selected: ZaloClient.settings.labelFolderBadge === "tag"
                    onChosen: ZaloClient.settings.labelFolderBadge = "tag"
                }

                SettingsSegmentedOption {
                    objectName: "folderBadgeFolderOption"
                    Layout.preferredWidth: insideRow.optionWidth
                    label: I18n.t("Biểu tượng ngăn", "Category icon")
                    tip: label
                    icon: "folder"
                    selected: ZaloClient.settings.labelFolderBadge === "folder"
                    onChosen: ZaloClient.settings.labelFolderBadge = "folder"
                }
            }
        }
    }
}
