pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    color: ThemeManager.chatBackgroundColor

    signal messageRequested()

    CloudPage { id: page }

    function showItemMenu(msgId: string, card: Item, mx: real, my: real): void {
        ZaloClient.cloudItems.prepareMenu(msgId);
        const menu = root.ensureItemMenu();
        PopupPlacement.placeMenuAtItem(menu, card, root, mx, my);
        menu.open();
    }

    function openItemMessage(msgId: string): void {
        root.messageRequested();
        if (msgId !== "") ZaloClient.openMessageFromSearch(ZaloClient.currentConversationId, msgId);
    }

    function requestDelete(ids: list<string>): void {
        if (ZaloClient.myCloudId !== "") Confirm.deleteCloudItems(ids);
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
            Layout.preferredHeight: tabFlick.height + Theme.dp20
            color: ThemeManager.pinBarColor

            TabStrip {
                id: tabFlick
                objectName: "cloudSubTabsBar"
                anchors.left: tabBarFrame.left
                anchors.right: tabBarFrame.right
                anchors.verticalCenter: tabBarFrame.verticalCenter
                anchors.leftMargin: Theme.dp20
                anchors.rightMargin: Theme.dp20
                spacing: Theme.dp6

                Repeater {
                    model: page

                    ZButton {
                        id: tabChip
                        required property string label
                        required property int index
                        variant: "chipFlat"
                        active: ZaloClient.cloudItems.activeTab === tabChip.index
                        text: tabChip.label
                        onClicked: ZaloClient.cloudItems.activeTab = tabChip.index
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.dp20
            Layout.rightMargin: Theme.dp20
            Layout.topMargin: Theme.dp10
            spacing: Theme.dp10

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
                model: page.sorts
                currentIndex: ZaloClient.cloudItems.sortMode
                onActivated: function(index: int) { ZaloClient.cloudItems.sortMode = index; }
            }

        }

        RowLayout {
            objectName: "cloudSelectionBar"
            Layout.fillWidth: true
            Layout.leftMargin: Theme.dp20
            Layout.rightMargin: Theme.dp20
            Layout.topMargin: Theme.dp8
            visible: ZaloClient.cloudItems.selectedCount > 0
            spacing: Theme.dp10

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
                    height: ZaloClient.cloudItems.groupedByDay ? Theme.dp28 : 0

                    ZCaption {
                        visible: ZaloClient.cloudItems.groupedByDay
                        anchors.left: daySection.left
                        anchors.verticalCenter: daySection.verticalCenter
                        anchors.leftMargin: Theme.dp4
                        text: TextUtils.dayKeyLabel(daySection.section, I18n.currentLanguage === "en")
                        font.weight: Font.DemiBold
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
                        x: Theme.dp10
                        anchors.verticalCenter: itemCard.verticalCenter
                        width: Theme.dp(42)
                        height: itemCard.isBank ? Theme.dp18 : Theme.dp(42)
                        active: itemCard.isBank || itemCard.hasThumb
                        sourceComponent: itemCard.isBank ? bankLogo : thumbnail
                    }

                    Component {
                        id: thumbnail
                        Image {
                            visible: status === Image.Ready
                            source: TextUtils.mediaSourceUrl(itemCard.thumb)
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
                            logoHeight: Theme.dp18
                        }
                    }
                }
            }

            ZEmptyState {
                anchors.centerIn: parent
                width: Math.min(root.width - 40, 320)
                visible: ZaloClient.cloudItems.count === 0
                busy: page.loading
                iconName: "my_docs"
                title: page.emptyTitle
                subtitle: page.emptyHint
                actionText: page.emptyAction
                onActionTriggered: ZaloClient.openMyCloud()
            }
        }
    }

    function ensureItemMenu(): ZPopupMenu { return itemMenuLazy.ensure() as ZPopupMenu; }

    LazyPopup {
        id: itemMenuLazy
        ZPopupMenu {
            id: itemMenu
            objectName: "cloudItemMenu"
            contentItem: ColumnLayout {
                spacing: 0

                ZActionRows {
                    owner: itemMenu
                    actions: ShellMenuModel {
                        menu: ShellMenuModel.CloudItem
                        onMessageRequested: function(msgId: string): void { root.openItemMessage(msgId); }
                    }
                }
            }
        }
    }
}
