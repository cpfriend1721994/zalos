pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    color: ThemeManager.chatBackgroundColor

    readonly property list<string> tabLabels: [
        I18n.t("Tất cả", "All"),
        I18n.t("Ảnh", "Photos"),
        I18n.t("Video", "Videos"),
        I18n.t("File", "Files"),
        I18n.t("Link", "Links"),
        I18n.t("Tin nhắn thoại", "Voice messages"),
        I18n.t("Bản đồ", "Map"),
        I18n.t("Ngân hàng", "Bank")
    ]
    readonly property list<string> sortLabels: [
        I18n.t("Mới nhất", "Newest"),
        I18n.t("Cũ nhất", "Oldest"),
        I18n.t("Tên (A–Z)", "Name (A–Z)"),
        I18n.t("Dung lượng (lớn nhất)", "Size (largest)"),
        I18n.t("Dung lượng (nhỏ nhất)", "Size (smallest)")
    ]
    property list<string> pendingDeleteIds: []

    signal messageRequested()

    readonly property bool liveDocs: ZaloClient.currentConversationId !== ""
                                     && ZaloClient.currentConversationId === ZaloClient.myCloudId

    function tabText(index: int): string {
        return root.tabLabels[index] + " (" + ZaloClient.cloudItems.tabCounts[index] + ")";
    }

    function showItemMenu(msgId: string, card: Item, mx: real, my: real): void {
        ZaloClient.cloudItems.prepareMenu(msgId);
        const menu = root.ensureItemMenu();
        PopupPlacement.placeMenuAtItem(menu, card, root, mx, my);
        menu.open();
    }

    function forwardMenuTargets(): void {
        if (!root.liveDocs || ZaloClient.cloudItems.menuCount === 0) return;
        ZaloClient.openForwardModalMulti(ZaloClient.cloudItems.menuTargets);
    }

    function openItemMessage(msgId: string): void {
        root.messageRequested();
        if (msgId !== "") ZaloClient.openMessageFromSearch(ZaloClient.currentConversationId, msgId);
    }

    function requestDelete(ids: list<string>): void {
        if (ids.length === 0 || ZaloClient.myCloudId === "") return;
        root.pendingDeleteIds = ids;
        root.ensureDeleteDialog().open();
    }

    function confirmDelete(): void {
        ZaloClient.removal.deleteCloudItems(root.pendingDeleteIds);
        ZaloClient.cloudItems.clearSelection();
        root.pendingDeleteIds = [];
    }

    function selectMenuTarget(): void {
        if (ZaloClient.cloudItems.menuCount === 1) ZaloClient.cloudItems.toggleSelected(ZaloClient.cloudItems.menuTargets[0]);
    }

    function openMenuMessage(): void {
        root.openItemMessage(ZaloClient.cloudItems.menuCount === 1 ? ZaloClient.cloudItems.menuTargets[0] : "");
    }

    Component.onCompleted: ZaloClient.cloudItems.reset()

    Connections {
        target: ZaloClient.cloudItems
        function onLinkPicked(url: string, title: string): void { ZaloClient.links.openLink(url, title); }
        function onFilePicked(url: string, title: string): void { ZaloClient.files.open(url, title); }
        function onMessagePicked(msgId: string): void { root.openItemMessage(msgId); }
    }

    Connections {
        target: ZaloClient
        function onCurrentConversationChanged(): void { ZaloClient.cloudItems.refresh(); }
        function onSyncStateChanged(): void {
            if (!ZaloClient.isSyncing) ZaloClient.cloudItems.refresh();
        }
        function onHistoryLoadingChanged(): void {
            if (!ZaloClient.isLoadingHistory) ZaloClient.cloudItems.refresh();
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            id: tabBarFrame
            objectName: "cloudSubTabsFrame"
            Layout.fillWidth: true
            Layout.preferredHeight: tabFlick.height + Theme.dp(20)
            color: ThemeManager.pinBarColor

            Flickable {
                id: tabFlick
                objectName: "cloudSubTabsBar"
                anchors.left: tabBarFrame.left
                anchors.right: tabBarFrame.right
                anchors.verticalCenter: tabBarFrame.verticalCenter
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
                    anchors.verticalCenter: tabFlick.contentItem.verticalCenter
                    spacing: Theme.dp(6)

                    Repeater {
                        model: root.tabLabels

                        ZButton {
                            id: tabChip
                            required property string modelData
                            required property int index
                            variant: "chipFlat"
                            active: ZaloClient.cloudItems.activeTab === tabChip.index
                            text: root.tabText(tabChip.index)
                            onClicked: ZaloClient.cloudItems.activeTab = tabChip.index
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

            ZSearchField {
                id: searchField
                Layout.fillWidth: true
                showIcon: false
                text: ZaloClient.cloudItems.searchText
                placeholderText: I18n.t("Tìm theo tên hoặc liên kết", "Search by name or link")
                onSearchRequested: function(query: string): void { ZaloClient.cloudItems.searchText = query; }
            }

            ZComboBox {
                id: sortBox
                model: root.sortLabels
                currentIndex: ZaloClient.cloudItems.sortMode
                onActivated: function(index: int) { ZaloClient.cloudItems.sortMode = index; }
            }

        }

        RowLayout {
            objectName: "cloudSelectionBar"
            Layout.fillWidth: true
            Layout.leftMargin: Theme.dp(20)
            Layout.rightMargin: Theme.dp(20)
            Layout.topMargin: Theme.dp(8)
            visible: ZaloClient.cloudItems.selectedCount > 0
            spacing: Theme.dp(10)

            ZText {
                Layout.fillWidth: true
                text: I18n.t("Đã chọn %1 mục", "%1 selected").arg(ZaloClient.cloudItems.selectedCount)
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            ZButton {
                objectName: "cloudClearSelection"
                variant: "secondary"
                text: I18n.t("Bỏ chọn", "Clear selection")
                onClicked: ZaloClient.cloudItems.clearSelection()
            }

            ZButton {
                objectName: "cloudDeleteSelected"
                variant: "danger"
                iconName: "trash"
                enabled: ZaloClient.myCloudId !== ""
                text: I18n.t("Xóa %1 mục", "Delete %1 items").arg(ZaloClient.cloudItems.selectedCount)
                onClicked: root.requestDelete(ZaloClient.cloudItems.selectedIds)
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ZKeyList {
                id: cloudList
                onActivated: function(index: int) { ZaloClient.cloudItems.open(index); }
                ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                anchors.bottomMargin: 16
                anchors.topMargin: 4
                clip: true
                reuseItems: true
                cacheBuffer: Theme.dp(240)
                spacing: 8
                visible: ZaloClient.cloudItems.count > 0

                model: ZaloClient.cloudItems

                section.property: "dayKey"
                section.criteria: ViewSection.FullString
                section.delegate: Item {
                    id: daySection
                    required property string section
                    width: cloudList.width
                    height: ZaloClient.cloudItems.groupedByDay ? Theme.dp(28) : 0

                    ZText {
                        visible: ZaloClient.cloudItems.groupedByDay
                        anchors.left: daySection.left
                        anchors.verticalCenter: daySection.verticalCenter
                        anchors.leftMargin: Theme.dp(4)
                        text: TextUtils.dayKeyLabel(daySection.section, I18n.currentLanguage === "en")
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.DemiBold
                        color: ThemeManager.secondaryTextColor
                    }
                }

                delegate: TileRowItem {
                    id: itemCard
                    required property string msgId
                    required property string title
                    required property string thumb
                    required property real fileSize
                    required property int binBank
                    required property string label
                    required property int index
                    required itemType
                    required timeText
                    required picked
                    readonly property bool isBank: itemCard.itemType === "bank"
                    readonly property bool hasThumb: itemCard.thumb !== "" && (itemCard.itemType === "media"
                                                     || itemCard.itemType === "video" || itemCard.itemType === "map")

                    width: cloudList.width
                    height: Theme.dp(62)
                    card: true
                    headline: itemCard.label
                    detail: itemCard.fileSize > 0 ? "• " + TextUtils.fileSize(itemCard.fileSize, I18n.currentLanguage === "en") : ""
                    fileExt: itemCard.itemType === "file" ? TextUtils.fileExtension(itemCard.title) : ""
                    highlighted: itemCard.ListView.isCurrentItem && cloudList.activeFocus
                    pictureShown: picture.item !== null && (picture.item as Item).visible
                    onClicked: ZaloClient.cloudItems.click(itemCard.index)
                    onPickRequested: ZaloClient.cloudItems.toggleSelected(itemCard.msgId)
                    onMenuRequested: function(mx: real, my: real): void { root.showItemMenu(itemCard.msgId, itemCard, mx, my); }

                    Loader {
                        id: picture
                        x: Theme.dp(10)
                        anchors.verticalCenter: itemCard.verticalCenter
                        width: Theme.dp(42)
                        height: itemCard.isBank ? Theme.dp(18) : Theme.dp(42)
                        active: itemCard.isBank || itemCard.hasThumb
                        sourceComponent: itemCard.isBank ? bankLogo : thumbnail
                    }

                    Component {
                        id: thumbnail
                        Image {
                            visible: status === Image.Ready
                            source: MediaSource.toSource(itemCard.thumb)
                            sourceSize.width: 84
                            sourceSize.height: 84
                            asynchronous: true
                            fillMode: Image.PreserveAspectCrop
                        }
                    }

                    Component {
                        id: bankLogo
                        BankLogoImage {
                            bin: itemCard.binBank
                            logoHeight: Theme.dp(18)
                        }
                    }
                }
            }

            ZEmptyState {
                id: cloudEmptyState
                readonly property bool loadingNow: ZaloClient.isSyncing || ZaloClient.isLoadingHistory
                readonly property bool filtered: ZaloClient.cloudItems.sourceCount > 0
                anchors.centerIn: parent
                width: Math.min(root.width - 40, 320)
                visible: ZaloClient.cloudItems.count === 0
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

    function ensureItemMenu(): ZPopupMenu { return itemMenuLazy.ensure() as ZPopupMenu; }
    function ensureDeleteDialog(): ZConfirmDialog { return deleteDialogLazy.ensure() as ZConfirmDialog; }

    LazyPopup {
        id: itemMenuLazy
        ZPopupMenu {
            id: itemMenu
            objectName: "cloudItemMenu"
            contentItem: ColumnLayout {
                spacing: 0

                ZMenuRow {
                    objectName: "cloudMenuForward"
                    Layout.fillWidth: true
                    enabled: root.liveDocs && ZaloClient.cloudItems.menuCount > 0
                    icon: "forward"
                    label: ZaloClient.cloudItems.menuCount > 1
                           ? I18n.t("Chuyển tiếp " + ZaloClient.cloudItems.menuCount + " tin nhắn", "Forward " + ZaloClient.cloudItems.menuCount + " messages")
                           : I18n.t("Chuyển tiếp", "Forward")
                    onTriggered: { root.forwardMenuTargets(); itemMenu.close(); }
                }

                ZMenuRow {
                    objectName: "cloudMenuOpenMessage"
                    Layout.fillWidth: true
                    visible: ZaloClient.cloudItems.menuCount === 1
                    icon: "chat"
                    label: I18n.t("Mở tin nhắn", "Open message")
                    onTriggered: { root.openMenuMessage(); itemMenu.close(); }
                }

                ZMenuRow {
                    objectName: "cloudMenuSelect"
                    Layout.fillWidth: true
                    visible: ZaloClient.cloudItems.menuCount === 1 && ZaloClient.cloudItems.selectedCount === 0
                    icon: "check"
                    label: I18n.t("Chọn nhiều", "Select multiple")
                    onTriggered: { root.selectMenuTarget(); itemMenu.close(); }
                }

                ZMenuRow {
                    objectName: "cloudMenuDelete"
                    Layout.fillWidth: true
                    enabled: ZaloClient.myCloudId !== "" && ZaloClient.cloudItems.menuCount > 0
                    icon: "trash"
                    danger: true
                    label: ZaloClient.cloudItems.menuCount > 1
                           ? I18n.t("Xóa %1 mục", "Delete %1 items").arg(ZaloClient.cloudItems.menuCount)
                           : I18n.t("Xóa", "Delete")
                    onTriggered: { itemMenu.close(); root.requestDelete(ZaloClient.cloudItems.menuTargets); }
                }
            }
        }
    }

    LazyPopup {
        id: deleteDialogLazy
        ZConfirmDialog {
            objectName: "cloudDeleteDialog"
            danger: true
            title: I18n.t("Xóa %1 mục khỏi Tài liệu của tôi?", "Delete %1 items from My Documents?").arg(root.pendingDeleteIds.length)
            message: I18n.t("Thao tác này chỉ xóa ở phía bạn.", "This only deletes them on your side.")
            okText: I18n.t("Xóa", "Delete")

            onAccepted: root.confirmDelete()
            onRejected: root.pendingDeleteIds = []
        }
    }
}
