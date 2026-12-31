pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: cacheTab
    spacing: Theme.dp8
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
        Layout.leftMargin: Theme.dp4
        text: I18n.t("Giúp mở ảnh, video nhanh hơn, dọn đi không mất tin nhắn hay media đã lưu",
                     "Opens photos and videos faster, clearing it keeps messages and saved media")
    }

    SettingsCacheUsageCard {
        objectName: "tempCacheSummaryCard"
        loading: cacheTab.usageLoading
    }

    SettingsSectionTitle {
        Layout.topMargin: Theme.dp12
        text: I18n.t("Tự động dọn", "Automatic cleanup")
    }

    SettingsGroupCard {
        objectName: "cacheRulesGroup"

        SettingMenu { setting: "cacheAgeRow" }

        SettingMenu { setting: "cacheLimitRow" }
    }
}
