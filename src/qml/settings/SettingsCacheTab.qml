pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: cacheTab
    spacing: Theme.dp(8)
    property bool usageLoading: true

    function refresh(): void {
        cacheTab.usageLoading = true;
        ZaloClient.storage.refreshUsageAsync();
    }

    onVisibleChanged: if (visible) refresh()
    Component.onCompleted: if (visible) refresh()

    Connections {
        target: ZaloClient.storage
        function onUsageReady(): void {
            cacheTab.usageLoading = false;
        }
        function onUsageChanged(): void {
            if (cacheTab.visible) cacheTab.refresh();
        }
    }

    ZNote {
        Layout.leftMargin: Theme.dp(4)
        text: I18n.t("Giúp mở ảnh, video nhanh hơn, dọn đi không mất tin nhắn hay media đã lưu",
                     "Opens photos and videos faster, clearing it keeps messages and saved media")
    }

    SettingsCacheUsageCard {
        objectName: "tempCacheSummaryCard"
        loading: cacheTab.usageLoading
    }

    SettingsSectionTitle {
        Layout.topMargin: Theme.dp(12)
        text: I18n.t("Tự động dọn", "Automatic cleanup")
    }

    SettingsGroupCard {
        objectName: "cacheRulesGroup"

        SettingsRow {
            objectName: "cacheAgeRow"
            title: I18n.t("Tự dọn sau", "Auto-clear after")
            subtitle: I18n.t("Ảnh đại diện, video tạm cũ hơn mức này sẽ được dọn", "Clears avatars and temporary videos older than this")
            ZComboBox {
                id: ageBox
                readonly property list<int> days: [7, 31, 90, 365]
                readonly property list<var> ageLabels: [I18n.t("7 ngày", "7 days"), I18n.t("1 tháng", "1 month"), I18n.t("3 tháng", "3 months"), I18n.t("1 năm", "1 year")]
                model: ageLabels
                currentIndex: Math.max(0, days.indexOf(ZaloClient.storage.maxAgeDays))
                onActivated: function(index: int): void { ZaloClient.storage.maxAgeDays = ageBox.days[index]; }
            }
        }

        SettingsRow {
            objectName: "cacheLimitRow"
            title: I18n.t("Giới hạn mỗi loại", "Limit per kind")
            subtitle: I18n.t("Ảnh đại diện hoặc video tạm vượt mức này sẽ bớt mục cũ nhất", "The oldest avatars or temporary videos are cleared first")
            ZComboBox {
                id: avatarLimitBox
                readonly property list<int> sizes: [100, 300, 500, 1000, 2000]
                readonly property list<var> sizeLabels: ["100 MB", "300 MB", "500 MB", "1 GB", "2 GB"]
                model: sizeLabels
                currentIndex: Math.max(0, sizes.indexOf(ZaloClient.storage.avatarLimitMb))
                onActivated: function(index: int): void { ZaloClient.storage.avatarLimitMb = avatarLimitBox.sizes[index]; }
            }
        }
    }
}
