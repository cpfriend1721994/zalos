pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: usageCard
    property bool loading: false

    function labelFor(key: string): string {
        switch (key) {
        case "avatars": return I18n.t("Ảnh đại diện", "Avatars");
        case "videos": return I18n.t("Video tạm", "Temporary videos");
        case "voice": return I18n.t("Bản ghi âm tạm", "Temporary voice recordings");
        case "sounds": return I18n.t("Âm thanh thông báo", "Notification sounds");
        case "qmlcache": return I18n.t("Dữ liệu giao diện", "Interface data");
        }
        return key;
    }

    function colorFor(key: string, dark: bool): color {
        switch (key) {
        case "avatars": return dark ? "#338ced" : "#257de0";
        case "videos": return dark ? "#e76624" : "#f47230";
        case "voice": return dark ? "#00a888" : "#00b894";
        case "sounds": return dark ? "#d28e05" : "#f2a600";
        }
        return dark ? "#e24d8b" : "#ee7fac";
    }

    Layout.fillWidth: true
    implicitHeight: usageColumn.implicitHeight + Theme.dp(28)
    radius: Theme.radiusMedium
    color: ThemeManager.cardBackgroundColor

    VariantRowModel {
        id: kindRows
        rows: ZaloClient.storage.cacheItemRows
    }

    ColumnLayout {
        id: usageColumn
        anchors.left: usageCard.left
        anchors.right: usageCard.right
        anchors.verticalCenter: usageCard.verticalCenter
        anchors.leftMargin: Theme.dp(16)
        anchors.rightMargin: Theme.dp(12)
        spacing: Theme.dp(12)

        Flow {
            id: usageHead
            Layout.fillWidth: true
            spacing: Theme.dp(12)
            readonly property real totalSpace: usageHead.width - clearAllButton.width - usageHead.spacing

            ColumnLayout {
                width: usageHead.totalSpace >= Theme.dp(150) ? usageHead.totalSpace : usageHead.width
                spacing: 0

                ZText {
                    objectName: "cacheTotalText"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    font.pixelSize: Theme.fontHero
                    font.weight: Font.DemiBold
                    text: ZaloClient.storage.formatBytes(ZaloClient.storage.cacheTotalBytes)
                }
                ZText {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    font.pixelSize: Theme.fontSmall
                    color: ThemeManager.secondaryTextColor
                    text: usageCard.loading ? I18n.t("Đang tính…", "Calculating…")
                        : I18n.t("Đang dùng · %1 tệp", "In use · %1 files").arg(ZaloClient.storage.cacheTotalFiles)
                }
            }

            ZButton {
                id: clearAllButton
                objectName: "cacheClearAllButton"
                variant: "danger"
                text: I18n.t("Dọn tất cả", "Clear all")
                enabled: !usageCard.loading && ZaloClient.storage.cacheTotalBytes > 0
                onClicked: ZaloClient.storage.clearAllCaches()
            }
        }

        Rectangle {
            id: usageBar
            objectName: "cacheUsageBar"
            readonly property int segmentGap: 2
            readonly property real minSegment: Theme.dp(4)
            readonly property int usedKinds: ZaloClient.storage.cacheUsedKinds
            readonly property real sharedWidth: Math.max(0, usageBar.width - usageBar.usedKinds * usageBar.minSegment
                                                            - Math.max(0, usageBar.usedKinds - 1) * usageBar.segmentGap)
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(12)
            radius: Theme.dp(4)
            color: usageBar.usedKinds > 0 ? ThemeManager.hoverClearColor : ThemeManager.hoverColor

            Row {
                spacing: usageBar.segmentGap

                Repeater {
                    model: kindRows
                    delegate: Rectangle {
                        id: segment
                        objectName: "cacheUsageSegment"
                        required property string itemKey
                        required property real itemBytes
                        required property int itemFiles
                        required property real itemShare
                        visible: segment.itemBytes > 0
                        width: usageBar.minSegment + usageBar.sharedWidth * segment.itemShare
                        height: usageBar.height
                        radius: Math.min(Theme.dp(4), segment.width / 2)
                        color: usageCard.colorFor(segment.itemKey, ThemeManager.isDarkMode)

                        MouseArea {
                            id: segmentMouse
                            anchors.fill: parent
                            anchors.topMargin: -Theme.dp(6)
                            anchors.bottomMargin: -Theme.dp(6)
                            hoverEnabled: true
                            acceptedButtons: Qt.NoButton
                        }

                        ZLazyTip {
                            host: segment
                            shown: segmentMouse.containsMouse
                            text: usageCard.labelFor(segment.itemKey) + " · " + ZaloClient.storage.formatBytes(segment.itemBytes)
                                  + " · " + segment.itemFiles + I18n.t(" tệp", " files")
                        }
                    }
                }
            }
        }

        Column {
            id: kindColumn
            Layout.fillWidth: true

            Repeater {
                model: kindRows
                delegate: Item {
                    id: kindRow
                    objectName: "cacheKindRow"
                    required property string itemKey
                    required property real itemBytes
                    readonly property bool used: kindRow.itemBytes > 0
                    width: kindColumn.width
                    height: Math.max(Theme.dp(38), kindLabel.implicitHeight + Theme.dp(10))

                    RowLayout {
                        anchors.fill: parent
                        spacing: Theme.dp(10)

                        Rectangle {
                            Layout.preferredWidth: Theme.dp(10)
                            Layout.preferredHeight: Theme.dp(10)
                            radius: Theme.dp(3)
                            opacity: kindRow.used ? 1 : 0.35
                            color: usageCard.colorFor(kindRow.itemKey, ThemeManager.isDarkMode)
                        }
                        ZText {
                            id: kindLabel
                            Layout.fillWidth: true
                            text: usageCard.labelFor(kindRow.itemKey)
                            wrapMode: Text.WordWrap
                            color: kindRow.used ? ThemeManager.textColor : ThemeManager.secondaryTextColor
                        }
                        ZText {
                            text: kindRow.used ? ZaloClient.storage.formatBytes(kindRow.itemBytes) : I18n.t("Trống", "Empty")
                            font.weight: kindRow.used ? Font.DemiBold : Font.Normal
                            color: kindRow.used ? ThemeManager.textColor : ThemeManager.secondaryTextColor
                        }
                        ZIconButton {
                            objectName: "cacheKindClear"
                            enabled: kindRow.used
                            opacity: kindRow.used ? 1 : 0
                            iconName: "trash"
                            iconSize: 16
                            iconColor: ThemeManager.secondaryTextColor
                            tooltip: I18n.t("Dọn", "Clear")
                            Accessible.name: I18n.t("Dọn", "Clear") + " " + kindLabel.text
                            onClicked: ZaloClient.storage.clear(kindRow.itemKey)
                        }
                    }
                }
            }
        }
    }
}
