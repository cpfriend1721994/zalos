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
    property var menuTargets: []
    signal messageRequested()
    property int menuCount: 0
    property var selectedIds: []
    property int selectedCount: 0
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
        return root.tabLabels[index] + " (" + root.countFor(root.tabKeys[index]) + ")";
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

    function fileColor(ext: string): color {
        if (ext === "doc" || ext === "docx" || ext === "odt" || ext === "rtf" || ext === "pages") return "#2B579A";
        if (ext === "xls" || ext === "xlsx" || ext === "xlsm" || ext === "xlsb" || ext === "csv" || ext === "tsv" || ext === "ods" || ext === "numbers") return "#217346";
        if (ext === "ppt" || ext === "pptx" || ext === "odp" || ext === "key") return "#D24726";
        if (ext === "pdf" || ext === "epub" || ext === "mobi" || ext === "djvu") return "#E2574C";
        if (ext === "gif" || ext === "jpg" || ext === "jpeg" || ext === "png" || ext === "svg" || ext === "webp" || ext === "bmp" || ext === "ico" || ext === "tif" || ext === "tiff" || ext === "heic" || ext === "heif" || ext === "avif" || ext === "psd" || ext === "ai" || ext === "fig" || ext === "xd" || ext === "sketch" || ext === "raw" || ext === "cr2" || ext === "nef") return "#2E9E6B";
        if (ext === "zip" || ext === "rar" || ext === "7z" || ext === "tar" || ext === "gz" || ext === "tgz" || ext === "bz2" || ext === "xz" || ext === "zst" || ext === "iso" || ext === "dmg" || ext === "cab") return "#8E6E53";
        if (ext === "mp4" || ext === "mov" || ext === "avi" || ext === "mkv" || ext === "webm" || ext === "m4v" || ext === "mpg" || ext === "mpeg" || ext === "wmv" || ext === "flv" || ext === "3gp" || ext === "ogv") return "#7E57C2";
        if (ext === "mp3" || ext === "wav" || ext === "flac" || ext === "aac" || ext === "ogg" || ext === "oga" || ext === "opus" || ext === "m4a" || ext === "wma" || ext === "mid" || ext === "midi" || ext === "aiff") return "#EC407A";
        if (ext === "js" || ext === "ts" || ext === "jsx" || ext === "tsx" || ext === "py" || ext === "cpp" || ext === "c" || ext === "h" || ext === "hpp" || ext === "cs" || ext === "java" || ext === "kt" || ext === "go" || ext === "rs" || ext === "rb" || ext === "php" || ext === "swift" || ext === "dart" || ext === "sh" || ext === "bash" || ext === "zsh" || ext === "ps1" || ext === "bat" || ext === "sql" || ext === "html" || ext === "htm" || ext === "css" || ext === "scss" || ext === "json" || ext === "xml" || ext === "yaml" || ext === "yml" || ext === "toml" || ext === "ini" || ext === "env" || ext === "qml" || ext === "vue" || ext === "svelte") return "#0288D1";
        if (ext === "exe" || ext === "msi" || ext === "apk" || ext === "aab" || ext === "ipa" || ext === "deb" || ext === "rpm" || ext === "appimage" || ext === "flatpak" || ext === "snap" || ext === "pkg" || ext === "jar" || ext === "bin" || ext === "run") return "#D97706";
        if (ext === "db" || ext === "sqlite" || ext === "sqlite3" || ext === "bak" || ext === "zbak" || ext === "ttf" || ext === "otf" || ext === "woff" || ext === "woff2" || ext === "dwg" || ext === "dxf" || ext === "stl" || ext === "obj" || ext === "fbx" || ext === "blend") return "#00897B";
        if (ext === "txt" || ext === "log" || ext === "md" || ext === "markdown" || ext === "rst" || ext === "tex" || ext === "srt" || ext === "vtt" || ext === "ass" || ext === "ics" || ext === "vcf") return "#607D8B";
        return "#8A94A6";
    }

    function formatFileSize(bytes: real): string {
        return TextUtils.fileSize(bytes, I18n.currentLanguage === "en");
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

    function setSelection(ids: var): void {
        root.selectedIds = ids;
        root.selectedCount = ids.length;
    }

    function isSelected(msgId: string): bool {
        return root.selectedIds.indexOf(msgId) >= 0;
    }

    function toggleSelected(msgId: string): void {
        if (msgId.length === 0) return;
        const next = [];
        let found = false;
        for (let i = 0; i < root.selectedIds.length; ++i) {
            if (root.selectedIds[i] === msgId) found = true;
            else next.push(root.selectedIds[i]);
        }
        if (!found) next.push(msgId);
        root.setSelection(next);
    }

    function clearSelection(): void {
        root.setSelection([]);
    }

    function refresh(): void {
        root.allItems = ZaloClient.cloudSharedItems("all");
        root.cloudItems = ZaloClient.cloudSharedItems(root.tabKeys[root.activeTab]);
        const kept = [];
        for (let i = 0; i < root.cloudItems.length; ++i) {
            const id = JsonField.str(root.cloudItems[i], "msgId");
            if (root.selectedIds.indexOf(id) >= 0) kept.push(id);
        }
        root.setSelection(kept);
    }

    function openCloudItem(item: var): void {
        const url = JsonField.str(item, "url");
        const title = JsonField.str(item, "title");
        const kind = JsonField.str(item, "itemType");
        if (kind === "link" || kind === "map") {
            if (url.length > 0) ZaloClient.openLink(url, title);
        } else if (kind === "bank") {
            root.openItemMessage(JsonField.str(item, "msgId"));
        } else {
            ZaloClient.openFileMessage(url, title);
        }
    }

    function itemClicked(item: var, card: Item, mouse: MouseEvent): void {
        const msgId = JsonField.str(item, "msgId");
        if (mouse.button === Qt.RightButton) root.showItemMenu(item, card, mouse.x, mouse.y);
        else if (mouse.modifiers & Qt.ControlModifier) root.toggleSelected(msgId);
        else root.openCloudItem(item);
    }

    function showItemMenu(item: var, card: Item, mx: real, my: real): void {
        const msgId = JsonField.str(item, "msgId");
        const targets = root.isSelected(msgId) ? root.selectedIds.slice() : [msgId];
        root.menuTargets = targets;
        root.menuCount = targets.length;
        const p = card.mapToItem(root, mx, my);
        itemMenu.x = Math.max(8, Math.min(p.x, root.width - itemMenu.width - 8));
        itemMenu.y = Math.max(8, Math.min(p.y, root.height - itemMenu.height - 8));
        itemMenu.open();
    }

    function forwardMenuTargets(): void {
        if (!root.liveDocs || root.menuCount === 0) return;
        ZaloClient.openForwardModalMulti(root.menuTargets);
    }

    function openItemMessage(msgId: string): void {
        root.messageRequested();
        if (msgId.length > 0) ZaloClient.openMessageFromSearch(ZaloClient.currentConversationId, msgId);
    }

    function openMenuMessage(): void {
        root.openItemMessage(root.menuTargets.length === 1 ? root.menuTargets[0] : "");
    }

    onActiveTabChanged: refresh()
    Component.onCompleted: refresh()

    Connections {
        target: ZaloClient
        function onCurrentConversationChanged(): void { root.refresh(); }
        function onSyncStateChanged(): void {
            if (!ZaloClient.isSyncing) root.refresh();
        }
        function onHistoryLoadingChanged(): void {
            if (!ZaloClient.isLoadingHistory) root.refresh();
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: tabFlick.height + Theme.dp(20)
            color: ThemeManager.surfaceColor
            border.color: ThemeManager.borderColor
            border.width: 1

            Flickable {
                id: tabFlick
                objectName: "cloudSubTabsBar"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: Theme.dp(20)
                anchors.rightMargin: Theme.dp(20)
                height: tabRow.implicitHeight + Theme.dp(4)
                clip: true
                contentWidth: tabRow.implicitWidth
                contentHeight: tabRow.implicitHeight
                flickableDirection: Flickable.HorizontalFlick
                boundsBehavior: Flickable.StopAtBounds
                interactive: contentWidth > width

                Row {
                    id: tabRow
                    height: implicitHeight
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.dp(6)

                    Repeater {
                        model: root.tabLabels

                        Rectangle {
                            id: tabChip
                            required property string modelData
                            required property int index
                            readonly property bool on: root.activeTab === tabChip.index

                            height: Math.max(Theme.dp(28), tabChipText.implicitHeight + Theme.dp(10))
                            width: tabChipText.implicitWidth + Theme.dp(20)
                            radius: height / 2
                            color: tabChip.on ? Theme.zaloBlueLight : ThemeManager.hoverColor

                            Text {
                                id: tabChipText
                                textFormat: Text.PlainText
                                anchors.centerIn: parent
                                text: root.tabText(tabChip.index)
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSmall
                                font.weight: tabChip.on ? Font.DemiBold : Font.Normal
                                color: tabChip.on ? Theme.zaloBlueTonalText : ThemeManager.textColor
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.activeTab = tabChip.index
                            }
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

        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ZKeyList {
                id: cloudList
                onActivated: function(index) { if (index >= 0) root.openCloudItem(root.displayItems[index]); }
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

                section.property: "dayKey"
                section.criteria: ViewSection.FullString
                section.delegate: Item {
                    id: daySection
                    required property string section
                    width: cloudList.width
                    height: root.sortMode <= 1 ? Theme.dp(28) : 0

                    Text {
                        visible: root.sortMode <= 1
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
                           : ((cardHover.hovered || (ListView.isCurrentItem && cloudList.activeFocus))
                              ? ThemeManager.hoverColor : ThemeManager.surfaceColor)
                    border.color: ThemeManager.borderColor
                    border.width: 1
                    HoverHandler { id: cardHover }

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: Theme.dp(10)
                        spacing: Theme.dp(12)

                        Rectangle {
                            width: (itemCard.itemKind === "media" && cloudThumb.shown && cloudThumb.implicitWidth > cloudThumb.implicitHeight * 1.2)
                                   ? Theme.dp(64) : (itemCard.itemKind === "file" ? Theme.dp(40) : Theme.dp(42))
                            height: itemCard.itemKind === "file" ? Theme.dp(48) : Theme.dp(42)
                            radius: Theme.dp(8)
                            color: itemCard.itemKind === "file" || itemCard.itemKind === "bank" ? ThemeManager.hoverClearColor : ThemeManager.hoverColor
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
                                visible: !cloudThumb.shown && itemCard.itemKind !== "bank" && !fileTypeTile.visible
                                name: root.iconForType(itemCard.itemKind)
                                size: 20
                                color: Theme.zaloBlue
                            }

                            Rectangle {
                                id: fileTypeTile
                                anchors.centerIn: parent
                                visible: itemCard.itemKind === "file"
                                width: Theme.dp(40)
                                height: Theme.dp(48)
                                radius: Theme.dp(6)
                                color: root.fileColor(TextUtils.fileExtension(JsonField.str(itemCard.modelData, "title")))

                                Text {
                                    textFormat: Text.PlainText
                                    anchors.centerIn: parent
                                    width: parent.width - Theme.dp(4)
                                    horizontalAlignment: Text.AlignHCenter
                                    text: TextUtils.substring(TextUtils.upper(TextUtils.fileExtension(JsonField.str(itemCard.modelData, "title")) || "file"), 0, 4)
                                    color: "#FFFFFF"
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontTiny
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                }
                            }

                            Item {
                                anchors.centerIn: parent
                                width: Theme.dp(18) * 2.6
                                height: Theme.dp(18)
                                visible: itemCard.itemKind === "bank"

                                BankLogoImage {
                                    id: bankLogo
                                    anchors.fill: parent
                                    bin: JsonField.num(itemCard.modelData, "binBank")
                                    logoHeight: Theme.dp(18)
                                }
                            }

                            ZIcon {
                                visible: itemCard.itemKind === "bank" && !bankLogo.visible
                                anchors.centerIn: parent
                                name: "bank"
                                size: 22
                                color: ThemeManager.accentTonalTextColor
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
                                onClicked: root.openCloudItem(itemCard.modelData)
                            }
                        }
                    }

                    MouseArea {
                        id: itemMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        cursorShape: Qt.PointingHandCursor
                        onClicked: function(mouse) { root.itemClicked(itemCard.modelData, itemCard, mouse); }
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

    ZPopupMenu {
        id: itemMenu
        objectName: "cloudItemMenu"
        contentItem: ColumnLayout {
            spacing: 0

            ZMenuRow {
                objectName: "cloudMenuForward"
                Layout.fillWidth: true
                enabled: root.liveDocs && root.menuCount > 0
                icon: "forward"
                label: root.menuCount > 1
                       ? I18n.t("Chuyển tiếp " + root.menuCount + " tin nhắn", "Forward " + root.menuCount + " messages")
                       : I18n.t("Chuyển tiếp", "Forward")
                onTriggered: { root.forwardMenuTargets(); itemMenu.close(); }
            }

            ZMenuRow {
                objectName: "cloudMenuOpenMessage"
                Layout.fillWidth: true
                visible: root.menuCount === 1
                icon: "chat"
                label: I18n.t("Mở tin nhắn", "Open message")
                onTriggered: { root.openMenuMessage(); itemMenu.close(); }
            }
        }
    }
}
