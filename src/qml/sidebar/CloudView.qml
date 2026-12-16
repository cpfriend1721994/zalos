pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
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

    function formatFileSize(bytes: real): string {
        return TextUtils.fileSize(bytes, I18n.currentLanguage === "en");
    }

    function iconForType(kind: string): string {
        if (kind === "file") return "file";
        if (kind === "link") return "link";
        if (kind === "map") return "map_google";
        if (kind === "bank") return "bank";
        if (kind === "video") return "video";
        if (kind === "voice") return "mic";
        return "image";
    }

    CloudItemView {
        id: cloudPick
    }

    function openCloudItem(index: int): void {
        cloudPick.source = ZaloClient.cloudItems.rowAt(index);
        const url = cloudPick.url;
        const title = cloudPick.title;
        const kind = cloudPick.itemType;
        if (kind === "link" || kind === "map") {
            if (url !== "") ZaloClient.openLink(url, title);
        } else if (kind === "bank") {
            root.openItemMessage(cloudPick.msgId);
        } else {
            ZaloClient.openFileMessage(url, title);
        }
    }

    function itemClicked(index: int, card: Item, mouse: MouseEvent): void {
        cloudPick.source = ZaloClient.cloudItems.rowAt(index);
        const msgId = cloudPick.msgId;
        if (mouse.button === Qt.RightButton) root.showItemMenu(msgId, card, mouse.x, mouse.y);
        else if ((mouse.modifiers & Qt.ControlModifier) !== 0 || ZaloClient.cloudItems.selectedCount > 0) ZaloClient.cloudItems.toggleSelected(msgId);
        else root.openCloudItem(index);
    }

    function showItemMenu(msgId: string, card: Item, mx: real, my: real): void {
        ZaloClient.cloudItems.prepareMenu(msgId);
        const p = card.mapToItem(root, mx, my);
        itemMenu.x = Math.max(8, Math.min(p.x, root.width - itemMenu.width - 8));
        itemMenu.y = Math.max(8, Math.min(p.y, root.height - itemMenu.height - 8));
        itemMenu.open();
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
        deleteDialog.open();
    }

    function confirmDelete(): void {
        ZaloClient.deleteCloudItems(root.pendingDeleteIds);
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
            Layout.fillWidth: true
            Layout.preferredHeight: tabFlick.height + Theme.dp(20)
            color: ThemeManager.surfaceColor
            border.color: ThemeManager.borderColor
            border.width: 1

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

                        Rectangle {
                            id: tabChip
                            required property string modelData
                            required property int index
                            readonly property bool on: ZaloClient.cloudItems.activeTab === tabChip.index

                            height: Math.max(Theme.dp(28), tabChipText.implicitHeight + Theme.dp(10))
                            width: tabChipText.implicitWidth + Theme.dp(20)
                            radius: height / 2
                            color: tabChip.on ? Theme.zaloBlueLight : ThemeManager.hoverColor

                            ZText {
                                id: tabChipText
                                anchors.centerIn: parent
                                text: root.tabText(tabChip.index)
                                font.pixelSize: Theme.fontSmall
                                font.weight: tabChip.on ? Font.DemiBold : Font.Normal
                                color: tabChip.on ? Theme.zaloBlueTonalText : ThemeManager.textColor
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: ZaloClient.cloudItems.activeTab = tabChip.index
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
                text: ZaloClient.cloudItems.searchText
                placeholderText: I18n.t("Tìm theo tên hoặc liên kết", "Search by name or link")
                onTextChanged: {
                    if (searchField.text === "") {
                        searchDebounce.stop();
                        ZaloClient.cloudItems.searchText = "";
                    } else {
                        searchDebounce.restart();
                    }
                }

                Timer {
                    id: searchDebounce
                    interval: 150
                    onTriggered: ZaloClient.cloudItems.searchText = searchField.text
                }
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
                onActivated: function(index: int) { if (index >= 0) root.openCloudItem(index); }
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

                delegate: Rectangle {
                    id: itemCard
                    required property string msgId
                    required property string itemType
                    required property string title
                    required property string url
                    required property string thumb
                    required property bool isVideo
                    required property real fileSize
                    required property int binBank
                    required property string label
                    required property string timeText
                    required property bool picked
                    required property int index
                    property bool reusing: false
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
                            width: ((itemCard.itemType === "media" || itemCard.itemType === "video") && cloudThumb.shown && cloudThumb.implicitWidth > cloudThumb.implicitHeight * 1.2)
                                   ? Theme.dp(64) : (itemCard.itemType === "file" ? Theme.dp(40) : Theme.dp(42))
                            height: itemCard.itemType === "file" ? Theme.dp(48) : Theme.dp(42)
                            radius: Theme.dp(8)
                            color: itemCard.itemType === "file" || itemCard.itemType === "bank" ? ThemeManager.hoverClearColor : ThemeManager.hoverColor
                            clip: true

                            Image {
                                id: cloudThumb
                                anchors.fill: parent
                                readonly property string sourceText: TextUtils.urlText(source)
                                readonly property bool shown: status === Image.Ready && sourceText !== ""
                                visible: shown
                                source: (itemCard.itemType === "media" || itemCard.itemType === "video" || itemCard.itemType === "map") && itemCard.thumb !== ""
                                        ? MediaSource.toSource(itemCard.thumb) : ""
                                sourceSize.width: 84
                                sourceSize.height: 84
                                asynchronous: true
                                fillMode: Image.PreserveAspectCrop
                            }

                            ZIcon {
                                anchors.centerIn: parent
                                visible: !cloudThumb.shown && itemCard.itemType !== "bank" && !fileTypeTile.visible
                                name: root.iconForType(itemCard.itemType)
                                size: 20
                                color: Theme.zaloBlue
                            }

                            Rectangle {
                                id: fileTypeTile
                                anchors.centerIn: parent
                                visible: itemCard.itemType === "file"
                                width: Theme.dp(40)
                                height: Theme.dp(48)
                                radius: Theme.dp(6)
                                color: Theme.fileTypeColor(TextUtils.fileExtension(itemCard.title))

                                ZText {
                                    anchors.centerIn: parent
                                    width: fileTypeTile.width - Theme.dp(4)
                                    horizontalAlignment: Text.AlignHCenter
                                    text: TextUtils.substring(TextUtils.upper(TextUtils.fileExtension(itemCard.title) || "file"), 0, 4)
                                    color: "#FFFFFF"
                                    font.pixelSize: Theme.fontTiny
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                }
                            }

                            Item {
                                anchors.centerIn: parent
                                width: Theme.dp(18) * 2.6
                                height: Theme.dp(18)
                                visible: itemCard.itemType === "bank"

                                BankLogoImage {
                                    id: bankLogo
                                    anchors.fill: parent
                                    bin: itemCard.binBank
                                    logoHeight: Theme.dp(18)
                                }
                            }

                            ZIcon {
                                visible: itemCard.itemType === "bank" && !bankLogo.visible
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
                                visible: itemCard.itemType === "video"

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

                            ZText {
                                Layout.fillWidth: true
                                text: itemCard.label
                                font.weight: Font.DemiBold
                                elide: Text.ElideMiddle
                            }

                            RowLayout {
                                spacing: 8
                                ZText {
                                    text: itemCard.timeText
                                    font.pixelSize: Theme.fontCaption
                                    color: ThemeManager.secondaryTextColor
                                }
                                ZText {
                                    visible: itemCard.fileSize > 0
                                    text: "• " + root.formatFileSize(itemCard.fileSize)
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
                                name: root.iconForType(itemCard.itemType)
                                size: 16
                                color: ThemeManager.secondaryTextColor
                            }

                            MouseArea {
                                id: actionMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.openCloudItem(itemCard.index)
                            }
                        }
                    }

                    MouseArea {
                        id: itemMouse
                        property bool held: false
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        cursorShape: Qt.PointingHandCursor
                        onPressed: { itemMouse.held = false; }
                        onPressAndHold: function(mouse: MouseEvent) {
                            if (!InputActivity.touchActive) return;
                            itemMouse.held = true;
                            root.showItemMenu(itemCard.msgId, itemCard, mouse.x, mouse.y);
                        }
                        onClicked: function(mouse: MouseEvent) {
                            if (!itemMouse.held) root.itemClicked(itemCard.index, itemCard, mouse);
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

    ZConfirmDialog {
        id: deleteDialog
        objectName: "cloudDeleteDialog"
        danger: true
        title: I18n.t("Xóa %1 mục khỏi Tài liệu của tôi?", "Delete %1 items from My Documents?").arg(root.pendingDeleteIds.length)
        okText: I18n.t("Xóa", "Delete")

        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Thao tác này chỉ xóa ở phía bạn.", "This only deletes them on your side.")
        }

        onAccepted: root.confirmDelete()
        onRejected: root.pendingDeleteIds = []
    }
}
