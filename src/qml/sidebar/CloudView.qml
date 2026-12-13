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
        return "image";
    }

    function openCloudItem(item: var): void {
        const url = JsonField.str(item, "url");
        const title = JsonField.str(item, "title");
        const kind = JsonField.str(item, "itemType");
        if (kind === "link" || kind === "map") {
            if (url !== "") ZaloClient.openLink(url, title);
        } else if (kind === "bank") {
            root.openItemMessage(JsonField.str(item, "msgId"));
        } else {
            ZaloClient.openFileMessage(url, title);
        }
    }

    function itemClicked(item: var, card: Item, mouse: MouseEvent): void {
        const msgId = JsonField.str(item, "msgId");
        if (mouse.button === Qt.RightButton) root.showItemMenu(msgId, card, mouse.x, mouse.y);
        else if (mouse.modifiers & Qt.ControlModifier) ZaloClient.cloudItems.toggleSelected(msgId);
        else root.openCloudItem(item);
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
                            readonly property bool on: ZaloClient.cloudItems.activeTab === tabChip.index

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
                onTextChanged: ZaloClient.cloudItems.searchText = text
            }

            ZComboBox {
                id: sortBox
                model: root.sortLabels
                currentIndex: ZaloClient.cloudItems.sortMode
                onActivated: function(index) { ZaloClient.cloudItems.sortMode = index; }
            }

        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ZKeyList {
                id: cloudList
                onActivated: function(index) { if (index >= 0) root.openCloudItem(ZaloClient.cloudItems.rowAt(index)); }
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

                    Text {
                        visible: ZaloClient.cloudItems.groupedByDay
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: Theme.dp(4)
                        textFormat: Text.PlainText
                        text: TextUtils.dayKeyLabel(daySection.section, I18n.currentLanguage === "en")
                        font.family: Theme.fontFamily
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
                            width: (itemCard.itemType === "media" && cloudThumb.shown && cloudThumb.implicitWidth > cloudThumb.implicitHeight * 1.2)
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
                                source: (itemCard.itemType === "media" || itemCard.itemType === "map") && itemCard.thumb !== ""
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

                                Text {
                                    textFormat: Text.PlainText
                                    anchors.centerIn: parent
                                    width: parent.width - Theme.dp(4)
                                    horizontalAlignment: Text.AlignHCenter
                                    text: TextUtils.substring(TextUtils.upper(TextUtils.fileExtension(itemCard.title) || "file"), 0, 4)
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
                                visible: itemCard.itemType === "media" && itemCard.isVideo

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
                                text: itemCard.label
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
                                    text: itemCard.timeText
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontCaption
                                    color: ThemeManager.secondaryTextColor
                                }
                                Text {
                                    textFormat: Text.PlainText
                                    visible: itemCard.fileSize > 0
                                    text: "• " + root.formatFileSize(itemCard.fileSize)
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
                                name: root.iconForType(itemCard.itemType)
                                size: 16
                                color: ThemeManager.secondaryTextColor
                            }

                            MouseArea {
                                id: actionMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.openCloudItem(ZaloClient.cloudItems.rowAt(itemCard.index))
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
                        onPressAndHold: function(mouse) {
                            if (!InputActivity.touchActive) return;
                            itemMouse.held = true;
                            root.showItemMenu(itemCard.msgId, itemCard, mouse.x, mouse.y);
                        }
                        onClicked: function(mouse) {
                            if (!itemMouse.held) root.itemClicked(ZaloClient.cloudItems.rowAt(itemCard.index), itemCard, mouse);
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
        }
    }
}
