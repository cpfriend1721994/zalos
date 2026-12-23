pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: navTab
    property bool compact: false
    spacing: 18

    component PreviewLabelDot: Item {
        id: pItem
        property string styleMode: "classic"
        property color dotColor: "#E5484D"
        property color darkDotColor: "#FF6F74"
        property string initials: "CV"
        property int badgeCount: 0
        property bool active: false
        readonly property color outlineColor: ThemeManager.railIsLight ? pItem.dotColor : pItem.darkDotColor

        width: Theme.dp(24)
        height: Theme.dp(24)

        Rectangle {
            visible: pItem.styleMode === "squircle" && pItem.active
            anchors.left: pItem.left
            anchors.leftMargin: -Theme.dp(5)
            anchors.verticalCenter: pItem.verticalCenter
            width: Theme.dp(3)
            height: Theme.dp(12)
            radius: width / 2
            color: ThemeManager.railForegroundColor
        }

        Rectangle {
            id: pDisc
            anchors.centerIn: parent
            width: Theme.dp(22)
            height: Theme.dp(22)
            radius: pItem.styleMode === "squircle" ? Theme.dp(6) : width / 2
            color: {
                if (pItem.styleMode === "outline")
                    return pItem.active ? ThemeManager.railSurfaceActiveTint : ThemeManager.railHoverClearColor;
                if (pItem.styleMode === "glass")
                    return pItem.active ? ThemeManager.railSurfaceActiveTint : ThemeManager.railSurfaceTint;
                if (pItem.styleMode === "squircle")
                    return pItem.active ? pItem.dotColor : ThemeManager.railSurfaceTint;
                return pItem.dotColor;
            }
            border.width: pItem.styleMode === "outline" ? Theme.dp(2) : (pItem.active ? 1.5 : 1)
            border.color: {
                if (pItem.styleMode === "outline")
                    return pItem.outlineColor;
                if (pItem.styleMode === "glass")
                    return pItem.active ? ThemeManager.railForegroundColor : ThemeManager.railSurfaceActiveTint;
                return pItem.active ? ThemeManager.railForegroundColor : "#40FFFFFF";
            }

            ZText {
                visible: ZaloClient.labelFolderBadge === "initials"
                anchors.centerIn: parent
                text: pItem.initials
                font.pixelSize: Theme.fontMicro
                font.weight: Font.DemiBold
                color: (pItem.styleMode === "classic" || (pItem.styleMode === "squircle" && pItem.active))
                       ? "#FFFFFF" : ThemeManager.railForegroundColor
            }

            ZIcon {
                visible: ZaloClient.labelFolderBadge !== "initials"
                anchors.centerIn: parent
                name: ZaloClient.labelFolderBadge === "folder" ? "folder" : "label"
                size: 11
                color: (pItem.styleMode === "classic" || (pItem.styleMode === "squircle" && pItem.active))
                       ? "#FFFFFF"
                       : (pItem.styleMode === "outline"
                          ? pItem.outlineColor
                          : ThemeManager.railForegroundColor)
            }
        }

        Rectangle {
            visible: pItem.styleMode === "glass"
            anchors.right: pDisc.right
            anchors.bottom: pDisc.bottom
            anchors.rightMargin: -1
            anchors.bottomMargin: -1
            width: Theme.dp(7)
            height: Theme.dp(7)
            radius: width / 2
            color: pItem.dotColor
            border.width: 1
            border.color: ThemeManager.railBackgroundColor
        }

        Rectangle {
            visible: ZaloClient.labelFolderShowCount && pItem.badgeCount > 0
            anchors.top: pDisc.top
            anchors.right: pDisc.right
            anchors.topMargin: -Theme.dp(2)
            anchors.rightMargin: -Theme.dp(3)
            width: Theme.dp(10)
            height: Theme.dp(10)
            radius: width / 2
            color: ThemeManager.surfaceColor
            border.width: 1
            border.color: ThemeManager.railBackgroundColor

            ZText {
                anchors.centerIn: parent
                text: "" + pItem.badgeCount
                font.pixelSize: Theme.dp(7)
                font.weight: Font.Bold
            }
        }
    }

    component LabelStyleTile: ColumnLayout {
        id: tile
        property string styleMode: "classic"
        property string label: ""
        readonly property bool selected: ZaloClient.labelFolderStyle === tile.styleMode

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
                spacing: Theme.dp(10)

                PreviewLabelDot { styleMode: tile.styleMode; dotColor: "#E5484D"; darkDotColor: "#FF6F74"; initials: "CV"; badgeCount: 3; active: true }
                PreviewLabelDot { styleMode: tile.styleMode; dotColor: "#2B974F"; darkDotColor: "#36BC63"; initials: "KH"; badgeCount: 2; active: false }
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
                onClicked: ZaloClient.labelFolderStyle = tile.styleMode
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            Layout.maximumWidth: tile.width
            spacing: Theme.dp(4)

            ZRadio {
                checked: tile.selected
                onClicked: ZaloClient.labelFolderStyle = tile.styleMode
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

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(8)

        SettingsToggleRow {
            objectName: "showBusinessButtonRow"
            Layout.fillWidth: true
            title: I18n.t("Công cụ zBusiness", "zBusiness tools")
            subtitle: I18n.t("Lối tắt danh mục sản phẩm và trả lời tự động.",
                             "Shortcut to product catalog and auto-reply.")
            checked: ZaloClient.showBusinessButton
            onToggled: function(value: bool): void { ZaloClient.showBusinessButton = value; }
        }

        SettingsToggleRow {
            objectName: "showKikiButtonRow"
            Layout.fillWidth: true
            title: I18n.t("Trợ lý Kiki", "Kiki assistant")
            subtitle: I18n.t("Hiện ở cuối thanh điều hướng khi Zalo bật Kiki cho tài khoản.",
                             "Shown at the bottom of the navigation bar when Zalo enables Kiki.")
            checked: ZaloClient.showKikiButton
            onToggled: function(value: bool): void { ZaloClient.showKikiButton = value; }
        }
    }

    Rectangle {
        antialiasing: true
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(4)

        SettingsSectionTitle { text: I18n.t("Thẻ phân loại", "Labels") }
        SettingsSectionHint {
            text: I18n.t("Ghim thẻ phân loại lên thanh điều hướng để lọc nhanh hội thoại.",
                         "Pin labels to the navigation bar to filter chats quickly.")
        }
    }

    SettingsToggleRow {
        objectName: "showLabelFoldersRow"
        Layout.fillWidth: true
        title: I18n.t("Hiển thị thẻ phân loại", "Show labels on navigation bar")
        checked: ZaloClient.showLabelFolders
        onToggled: function(value: bool): void { ZaloClient.showLabelFolders = value; }
    }

    SettingsToggleRow {
        objectName: "labelFolderCountRow"
        visible: ZaloClient.showLabelFolders
        Layout.fillWidth: true
        title: I18n.t("Hiện số hội thoại trên mỗi thẻ", "Show chat count on each label")
        checked: ZaloClient.labelFolderShowCount
        onToggled: function(value: bool): void { ZaloClient.labelFolderShowCount = value; }
    }

    Rectangle {
        visible: ZaloClient.showLabelFolders
        Layout.fillWidth: true
        implicitHeight: labelThemeCol.implicitHeight + Theme.dp(28)
        id: labelThemeCard
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor

        ColumnLayout {
            id: labelThemeCol
            anchors.left: labelThemeCard.left
            anchors.right: labelThemeCard.right
            anchors.verticalCenter: labelThemeCard.verticalCenter
            anchors.margins: Theme.dp(14)
            spacing: Theme.dp(12)

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(2)

                ZText {
                    Layout.fillWidth: true
                    text: I18n.t("Giao diện thẻ phân loại", "Label style")
                    font.weight: Font.DemiBold
                }

                SettingsSectionHint {
                    text: I18n.t("Tự cân chỉnh tương phản theo giao diện hiện tại.",
                                 "Adapts contrast automatically to the current theme.")
                }
            }

            GridLayout {
                Layout.fillWidth: true
                columns: navTab.compact ? 2 : 4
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

            ZText {
                Layout.fillWidth: true
                Layout.topMargin: Theme.dp(2)
                text: I18n.t("Hiển thị bên trong thẻ", "Inside each label")
                font.weight: Font.DemiBold
                font.pixelSize: Theme.fontSmall
            }

            GridLayout {
                Layout.fillWidth: true
                columns: navTab.compact ? 1 : 3
                columnSpacing: Theme.dp(6)
                rowSpacing: Theme.dp(6)

                SettingsSegmentedOption {
                    objectName: "folderBadgeInitialsOption"
                    label: I18n.t("Chữ viết tắt", "Initials")
                    selected: ZaloClient.labelFolderBadge === "initials"
                    onChosen: ZaloClient.labelFolderBadge = "initials"
                }

                SettingsSegmentedOption {
                    objectName: "folderBadgeTagOption"
                    label: I18n.t("Biểu tượng thẻ", "Tag icon")
                    selected: ZaloClient.labelFolderBadge === "tag"
                    onChosen: ZaloClient.labelFolderBadge = "tag"
                }

                SettingsSegmentedOption {
                    objectName: "folderBadgeFolderOption"
                    label: I18n.t("Biểu tượng ngăn", "Category icon")
                    selected: ZaloClient.labelFolderBadge === "folder"
                    onChosen: ZaloClient.labelFolderBadge = "folder"
                }
            }
        }
    }
}
