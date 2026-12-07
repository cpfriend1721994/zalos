pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: navTab
    property bool compact: false
    spacing: 18

    component PreviewFolderItem: Item {
        id: pItem
        property string styleMode: "classic"
        property color dotColor: "#E5484D"
        property string initials: "CV"
        property int badgeCount: 0
        property bool active: false

        width: Theme.dp(24)
        height: Theme.dp(24)

        Rectangle {
            visible: pItem.styleMode === "squircle" && pItem.active
            anchors.left: parent.left
            anchors.leftMargin: -Theme.dp(6)
            anchors.verticalCenter: parent.verticalCenter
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
                    return pItem.active ? ThemeManager.railSurfaceActiveTint : "transparent";
                if (pItem.styleMode === "glass")
                    return pItem.active ? ThemeManager.railSurfaceActiveTint : ThemeManager.railSurfaceTint;
                if (pItem.styleMode === "squircle")
                    return pItem.active ? pItem.dotColor : ThemeManager.railSurfaceTint;
                return pItem.dotColor;
            }
            border.width: pItem.styleMode === "outline" ? Theme.dp(2) : (pItem.active ? 1.5 : 1)
            border.color: {
                if (pItem.styleMode === "outline")
                    return ThemeManager.railIsLight ? pItem.dotColor : Qt.lighter(pItem.dotColor, 1.25);
                if (pItem.styleMode === "glass")
                    return pItem.active ? ThemeManager.railForegroundColor : ThemeManager.railSurfaceActiveTint;
                return pItem.active ? ThemeManager.railForegroundColor : "#40FFFFFF";
            }

            Text {
                visible: ZaloClient.labelFolderBadge === "initials"
                anchors.centerIn: parent
                textFormat: Text.PlainText
                text: pItem.initials
                font.family: Theme.fontFamily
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
                          ? (ThemeManager.railIsLight ? pItem.dotColor : Qt.lighter(pItem.dotColor, 1.25))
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

            Text {
                anchors.centerIn: parent
                textFormat: Text.PlainText
                text: String(pItem.badgeCount)
                font.family: Theme.fontFamily
                font.pixelSize: Theme.dp(7)
                font.weight: Font.Bold
                color: ThemeManager.textColor
            }
        }
    }

    component FolderPreviewStrip: Item {
        id: strip
        property string styleMode: "classic"
        anchors.fill: parent

        Rectangle {
            id: miniRail
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.margins: Theme.dp(4)
            width: Theme.dp(38)
            radius: Theme.radiusSmall
            color: ThemeManager.railBackgroundColor

            Column {
                anchors.centerIn: parent
                spacing: Theme.dp(4)

                PreviewFolderItem { styleMode: strip.styleMode; dotColor: "#E5484D"; initials: "CV"; badgeCount: 3; active: true }
                PreviewFolderItem { styleMode: strip.styleMode; dotColor: "#2B974F"; initials: "KH"; badgeCount: 2; active: false }
                PreviewFolderItem { styleMode: strip.styleMode; dotColor: "#E59400"; initials: "GĐ"; badgeCount: 0; active: false }
            }
        }

        ColumnLayout {
            anchors.left: miniRail.right
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.margins: Theme.dp(8)
            spacing: Theme.dp(6)

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(14)
                radius: Theme.dp(4)
                color: ThemeManager.selectedColor
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: Theme.dp(6)
                    anchors.rightMargin: Theme.dp(6)
                    spacing: Theme.dp(5)
                    Rectangle { width: Theme.dp(6); height: Theme.dp(6); radius: width / 2; color: "#E5484D" }
                    Rectangle { Layout.fillWidth: true; height: Theme.dp(4); radius: 2; color: ThemeManager.textColor; opacity: 0.35 }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(14)
                radius: Theme.dp(4)
                color: ThemeManager.surfaceColor
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: Theme.dp(6)
                    anchors.rightMargin: Theme.dp(6)
                    spacing: Theme.dp(5)
                    Rectangle { width: Theme.dp(6); height: Theme.dp(6); radius: width / 2; color: "#2B974F" }
                    Rectangle { Layout.fillWidth: true; height: Theme.dp(4); radius: 2; color: ThemeManager.secondaryTextColor; opacity: 0.28 }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(14)
                radius: Theme.dp(4)
                color: ThemeManager.surfaceColor
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: Theme.dp(6)
                    anchors.rightMargin: Theme.dp(6)
                    spacing: Theme.dp(5)
                    Rectangle { width: Theme.dp(6); height: Theme.dp(6); radius: width / 2; color: "#E59400" }
                    Rectangle { Layout.fillWidth: true; height: Theme.dp(4); radius: 2; color: ThemeManager.secondaryTextColor; opacity: 0.28 }
                }
            }

            Item { Layout.fillHeight: true }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(4)

        SettingsSectionTitle { text: I18n.t("Thư mục phân loại", "Label folders") }
        SettingsSectionHint {
            text: I18n.t("Hiển thị các nhãn phân loại ngay trên thanh điều hướng bên trái để chuyển nhanh giữa các nhóm hội thoại.",
                         "Pin your label folders to the left navigation bar to switch between chat categories quickly.")
        }
    }

    SettingsToggleRow {
        objectName: "showLabelFoldersRow"
        Layout.fillWidth: true
        title: I18n.t("Hiển thị phân loại thành thư mục", "Show labels as folders")
        subtitle: I18n.t("Bật để xem danh sách thư mục phân loại ở cạnh trái.",
                         "Turn on to display your label folders on the left rail.")
        checked: ZaloClient.showLabelFolders
        onToggled: (value) => ZaloClient.showLabelFolders = value
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: folderThemeCol.implicitHeight + Theme.dp(28)
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor
        border.color: ThemeManager.borderColor
        border.width: 1

        ColumnLayout {
            id: folderThemeCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: Theme.dp(14)
            spacing: Theme.dp(12)

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(8)

                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    text: I18n.t("Giao diện thư mục", "Folder style")
                    font.family: Theme.fontFamily
                    font.weight: Font.DemiBold
                    font.pixelSize: Theme.fontBody
                    color: ThemeManager.textColor
                    elide: Text.ElideRight
                }

                Rectangle {
                    Layout.preferredWidth: statusLabel.implicitWidth + Theme.dp(16)
                    Layout.preferredHeight: Theme.dp(22)
                    radius: Theme.radiusRound
                    color: ZaloClient.showLabelFolders ? Theme.zaloBlueLight : ThemeManager.hoverColor

                    Text {
                        id: statusLabel
                        textFormat: Text.PlainText
                        anchors.centerIn: parent
                        text: ZaloClient.showLabelFolders
                              ? I18n.t("Đang bật", "Active")
                              : I18n.t("Đang ẩn", "Hidden")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.DemiBold
                        color: ZaloClient.showLabelFolders ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
                    }
                }
            }

            SettingsSectionHint {
                text: I18n.t("Màu sắc và độ tương phản tự động thích ứng với giao diện Sáng, Tối, Tương phản cao và Theo hệ thống.",
                             "Colors and contrast automatically adapt to Light, Dark, High contrast, and System themes.")
            }

            GridLayout {
                Layout.fillWidth: true
                columns: navTab.compact ? 1 : 2
                columnSpacing: Theme.dp(12)
                rowSpacing: Theme.dp(12)

                SettingsPreviewOption {
                    objectName: "folderStyleClassicOption"
                    Layout.maximumWidth: Number.POSITIVE_INFINITY
                    label: I18n.t("Cổ điển (tròn màu)", "Classic (circle)")
                    selected: ZaloClient.labelFolderStyle === "classic"
                    previewColor: ThemeManager.chatBackgroundColor
                    onChosen: ZaloClient.labelFolderStyle = "classic"
                    FolderPreviewStrip { styleMode: "classic" }
                }

                SettingsPreviewOption {
                    objectName: "folderStyleSquircleOption"
                    Layout.maximumWidth: Number.POSITIVE_INFINITY
                    label: I18n.t("Bo góc hiện đại", "Modern squircle")
                    selected: ZaloClient.labelFolderStyle === "squircle"
                    previewColor: ThemeManager.chatBackgroundColor
                    onChosen: ZaloClient.labelFolderStyle = "squircle"
                    FolderPreviewStrip { styleMode: "squircle" }
                }

                SettingsPreviewOption {
                    objectName: "folderStyleOutlineOption"
                    Layout.maximumWidth: Number.POSITIVE_INFINITY
                    label: I18n.t("Viền màu tối giản", "Minimal ring")
                    selected: ZaloClient.labelFolderStyle === "outline"
                    previewColor: ThemeManager.chatBackgroundColor
                    onChosen: ZaloClient.labelFolderStyle = "outline"
                    FolderPreviewStrip { styleMode: "outline" }
                }

                SettingsPreviewOption {
                    objectName: "folderStyleGlassOption"
                    Layout.maximumWidth: Number.POSITIVE_INFINITY
                    label: I18n.t("Kính mờ chấm màu", "Frosted dot")
                    selected: ZaloClient.labelFolderStyle === "glass"
                    previewColor: ThemeManager.chatBackgroundColor
                    onChosen: ZaloClient.labelFolderStyle = "glass"
                    FolderPreviewStrip { styleMode: "glass" }
                }
            }

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                Layout.topMargin: Theme.dp(4)
                text: I18n.t("Hiển thị bên trong mỗi thư mục", "Inside each folder")
                font.family: Theme.fontFamily
                font.weight: Font.DemiBold
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.textColor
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
                    objectName: "folderBadgeFolderOption"
                    label: I18n.t("Biểu tượng thư mục", "Folder icon")
                    selected: ZaloClient.labelFolderBadge === "folder"
                    onChosen: ZaloClient.labelFolderBadge = "folder"
                }

                SettingsSegmentedOption {
                    objectName: "folderBadgeTagOption"
                    label: I18n.t("Biểu tượng nhãn", "Tag icon")
                    selected: ZaloClient.labelFolderBadge === "tag"
                    onChosen: ZaloClient.labelFolderBadge = "tag"
                }
            }

            SettingsToggleRow {
                objectName: "labelFolderCountRow"
                Layout.fillWidth: true
                title: I18n.t("Hiện số hội thoại trên mỗi thư mục", "Show chat count on each folder")
                checked: ZaloClient.labelFolderShowCount
                onToggled: (value) => ZaloClient.labelFolderShowCount = value
            }
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SettingsSectionTitle { text: I18n.t("Tiện ích trên thanh điều hướng", "Navigation shortcuts") }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(8)

        SettingsToggleRow {
            objectName: "showBusinessButtonRow"
            Layout.fillWidth: true
            title: I18n.t("Công cụ zBusiness", "zBusiness tools")
            subtitle: I18n.t("Hiển thị lối tắt tới danh mục sản phẩm và trả lời tự động trên thanh điều hướng.",
                             "Show the shortcut for product catalog and auto-reply on the navigation bar.")
            checked: ZaloClient.showBusinessButton
            onToggled: (value) => ZaloClient.showBusinessButton = value
        }

        SettingsToggleRow {
            objectName: "showKikiButtonRow"
            Layout.fillWidth: true
            title: I18n.t("Trợ lý Kiki", "Kiki assistant")
            subtitle: I18n.t("Hiển thị nút mở nhanh Trợ lý Kiki ở cuối thanh điều hướng.",
                             "Show the quick-access button for Kiki Assistant at the bottom of the navigation bar.")
            checked: ZaloClient.showKikiButton
            onToggled: (value) => ZaloClient.showKikiButton = value
        }
    }
}
