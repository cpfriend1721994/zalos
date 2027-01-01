pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

SettingsGroupCard {
    id: usageCard
    property bool loading: false

    leftPadding: Theme.dp16
    rightPadding: Theme.dp12
    verticalPadding: Theme.dp14
    spacing: Theme.dp12

    VariantRowModel {
        id: kindRows
        rows: ZaloClient.storage.cacheItemRows
    }

    Flow {
        id: usageHead
        Layout.fillWidth: true
        spacing: Theme.dp12
        readonly property real totalSpace: usageHead.width - clearAllButton.width - usageHead.spacing

        ColumnLayout {
            width: usageHead.totalSpace >= Theme.dp(150) ? usageHead.totalSpace : usageHead.width
            spacing: 0

            ZText {
                objectName: "cacheTotalText"
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                font.pixelSize: Theme.fontDisplay
                font.weight: Font.DemiBold
                text: ZaloClient.storage.formatBytes(ZaloClient.storage.cacheTotalBytes)
            }
            ZNote {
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
        readonly property real minSegment: Theme.dp4
        readonly property int usedKinds: ZaloClient.storage.cacheUsedKinds
        readonly property real sharedWidth: Math.max(0, usageBar.width - usageBar.usedKinds * usageBar.minSegment
                                                        - Math.max(0, usageBar.usedKinds - 1) * usageBar.segmentGap)
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp12
        radius: Theme.dp4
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
                    required property color itemLight
                    required property color itemDark
                    required property int itemFiles
                    required property real itemShare
                    visible: segment.itemBytes > 0
                    width: usageBar.minSegment + usageBar.sharedWidth * segment.itemShare
                    height: usageBar.height
                    radius: Math.min(Theme.dp4, segment.width / 2)
                    color: ThemeManager.isDarkMode ? segment.itemDark : segment.itemLight

                    MouseArea {
                        id: segmentMouse
                        anchors.fill: parent
                        anchors.topMargin: -Theme.dp6
                        anchors.bottomMargin: -Theme.dp6
                        hoverEnabled: true
                        acceptedButtons: Qt.NoButton
                    }

                    ZLazyTip {
                        host: segment
                        shown: segmentMouse.containsMouse
                        text: ZaloClient.storage.cacheLabel(segment.itemKey, I18n.currentLanguage === "en") + " · " + ZaloClient.storage.formatBytes(segment.itemBytes)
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
                required property color itemLight
                required property color itemDark
                readonly property bool used: kindRow.itemBytes > 0
                width: kindColumn.width
                height: Math.max(Theme.dp38, kindLabel.implicitHeight + Theme.dp10)

                RowLayout {
                    anchors.fill: parent
                    spacing: Theme.dp10

                    Rectangle {
                        Layout.preferredWidth: Theme.dp10
                        Layout.preferredHeight: Theme.dp10
                        radius: Theme.dp3
                        opacity: kindRow.used ? 1 : 0.35
                        color: ThemeManager.isDarkMode ? kindRow.itemDark : kindRow.itemLight
                    }
                    ZText {
                        id: kindLabel
                        Layout.fillWidth: true
                        text: ZaloClient.storage.cacheLabel(kindRow.itemKey, I18n.currentLanguage === "en")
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
