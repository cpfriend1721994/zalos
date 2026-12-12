pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    color: ThemeManager.chatBackgroundColor

    readonly property list<string> tabKeys: ["all", "media", "file", "link", "map", "bank"]
    readonly property list<string> tabLabels: [
        I18n.t("Tất cả", "All"),
        I18n.t("Ảnh", "Photos"),
        I18n.t("File", "Files"),
        I18n.t("Link", "Links"),
        I18n.t("Bản đồ", "Map"),
        I18n.t("Ngân hàng", "Bank")
    ]
    readonly property list<string> sortLabels: [
        I18n.t("Mới nhất", "Newest"),
        I18n.t("Cũ nhất", "Oldest"),
        I18n.t("Tên (A–Z)", "Name (A–Z)"),
        I18n.t("Dung lượng", "Size")
    ]

    property int activeTab: 0
    property int sortMode: 0
    property string searchText: ""
    property bool selectMode: false
    property var selectedIds: []
    property list<var> allItems: []
    property list<var> cloudItems: []
    readonly property list<var> displayItems: root.computeDisplayItems()
    readonly property bool liveDocs: ZaloClient.currentConversationId.length > 0
                                     && ZaloClient.currentConversationId === ZaloClient.myCloudId

    function countFor(key: string): int {
        if (key === "all") return root.allItems.length;
        let n = 0;
        for (let i = 0; i < root.allItems.length; ++i) {
            if (JsonField.str(root.allItems[i], "itemType") === key) n += 1;
        }
        return n;
    }

    function tabText(index: int): string {
        const count = root.countFor(root.tabKeys[index]);
        return count > 0 ? root.tabLabels[index] + " " + count : root.tabLabels[index];
    }

    function computeDisplayItems(): var {
        const needle = root.searchText.trim().toLowerCase();
        const out = [];
        for (let i = 0; i < root.cloudItems.length; ++i) {
            const item = root.cloudItems[i];
            if (needle.length > 0
                    && JsonField.str(item, "title").toLowerCase().indexOf(needle) < 0
                    && JsonField.str(item, "url").toLowerCase().indexOf(needle) < 0) continue;
            out.push(item);
        }
        if (root.sortMode === 0) out.sort(function(a, b) { return JsonField.num(b, "ts") - JsonField.num(a, "ts"); });
        else if (root.sortMode === 1) out.sort(function(a, b) { return JsonField.num(a, "ts") - JsonField.num(b, "ts"); });
        else if (root.sortMode === 2) out.sort(function(a, b) {
            return JsonField.str(a, "title").localeCompare(JsonField.str(b, "title"));
        });
        else out.sort(function(a, b) { return JsonField.num(b, "fileSize") - JsonField.num(a, "fileSize"); });
        return out;
    }

    function dayLabel(key: string): string {
        if (key.length === 0) return "";
        const now = Date.now();
        if (key === TextUtils.formatLocalTime(now, "yyyy-MM-dd")) return I18n.t("Hôm nay", "Today");
        if (key === TextUtils.formatLocalTime(now - 86400000, "yyyy-MM-dd")) return I18n.t("Hôm qua", "Yesterday");
        const parts = key.split("-");
        return parts.length === 3 ? parts[2] + "/" + parts[1] + "/" + parts[0] : key;
    }

    function formatFileSize(bytes: real): string {
        if (!bytes || bytes <= 0) return "";
        if (bytes < 1024) return bytes + " B";
        if (bytes < 1024 * 1024) return (bytes / 1024).toFixed(1) + " KB";
        if (bytes < 1024 * 1024 * 1024) return (bytes / (1024 * 1024)).toFixed(1) + " MB";
        return (bytes / (1024 * 1024 * 1024)).toFixed(2) + " GB";
    }

    function formatItemTime(ts: real, timeStr: string): string {
        if (timeStr && timeStr.length > 0) return timeStr;
        if (!ts || ts <= 0) return "";
        return TextUtils.formatLocalTime(ts, "dd/MM/yyyy HH:mm");
    }

    function iconForType(kind: string): string {
        if (kind === "file") return "file";
        if (kind === "link") return "link";
        if (kind === "map") return "map_google";
        if (kind === "bank") return "bank";
        return "image";
    }

    function isSelected(msgId: string): bool {
        return root.selectedIds.indexOf(msgId) >= 0;
    }

    function toggleSelected(msgId: string): void {
        if (msgId.length === 0) return;
        const next = root.selectedIds.slice();
        const at = next.indexOf(msgId);
        if (at >= 0) next.splice(at, 1);
        else next.push(msgId);
        root.selectedIds = next;
    }

    function clearSelection(): void {
        root.selectedIds = [];
        root.selectMode = false;
    }

    function refresh(): void {
        root.allItems = ZaloClient.cloudSharedItems("all");
        root.cloudItems = ZaloClient.cloudSharedItems(root.tabKeys[root.activeTab]);
        const present = [];
        for (let i = 0; i < root.cloudItems.length; ++i) present.push(JsonField.str(root.cloudItems[i], "msgId"));
        root.selectedIds = root.selectedIds.filter(function(id) { return present.indexOf(id) >= 0; });
    }

    function openCloudItem(item: var): void {
        const url = JsonField.str(item, "url");
        const title = JsonField.str(item, "title");
        const kind = JsonField.str(item, "itemType");
        if (kind === "link" || kind === "map") {
            if (url.length > 0) ZaloClient.openLink(url, title);
        } else if (kind === "bank") {
            ZaloClient.openMyCloud();
        } else {
            ZaloClient.openFileMessage(url, title);
        }
    }

    function activateItem(item: var): void {
        const msgId = JsonField.str(item, "msgId");
        if (root.selectMode) root.toggleSelected(msgId);
        else root.openCloudItem(item);
    }

    function forwardSelected(): void {
        if (!root.liveDocs || root.selectedIds.length === 0) return;
        ZaloClient.openForwardModalMulti(root.selectedIds);
    }

    onActiveTabChanged: refresh()
    Component.onCompleted: refresh()

    Connections {
        target: ZaloClient
        function onNavigationTabChanged(): void {
            if (ZaloClient.currentNavigationTab === "cloud") root.refresh();
        }
        function onCurrentConversationChanged(): void {
            if (ZaloClient.currentNavigationTab === "cloud") root.refresh();
        }
        function onSyncStateChanged(): void {
            if (ZaloClient.currentNavigationTab === "cloud" && !ZaloClient.isSyncing) root.refresh();
        }
        function onHistoryLoadingChanged(): void {
            if (ZaloClient.currentNavigationTab === "cloud" && !ZaloClient.isLoadingHistory) root.refresh();
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(56)
            color: ThemeManager.surfaceColor
            border.color: ThemeManager.borderColor
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(20)
                anchors.rightMargin: Theme.dp(20)
                spacing: Theme.dp(12)

                Rectangle {
                    width: Theme.dp(36)
                    height: Theme.dp(36)
                    radius: width / 2
                    color: ThemeManager.accentTonalColor

                    ZIcon {
                        anchors.centerIn: parent
                        name: "my_docs"
                        size: 20
                        color: ThemeManager.accentTonalTextColor
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        Layout.fillWidth: true
                        text: I18n.t("Tài liệu của tôi", "My Documents")
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSubtitle
                        font.weight: Font.DemiBold
                        color: ThemeManager.textColor
                    }
                    Text {
                        Layout.fillWidth: true
                        text: I18n.t("Hiển thị tài liệu, ảnh và liên kết đã tải từ Tài liệu của tôi",
                                     "Displays documents, photos, and links loaded from My Documents")
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        color: ThemeManager.secondaryTextColor
                    }
                }

                Item { Layout.preferredWidth: 1 }

                Rectangle {
                    height: Theme.dp(34)
                    width: openCloudChatBtn.implicitWidth + Theme.dp(24)
                    radius: height / 2
                    color: Theme.zaloBlue

                    RowLayout {
                        id: openCloudChatBtn
                        anchors.centerIn: parent
                        spacing: Theme.dp(6)

                        ZIcon {
                            name: "file_transfer"
                            size: 16
                            color: "#FFFFFF"
                        }

                        Text {
                            text: I18n.t("Mở hội thoại Tài liệu của tôi", "Open My Documents chat")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            font.weight: Font.DemiBold
                            color: "#FFFFFF"
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: ZaloClient.openMyCloud()
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: tabFlow.implicitHeight + Theme.dp(20)
            color: ThemeManager.surfaceColor
            border.color: ThemeManager.borderColor
            border.width: 1

            Flow {
                id: tabFlow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: Theme.dp(20)
                anchors.rightMargin: Theme.dp(20)
                spacing: Theme.dp(8)

                Repeater {
                    model: root.tabLabels

                    Rectangle {
                        id: tabChip
                        required property string modelData
                        required property int index

                        height: Theme.dp(28)
                        width: tabChipText.implicitWidth + Theme.dp(18)
                        radius: height / 2
                        color: root.activeTab === index
                               ? ThemeManager.accentTonalColor
                               : (tabMouse.containsMouse ? (ThemeManager.hoverColor) : ThemeManager.hoverClearColor)

                        Text {
                            textFormat: Text.PlainText
                            id: tabChipText
                            anchors.centerIn: parent
                            text: root.tabText(tabChip.index)
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontCaption
                            font.weight: (root.activeTab === tabChip.index) ? Font.DemiBold : Font.Normal
                            color: root.activeTab === tabChip.index
                                   ? ThemeManager.accentTonalTextColor
                                   : ThemeManager.secondaryTextColor
                        }

                        MouseArea {
                            id: tabMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.activeTab = tabChip.index
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.dp(20)
            Layout.rightMargin: Theme.dp(20)
            Layout.topMargin: Theme.dp(10)
            spacing: Theme.dp(10)

            ZTextField {
                id: searchField
                Layout.fillWidth: true
                text: root.searchText
                placeholderText: I18n.t("Tìm theo tên hoặc liên kết", "Search by name or link")
                onTextChanged: root.searchText = text
            }

            ZComboBox {
                id: sortBox
                model: root.sortLabels
                currentIndex: root.sortMode
                onActivated: (index) => root.sortMode = index
            }

            Rectangle {
                height: Theme.dp(34)
                width: selectBtnText.implicitWidth + Theme.dp(24)
                radius: height / 2
                color: root.selectMode ? ThemeManager.accentTonalColor : ThemeManager.hoverClearColor
                border.color: ThemeManager.borderColor
                border.width: 1

                Text {
                    id: selectBtnText
                    anchors.centerIn: parent
                    textFormat: Text.PlainText
                    text: root.selectMode ? I18n.t("Xong", "Done") : I18n.t("Chọn", "Select")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (root.selectMode) root.clearSelection();
                        else root.selectMode = true;
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.dp(20)
            Layout.rightMargin: Theme.dp(20)
            Layout.topMargin: Theme.dp(8)
            spacing: Theme.dp(10)
            visible: root.selectMode

            Text {
                textFormat: Text.PlainText
                text: I18n.t("Đã chọn ", "Selected ") + root.selectedIds.length
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
                font.weight: Font.DemiBold
                color: ThemeManager.textColor
            }

            Text {
                Layout.fillWidth: true
                textFormat: Text.PlainText
                visible: !root.liveDocs
                text: I18n.t("Mở Tài liệu của tôi để chuyển tiếp các mục đã chọn.",
                             "Open My Documents to forward the selected items.")
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
                color: ThemeManager.secondaryTextColor
            }

            Item {
                Layout.fillWidth: true
                visible: root.liveDocs
            }

            ZButton {
                variant: "primary"
                enabled: root.liveDocs && root.selectedIds.length > 0
                text: I18n.t("Chuyển tiếp", "Forward")
                onClicked: root.forwardSelected()
            }

            ZButton {
                variant: "secondary"
                enabled: root.selectedIds.length > 0
                text: I18n.t("Bỏ chọn", "Clear")
                onClicked: root.clearSelection()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.margins: Theme.dp(20)
            Layout.bottomMargin: Theme.dp(8)
            implicitHeight: Math.max(Theme.dp(64), cloudBannerRow.implicitHeight + Theme.dp(24))
            Layout.preferredHeight: implicitHeight
            radius: Theme.radiusLarge
            color: ThemeManager.surfaceColor
            border.color: ThemeManager.borderColor
            border.width: 1

            RowLayout {
                id: cloudBannerRow
                anchors.fill: parent
                anchors.margins: Theme.dp(12)
                spacing: Theme.dp(14)

                Rectangle {
                    width: Theme.dp(38)
                    height: Theme.dp(38)
                    radius: width / 2
                    color: ThemeManager.accentTonalColor

                    ZIcon {
                        anchors.centerIn: parent
                        name: "my_docs"
                        size: 20
                        color: ThemeManager.accentTonalTextColor
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Text {
                            Layout.fillWidth: true
                            text: I18n.t("Kho lưu trữ Tài liệu của tôi", "My Documents storage")
                            elide: Text.ElideRight
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            font.weight: Font.DemiBold
                            color: ThemeManager.textColor
                        }
                    }

                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        text: I18n.t("Hiển thị tệp, ảnh và liên kết từ các tin nhắn Cloud đã tải về máy.",
                                     "Shows files, photos, and links from loaded Cloud messages.")
                        elide: Text.ElideRight
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        color: ThemeManager.secondaryTextColor
                    }
                }

                Rectangle {
                    height: 28
                    width: countBadgeText.implicitWidth + 18
                    radius: 14
                    color: ThemeManager.hoverColor

                    Text {
                        textFormat: Text.PlainText
                        id: countBadgeText
                        anchors.centerIn: parent
                        text: root.displayItems.length + " " + I18n.t("mục", "items")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.DemiBold
                        color: ThemeManager.textColor
                    }
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ZKeyList {
                id: cloudList
                onActivated: function(index) { if (index >= 0) root.activateItem(root.displayItems[index]); }
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                anchors.bottomMargin: 16
                anchors.topMargin: 4
                clip: true
                reuseItems: true
                cacheBuffer: Theme.dp(240)
                spacing: 8
                visible: root.displayItems.length > 0

                model: root.displayItems

                section.property: root.sortMode <= 1 ? "dayKey" : ""
                section.criteria: ViewSection.FullString
                section.delegate: Item {
                    id: daySection
                    required property string section
                    width: cloudList.width
                    height: Theme.dp(28)

                    Text {
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: Theme.dp(4)
                        textFormat: Text.PlainText
                        text: root.dayLabel(daySection.section)
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.DemiBold
                        color: ThemeManager.secondaryTextColor
                    }
                }

                delegate: Rectangle {
                    id: itemCard
                    required property var modelData
                    required property int index
                    property bool reusing: false
                    readonly property string itemKind: JsonField.str(itemCard.modelData, "itemType")
                    readonly property bool picked: root.isSelected(JsonField.str(itemCard.modelData, "msgId"))
                    ListView.onPooled: itemCard.reusing = true
                    ListView.onReused: itemCard.reusing = false

                    width: cloudList.width
                    height: Theme.dp(62)
                    radius: Theme.dp(10)
                    color: itemCard.picked ? ThemeManager.accentTonalColor
                           : ((itemMouse.containsMouse || (ListView.isCurrentItem && cloudList.activeFocus))
                              ? ThemeManager.hoverColor : ThemeManager.surfaceColor)
                    border.color: ThemeManager.borderColor
                    border.width: 1
                    Behavior on color { enabled: !itemCard.reusing; ColorAnimation { duration: 120 } }

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: Theme.dp(10)
                        spacing: Theme.dp(12)

                        Rectangle {
                            visible: root.selectMode
                            width: Theme.dp(22)
                            height: Theme.dp(22)
                            radius: width / 2
                            color: itemCard.picked ? Theme.zaloBlue : "transparent"
                            border.color: itemCard.picked ? Theme.zaloBlue : ThemeManager.secondaryTextColor
                            border.width: 1

                            ZIcon {
                                anchors.centerIn: parent
                                visible: itemCard.picked
                                name: "check"
                                size: 14
                                color: "#FFFFFF"
                            }
                        }

                        Rectangle {
                            width: Theme.dp(42)
                            height: Theme.dp(42)
                            radius: Theme.dp(8)
                            color: ThemeManager.hoverColor
                            clip: true

                            Image {
                                id: cloudThumb
                                anchors.fill: parent
                                readonly property string sourceText: TextUtils.urlText(source)
                                readonly property bool shown: status === Image.Ready && sourceText.length > 0
                                visible: shown
                                source: (itemCard.itemKind === "media" || itemCard.itemKind === "map")
                                        && JsonField.str(itemCard.modelData, "thumb").length > 0
                                        ? MediaSource.toSource(JsonField.str(itemCard.modelData, "thumb")) : ""
                                sourceSize.width: 84
                                sourceSize.height: 84
                                asynchronous: true
                                fillMode: Image.PreserveAspectCrop
                            }

                            ZIcon {
                                anchors.centerIn: parent
                                visible: !cloudThumb.shown
                                name: root.iconForType(itemCard.itemKind)
                                size: 20
                                color: Theme.zaloBlue
                            }

                            Rectangle {
                                anchors.centerIn: parent
                                width: Theme.dp(22)
                                height: Theme.dp(22)
                                radius: width / 2
                                color: "#99000000"
                                visible: itemCard.itemKind === "media" && JsonField.flag(itemCard.modelData, "isVideo")

                                ZIcon {
                                    anchors.centerIn: parent
                                    name: "play"
                                    size: 12
                                    color: "#FFFFFF"
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 3

                            Text {
                                Layout.fillWidth: true
                                text: JsonField.str(itemCard.modelData, "title") || JsonField.str(itemCard.modelData, "url")
                                textFormat: Text.PlainText
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontBody
                                font.weight: Font.DemiBold
                                elide: Text.ElideMiddle
                                color: ThemeManager.textColor
                            }

                            RowLayout {
                                spacing: 8
                                Text {
                                    textFormat: Text.PlainText
                                    text: root.formatItemTime(JsonField.num(itemCard.modelData, "ts"), JsonField.str(itemCard.modelData, "timeStr"))
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontCaption
                                    color: ThemeManager.secondaryTextColor
                                }
                                Text {
                                    textFormat: Text.PlainText
                                    visible: JsonField.num(itemCard.modelData, "fileSize") > 0
                                    text: "• " + root.formatFileSize(JsonField.num(itemCard.modelData, "fileSize"))
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontCaption
                                    color: ThemeManager.secondaryTextColor
                                }
                            }
                        }

                        Rectangle {
                            width: Theme.dp(32)
                            height: Theme.dp(32)
                            radius: width / 2
                            color: actionMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor

                            ZIcon {
                                anchors.centerIn: parent
                                name: root.iconForType(itemCard.itemKind)
                                size: 16
                                color: ThemeManager.secondaryTextColor
                            }

                            MouseArea {
                                id: actionMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.activateItem(itemCard.modelData)
                            }
                        }
                    }

                    MouseArea {
                        id: itemMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.activateItem(itemCard.modelData)
                    }
                }
            }

            ZEmptyState {
                id: cloudEmptyState
                readonly property bool loadingNow: ZaloClient.isSyncing || ZaloClient.isLoadingHistory
                readonly property bool filtered: root.cloudItems.length > 0
                anchors.centerIn: parent
                width: Math.min(root.width - 40, 320)
                visible: root.displayItems.length === 0
                busy: cloudEmptyState.loadingNow
                iconName: "my_docs"
                title: cloudEmptyState.loadingNow
                       ? I18n.t("Đang tải Tài liệu của tôi…", "Loading My Documents…")
                       : (cloudEmptyState.filtered
                          ? I18n.t("Không có mục phù hợp", "No matching items")
                          : I18n.t("Chưa có dữ liệu trong Tài liệu của tôi", "My Documents is empty"))
                subtitle: cloudEmptyState.loadingNow ? ""
                          : (cloudEmptyState.filtered
                             ? I18n.t("Thử từ khóa khác hoặc chọn loại khác.", "Try another search or filter.")
                             : I18n.t("Gửi hình ảnh, tài liệu hoặc liên kết vào Tài liệu của tôi để lưu trữ và truy cập mọi lúc.",
                                      "Send photos, files, or links to My Documents to access them anytime."))
                actionText: cloudEmptyState.loadingNow || cloudEmptyState.filtered ? "" : I18n.t("Mở hội thoại Tài liệu của tôi", "Open My Documents chat")
                onActionTriggered: ZaloClient.openMyCloud()
            }
        }
    }
}
