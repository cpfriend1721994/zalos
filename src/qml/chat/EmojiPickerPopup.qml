pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZSurface {
    id: root
    property bool searchFocused: false
    property bool focusSearch: true
    width: root.parent ? Math.min(Theme.dp(380), root.parent.width - Theme.dp32) : Theme.dp(380)
    height: Math.min(root.parent ? root.parent.height - Theme.dp32 : Theme.dp(420), Theme.dp(420))
    radius: Theme.dp12
    clip: true

    signal emojiSelected(string emoji)
    signal stickerSelected(var sticker)
    signal gifSelected(string url)

    property int tab: 0

    MediaPickerState { id: picker }

    component PickerSearch: ZTextField {
        id: search
        property alias delay: searchTimer.interval
        property bool focusOnOpen: true
        property bool clearsAtOnce: true
        signal searchRequested()
        function stop(): void { searchTimer.stop(); }
        function takeFocus(): void { if (search.focusOnOpen && root.focusSearch) search.forceActiveFocus(); }
        Layout.fillWidth: true
        onActiveFocusChanged: root.searchFocused = search.activeFocus
        onTextChanged: {
            searchTimer.restart();
            if (!search.clearsAtOnce || !TextUtils.isBlank(search.text)) return;
            searchTimer.stop();
            search.searchRequested();
        }
        Component.onCompleted: search.takeFocus()
        Component.onDestruction: if (root.searchFocused) root.searchFocused = false
        Connections {
            target: root
            function onFocusSearchChanged(): void { search.takeFocus(); }
        }
        Timer {
            id: searchTimer
            onTriggered: search.searchRequested()
        }
    }

    function tabTitle(index: int): string {
        switch (index) {
        case 0: return I18n.t("Biểu tượng cảm xúc", "Emoji");
        case 1: return I18n.t("Sticker", "Sticker");
        default: return I18n.t("GIF", "GIF");
        }
    }

    Component.onCompleted: {
        if (ZaloClient.emojis.searchQuery !== "") ZaloClient.emojis.search("");
        if (ZaloClient.stickers.searchQuery !== "") ZaloClient.stickers.search("");
        if (ZaloClient.gifs.keyword() !== "") ZaloClient.gifs.search("");
    }

    onVisibleChanged: {
        if (!visible) return;
        if (root.tab === 1) {
            ZaloClient.stickers.load();
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 16

            Repeater {
                model: 3
                Item {
                    id: tabItem
                    required property int index
                    readonly property string title: root.tabTitle(tabItem.index)
                    readonly property bool current: root.tab === tabItem.index
                    implicitWidth: tabLabel.implicitWidth
                    implicitHeight: 28

                    ZText {
                        id: tabLabel
                        anchors.centerIn: parent
                        text: tabItem.title
                        font.weight: tabItem.current ? Font.DemiBold : Font.Normal
                        color: tabItem.current ? Theme.linkColor : ThemeManager.secondaryTextColor
                    }
                    Rectangle {
                        anchors.bottom: tabItem.bottom
                        width: tabItem.width
                        height: 2
                        color: tabItem.current ? Theme.linkColor : "transparent"
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.focusSearch = true;
                            root.tab = tabItem.index;
                            if (tabItem.index === 1) {
                                ZaloClient.stickers.load();
                            } else if (tabItem.index === 2) {
                                if (ZaloClient.gifs.results.length === 0) ZaloClient.gifs.search("");
                            }
                        }
                    }
                }
            }
            Item { Layout.fillWidth: true }
        }

        ZDivider {}

        Loader {
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: root.tab === 0 ? emojiTabComp : (root.tab === 1 ? stickerTabComp : gifTabComp)
        }
    }

    Component {
        id: emojiTabComp
        ColumnLayout {
            spacing: 8

            PickerSearch {
                id: emojiSearch
                delay: 150
                focusOnOpen: false
                Keys.onDownPressed: function(event: KeyEvent): void {
                    emojiSectionList.forceActiveFocus();
                    emojiSectionList.moveKey(1, 0);
                    event.accepted = true;
                }
                placeholderText: I18n.t("Tìm biểu tượng (ví dụ: cười, tim, :), cà phê)", "Search emoji (e.g. smile, heart, :), coffee)")
                onSearchRequested: ZaloClient.emojis.search(emojiSearch.text)
            }

            Item {
                id: emojiListContainer
                Layout.fillWidth: true
                Layout.fillHeight: true
                readonly property int columns: Math.max(6, Math.floor((width - 8) / 42))
                readonly property int cellSize: Math.floor((width - 8) / columns)

                EmojiRowModel {
                    id: emojiRows
                    catalog: ZaloClient.emojis
                    columns: emojiListContainer.columns
                }

                ListView {
                    id: emojiSectionList
                    anchors.fill: parent
                    clip: true
                    spacing: 0
                    cacheBuffer: 80
                    reuseItems: true
                    model: emojiRows
                    ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
                    property string hoveredCode: ""
                    activeFocusOnTab: true
                    TapHandler {
                        gesturePolicy: TapHandler.ReleaseWithinBounds
                        onTapped: emojiSectionList.forceActiveFocus()
                    }
                    function moveKey(rowStep: int, colStep: int): void {
                        if (emojiRows.moveKey(rowStep, colStep)) emojiSectionList.positionViewAtIndex(emojiRows.keyRow, ListView.Contain);
                    }
                    function pickCurrent(): void {
                        if (emojiRows.keyRow < 0) return;
                        const text = emojiRows.insertTextAt(emojiRows.keyRow, emojiRows.keyCol);
                        if (text === "") return;
                        ZaloClient.emojis.recordRecent(text);
                        root.emojiSelected(text);
                    }
                    Keys.onUpPressed: function(event: KeyEvent): void { emojiSectionList.moveKey(-1, 0); event.accepted = true; }
                    Keys.onDownPressed: function(event: KeyEvent): void { emojiSectionList.moveKey(1, 0); event.accepted = true; }
                    Keys.onLeftPressed: function(event: KeyEvent): void { emojiSectionList.moveKey(0, -1); event.accepted = true; }
                    Keys.onRightPressed: function(event: KeyEvent): void { emojiSectionList.moveKey(0, 1); event.accepted = true; }
                    Keys.onReturnPressed: function(event: KeyEvent): void { emojiSectionList.pickCurrent(); event.accepted = true; }
                    Keys.onEnterPressed: function(event: KeyEvent): void { emojiSectionList.pickCurrent(); event.accepted = true; }
                    Keys.onSpacePressed: function(event: KeyEvent): void { emojiSectionList.pickCurrent(); event.accepted = true; }

                    delegate: Item {
                        id: rowDelegate
                        required property bool isHeader
                        required property string nameVi
                        required property string nameEn
                        required property int index
                        width: ListView.view ? ListView.view.width - 8 : emojiListContainer.width - 8
                        height: rowDelegate.isHeader ? 24 : 40
                        ListView.onPooled: {
                            if (emojiRow.hoveredCode !== "" && emojiSectionList.hoveredCode === emojiRow.hoveredCode) emojiSectionList.hoveredCode = "";
                            emojiRow.clearHover();
                        }

                        EmojiRowItem {
                            id: emojiRow
                            anchors.fill: parent
                            isHeader: rowDelegate.isHeader
                            headerText: rowDelegate.isHeader ? I18n.t(rowDelegate.nameVi, rowDelegate.nameEn) : ""
                            glyphs: rowDelegate.isHeader ? [] : emojiRows.glyphsAt(rowDelegate.index)
                            codes: rowDelegate.isHeader ? [] : emojiRows.codesAt(rowDelegate.index)
                            icons: rowDelegate.isHeader ? [] : emojiRows.iconsAt(rowDelegate.index)
                            inserts: rowDelegate.isHeader ? [] : emojiRows.insertsAt(rowDelegate.index)
                            cellSize: emojiListContainer.cellSize
                            emojiPixelSize: Math.round(Theme.fontEmojiPicker)
                            focusCol: (!rowDelegate.isHeader && rowDelegate.index === emojiRows.keyRow && emojiSectionList.activeFocus) ? emojiRows.keyCol : -1
                            onHoveredColChanged: emojiSectionList.hoveredCode = emojiRow.hoveredCode
                            onPicked: function(insertText: string): void {
                                ZaloClient.emojis.recordRecent(insertText);
                                root.emojiSelected(insertText);
                            }
                        }
                    }
                    ZLazyTip {
                        host: emojiSectionList
                        shown: emojiSectionList.hoveredCode !== ""
                        text: emojiSectionList.hoveredCode
                    }
                }

                ZEmptyState {
                    anchors.centerIn: parent
                    width: emojiListContainer.width - 24
                    visible: emojiRows.empty
                    iconName: "search"
                    title: I18n.t("Không tìm thấy biểu tượng phù hợp.", "No matching emoji.")
                }
            }

            Connections {
                target: root
                function onVisibleChanged(): void {
                    if (root.visible) emojiSectionList.positionViewAtBeginning();
                }
            }
        }
    }

    Component {
        id: stickerTabComp
        ColumnLayout {
            spacing: 8

            StickerCategoryList {
                id: stickerCategories
                source: ZaloClient.stickers.categories
            }

            PickerSearch {
                id: stickerSearch
                delay: 300
                placeholderText: I18n.t("Tìm sticker (ví dụ: chào, cảm ơn, haha)", "Search stickers (e.g. hello, thanks)")
                onAccepted: {
                    stickerSearch.stop();
                    ZaloClient.stickers.search(stickerSearch.text);
                }
                onSearchRequested: {
                    if (ZaloClient.stickers.searchQuery !== "" || !TextUtils.isBlank(stickerSearch.text))
                        ZaloClient.stickers.search(stickerSearch.text);
                }
            }

            Item {
                id: stickerPane
                Layout.fillWidth: true
                Layout.fillHeight: true

                function maybeLoadHello(): void {
                    if (root.visible && root.tab === 1) picker.loadHello();
                }

                Component.onCompleted: stickerPane.maybeLoadHello()

                Connections {
                    target: root
                    function onVisibleChanged(): void {
                        if (root.visible) stickerPane.maybeLoadHello();
                    }
                }

                Connections {
                    target: ZaloClient.stickers
                    function onStickersChanged(): void { stickerPane.maybeLoadHello(); }
                }

                RowLayout {
                    id: stickerHeader
                    anchors { left: stickerPane.left; right: stickerPane.right; top: stickerPane.top }
                    spacing: Theme.dp6
                    visible: picker.stickerHeader !== "" || ZaloClient.stickers.packToggleShown

                    ZHint {
                        Layout.fillWidth: true
                        text: picker.stickerHeader
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }

                    ZTile {
                        id: packToggle
                        objectName: "stickerPackToggle"
                        visible: ZaloClient.stickers.packToggleShown
                        Layout.preferredHeight: Theme.dp22
                        radius: packToggle.height / 2
                        leftInset: Theme.dp(7)
                        rightInset: Theme.dp(7)
                        selected: ZaloClient.stickers.packSaved
                        color: ThemeManager.inputFillColor
                        hoverColor: ThemeManager.hoverColor
                        selectedColor: ThemeManager.accentTonalColor
                        selectedTextColor: Theme.zaloBlueTonalText
                        text: picker.packText
                        fontPx: Theme.fontCaption
                        fontWeight: Font.DemiBold
                        tooltip: picker.packTip
                        tooltipDelay: 0
                        onClicked: ZaloClient.stickers.togglePersonalCategory(ZaloClient.stickers.currentCategory)
                    }
                }

                StickerGridModel {
                    id: stickerModel
                    active: true
                    source: picker.showingHello ? ZaloClient.stickers.helloStickers : ZaloClient.stickers.stickers
                }

                GridView {
                    id: stickerGrid
                    ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
                    anchors {
                        left: stickerPane.left
                        right: stickerPane.right
                        top: stickerHeader.visible ? stickerHeader.bottom : stickerPane.top
                        topMargin: stickerHeader.visible ? 4 : 0
                        bottom: stickerPane.bottom
                    }
                    clip: true
                    reuseItems: true
                    cacheBuffer: 120
                    cellWidth: Math.floor(width / Math.max(3, Math.floor(width / 84)))
                    cellHeight: cellWidth
                    model: stickerModel
                    delegate: ZTile {
                        id: cell
                        required property var stickerData
                        width: stickerGrid.cellWidth
                        height: stickerGrid.cellHeight
                        radius: 8
                        onClicked: root.stickerSelected(cell.stickerData)
                        ZSticker {
                            anchors.fill: parent
                            anchors.margins: 6
                            info: cell.stickerData
                            playing: cell.hovered
                        }
                    }
                }

                ZEmptyState {
                    anchors.centerIn: parent
                    width: stickerPane.width - 24
                    visible: ZaloClient.stickers.stickers.length === 0 && !picker.showingHello
                    busy: ZaloClient.stickers.loading
                    iconName: "sticker"
                    title: picker.stickerEmpty
                }
            }

            ListView {
                id: packBar
                visible: ZaloClient.stickers.categories.length > 0
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp40
                orientation: ListView.Horizontal
                spacing: Theme.dp4
                clip: true
                reuseItems: true
                model: stickerCategories.categories
                ZSideWheel { list: packBar; onScrolled: function(contentX: real): void { packBar.savedX = contentX; } }
                property real savedX: 0
                onContentXChanged: {
                    if (packBar.moving || packBar.dragging) packBar.savedX = packBar.contentX;
                }
                Timer {
                    id: packBarRestoreTimer
                    interval: 0
                    onTriggered: {
                        const maxX = Math.max(0, packBar.contentWidth - packBar.width);
                        packBar.contentX = Math.min(packBar.savedX, maxX);
                    }
                }
                Connections {
                    target: ZaloClient.stickers
                    function onCategoriesChanged(): void {
                        if (packBar.savedX > 0) packBarRestoreTimer.restart();
                    }
                }
                delegate: ZTile {
                    id: pack
                    required property StickerCategoryView modelData
                    readonly property int packId: pack.modelData ? pack.modelData.packId : -1
                    readonly property string packIconUrl: pack.modelData ? pack.modelData.iconUrl : ""
                    readonly property string packName: pack.modelData ? pack.modelData.name : ""
                    selected: ZaloClient.stickers.searchQuery === "" && ZaloClient.stickers.currentCategory === pack.packId
                    ListView.onPooled: pack.reusing = true
                    ListView.onReused: pack.reusing = false
                    width: Theme.dp40
                    height: Theme.dp40
                    radius: Theme.dp8
                    iconName: pack.packId === -1 ? "clock" : ""
                    iconSize: 20
                    iconColor: pack.selected ? Theme.linkColor : ThemeManager.iconColor
                    tooltip: pack.packId === -1 ? I18n.t("Gần đây", "Recent") : pack.packName
                    tooltipDelay: 0
                    onClicked: {
                        packBar.savedX = packBar.contentX;
                        stickerSearch.text = "";
                        ZaloClient.stickers.selectCategory(pack.packId);
                    }
                    Image {
                        visible: pack.packId !== -1
                        anchors.fill: parent
                        anchors.margins: 5
                        source: TextUtils.mediaSourceUrl(pack.packIconUrl)
                        asynchronous: true
                        fillMode: Image.PreserveAspectFit
                        sourceSize.width: 64
                    }
                }
            }
        }
    }

    Component {
        id: gifTabComp
        ColumnLayout {
            spacing: 8

            PickerSearch {
                id: gifSearch
                objectName: "gifSearch"
                delay: 400
                clearsAtOnce: false
                placeholderText: I18n.t("Tìm ảnh GIF", "Search GIFs")
                onAccepted: {
                    gifSearch.stop();
                    gifSearch.searchRequested();
                }
                onSearchRequested: ZaloClient.gifs.search(TextUtils.trimmed(gifSearch.text))
            }

            ListView {
                id: gifCategoryList
                objectName: "gifCategoryList"
                visible: gifCategoryList.count > 0
                Layout.fillWidth: true
                Layout.preferredHeight: visible ? Theme.dp28 : 0
                orientation: ListView.Horizontal
                spacing: Theme.dp6
                clip: true
                reuseItems: true
                boundsBehavior: Flickable.StopAtBounds
                model: ZaloClient.gifs.categories.length
                ZSideWheel { list: gifCategoryList }
                delegate: ZTile {
                    id: gifCatChip
                    required property int index
                    readonly property string catName: VariantRoles.indexedRoleText(ZaloClient.gifs.categories, gifCatChip.index, "name")
                    readonly property string catEnName: VariantRoles.indexedRoleText(ZaloClient.gifs.categories, gifCatChip.index, "enName")
                    readonly property string catQuery: VariantRoles.indexedRoleText(ZaloClient.gifs.categories, gifCatChip.index, "query")
                    ListView.onPooled: gifCatChip.reusing = true
                    ListView.onReused: gifCatChip.reusing = false
                    height: gifCategoryList.height
                    width: gifCatChip.implicitWidth
                    leftInset: Theme.dp10
                    rightInset: Theme.dp10
                    radius: height / 2
                    selected: TextUtils.trimmed(gifSearch.text) === gifCatChip.catQuery
                    color: ThemeManager.inputFillColor
                    hoverColor: ThemeManager.hoverColor
                    selectedColor: ThemeManager.accentTonalColor
                    selectedTextColor: Theme.zaloBlueTonalText
                    text: I18n.currentLanguage === "en" ? gifCatChip.catEnName : gifCatChip.catName
                    fontPx: Theme.fontCaption
                    onClicked: {
                        const next = gifCatChip.selected ? "" : gifCatChip.catQuery;
                        gifSearch.text = next;
                        gifSearch.stop();
                        ZaloClient.gifs.search(next);
                    }
                }
            }

            Item {
                id: gifPane
                Component.onCompleted: ZaloClient.gifs.loadCategories()
                Layout.fillWidth: true
                Layout.fillHeight: true

                GifGridModel {
                    id: gifModel
                    active: true
                    source: ZaloClient.gifs.results
                }

                GridView {
                    id: gifGrid
                    objectName: "gifGrid"
                    ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
                    anchors.fill: parent
                    clip: true
                    reuseItems: true
                    cacheBuffer: 200
                    cellWidth: Math.floor(width / 2)
                    cellHeight: Math.floor(cellWidth * 0.75)
                    model: gifModel
                    delegate: ZTile {
                        id: gifCell
                        required property string preview
                        required property string url
                        width: gifGrid.cellWidth
                        height: gifGrid.cellHeight
                        radius: 8
                        onClicked: root.gifSelected(gifCell.url)
                        readonly property bool inView: gifCell.y + gifCell.height > gifGrid.contentY
                                                       && gifCell.y < gifGrid.contentY + gifGrid.height
                        AnimatedImage {
                            anchors.fill: parent
                            anchors.margins: 4
                            source: gifCell.preview
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            cache: false
                            playing: gifCell.inView && root.visible && root.tab === 2 && UiWindow.showing
                        }
                    }
                }
                ZEmptyState {
                    anchors.centerIn: parent
                    width: gifPane.width - 24
                    visible: ZaloClient.gifs.results.length === 0
                    busy: ZaloClient.gifs.loading
                    iconName: "gif"
                    title: picker.gifEmpty
                }
            }
        }
    }
}
