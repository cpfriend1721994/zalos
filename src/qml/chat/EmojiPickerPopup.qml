pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZSurface {
    id: root
    property bool searchFocused: false
    property bool focusSearch: true
    width: root.parent ? Math.min(Theme.dp(380), root.parent.width - Theme.dp(32)) : Theme.dp(380)
    height: Math.min(root.parent ? root.parent.height - Theme.dp(32) : Theme.dp(420), Theme.dp(420))
    radius: Theme.dp(12)
    clip: true

    signal emojiSelected(string emoji)
    signal stickerSelected(var sticker)
    signal gifSelected(string url)

    property int tab: 0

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
                        color: tabItem.current ? Theme.zaloBlue : ThemeManager.secondaryTextColor
                    }
                    Rectangle {
                        anchors.bottom: tabItem.bottom
                        width: tabItem.width
                        height: 2
                        color: tabItem.current ? Theme.zaloBlue : "transparent"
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

            Timer {
                id: emojiSearchTimer
                interval: 150
                onTriggered: ZaloClient.emojis.search(emojiSearch.text)
            }

            ZTextField {
                id: emojiSearch
                Layout.fillWidth: true
                onActiveFocusChanged: root.searchFocused = emojiSearch.activeFocus
                Component.onDestruction: if (root.searchFocused) root.searchFocused = false
                Keys.onDownPressed: function(event: KeyEvent): void {
                    emojiSectionList.forceActiveFocus();
                    emojiSectionList.moveKey(1, 0);
                    event.accepted = true;
                }
                placeholderText: I18n.t("Tìm biểu tượng (ví dụ: cười, tim, :), cà phê)", "Search emoji (e.g. smile, heart, :), coffee)")
                onTextChanged: {
                    if (text === "") {
                        emojiSearchTimer.stop();
                        ZaloClient.emojis.search("");
                    } else {
                        emojiSearchTimer.restart();
                    }
                }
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

            ZTextField {
                id: stickerSearch
                Layout.fillWidth: true
                onActiveFocusChanged: root.searchFocused = stickerSearch.activeFocus
                Component.onCompleted: if (root.focusSearch) stickerSearch.forceActiveFocus()
                Connections {
                    target: root
                    function onFocusSearchChanged(): void { if (root.focusSearch) stickerSearch.forceActiveFocus(); }
                }
                Component.onDestruction: if (root.searchFocused) root.searchFocused = false
                placeholderText: I18n.t("Tìm sticker (ví dụ: chào, cảm ơn, haha)", "Search stickers (e.g. hello, thanks)")
                onAccepted: {
                    stickerSearchTimer.stop()
                    ZaloClient.stickers.search(TextUtils.trimmed(text))
                }
                onTextChanged: {
                    if (TextUtils.isBlank(text)) {
                        stickerSearchTimer.stop()
                        if (ZaloClient.stickers.searchQuery !== "")
                            ZaloClient.stickers.search("")
                    } else {
                        stickerSearchTimer.restart()
                    }
                }
                Timer {
                    id: stickerSearchTimer
                    interval: 300
                    onTriggered: ZaloClient.stickers.search(TextUtils.trimmed(stickerSearch.text))
                }
            }

            Item {
                id: stickerPane
                Layout.fillWidth: true
                Layout.fillHeight: true
                readonly property bool showingHello: ZaloClient.stickers.searchQuery === ""
                                                     && ZaloClient.stickers.currentCategory === -1
                                                     && ZaloClient.stickers.stickers.length === 0
                                                     && ZaloClient.stickers.helloStickers.length > 0

                function maybeLoadHello(): void {
                    if (root.visible && root.tab === 1
                        && ZaloClient.stickers.searchQuery === ""
                        && ZaloClient.stickers.currentCategory === -1
                        && ZaloClient.stickers.stickers.length === 0) {
                        ZaloClient.stickers.loadHelloStickers();
                    }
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
                    spacing: Theme.dp(6)
                    readonly property int currentCat: ZaloClient.stickers.currentCategory
                    readonly property bool showPackToggle: ZaloClient.stickers.searchQuery === "" && stickerHeader.currentCat > 0
                    readonly property bool isPersonal: stickerHeader.showPackToggle
                                                       && (ZaloClient.stickers.categories.length >= 0)
                                                       && ZaloClient.stickers.isPersonalCategory(stickerHeader.currentCat)
                    readonly property string headerText: ZaloClient.stickers.searchQuery !== ""
                                                       ? I18n.t("Kết quả tìm kiếm", "Search results")
                                                       : (stickerPane.showingHello
                                                          ? I18n.t("Gợi ý", "Suggested")
                                                          : ZaloClient.stickers.currentCategoryName)
                    visible: stickerHeader.headerText !== "" || stickerHeader.showPackToggle

                    ZHint {
                        Layout.fillWidth: true
                        text: stickerHeader.headerText
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }

                    Rectangle {
                        id: packToggleBtn
                        visible: stickerHeader.showPackToggle
                        implicitWidth: packToggleText.implicitWidth + Theme.dp(14)
                        implicitHeight: Theme.dp(22)
                        radius: height / 2
                        color: stickerHeader.isPersonal
                               ? ThemeManager.accentTonalColor
                               : (packToggleMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.inputFillColor)

                        ZText {
                            id: packToggleText
                            anchors.centerIn: parent
                            text: stickerHeader.isPersonal
                                  ? I18n.t("Đã lưu", "Saved")
                                  : I18n.t("+ Lưu bộ", "+ Save")
                            font.pixelSize: Theme.fontCaption
                            font.weight: Font.DemiBold
                            color: stickerHeader.isPersonal ? Theme.zaloBlueTonalText : ThemeManager.textColor
                        }

                        MouseArea {
                            id: packToggleMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: ZaloClient.stickers.togglePersonalCategory(stickerHeader.currentCat)
                        }

                        ZLazyTip {
                            host: packToggleBtn
                            shown: packToggleMouse.containsMouse
                            text: stickerHeader.isPersonal
                                  ? I18n.t("Gỡ khỏi sticker cá nhân", "Remove from personal stickers")
                                  : I18n.t("Lưu vào sticker cá nhân", "Save to personal stickers")
                        }
                    }
                }

                StickerGridModel {
                    id: stickerModel
                    active: true
                    source: stickerPane.showingHello ? ZaloClient.stickers.helloStickers : ZaloClient.stickers.stickers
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
                    delegate: Rectangle {
                        id: cell
                        required property var stickerData
                        width: stickerGrid.cellWidth
                        height: stickerGrid.cellHeight
                        radius: 8
                        color: stickerMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                        ZSticker {
                            anchors.fill: parent
                            anchors.margins: 6
                            info: cell.stickerData
                            playing: stickerMouse.containsMouse
                        }
                        MouseArea {
                            id: stickerMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.stickerSelected(cell.stickerData)
                        }
                    }
                }

                ZEmptyState {
                    anchors.centerIn: parent
                    width: stickerPane.width - 24
                    visible: ZaloClient.stickers.stickers.length === 0 && !stickerPane.showingHello
                    busy: ZaloClient.stickers.loading
                    iconName: "sticker"
                    title: ZaloClient.stickers.loading ? ""
                           : !ZaloClient.isLoggedIn ? I18n.t("Cần kết nối tới Zalo để dùng sticker.", "Connect to Zalo to use stickers.")
                           : ZaloClient.stickers.searchQuery !== "" ? I18n.t("Không tìm thấy sticker phù hợp.", "No matching stickers.")
                           : ZaloClient.stickers.categories.length === 0 ? I18n.t("Nhập từ khóa rồi nhấn Enter để tìm sticker.", "Type a keyword and press Enter.")
                           : I18n.t("Bộ sticker này chưa có gì.", "This pack is empty.")
                }
            }

            ListView {
                id: packBar
                visible: ZaloClient.stickers.categories.length > 0
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(40)
                orientation: ListView.Horizontal
                spacing: Theme.dp(4)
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
                delegate: Rectangle {
                    id: pack
                    required property StickerCategoryView modelData
                    readonly property int packId: pack.modelData ? pack.modelData.packId : -1
                    readonly property string packIconUrl: pack.modelData ? pack.modelData.iconUrl : ""
                    readonly property string packName: pack.modelData ? pack.modelData.name : ""
                    readonly property bool active: ZaloClient.stickers.searchQuery === "" && ZaloClient.stickers.currentCategory === pack.packId
                    property bool reusing: false
                    ListView.onPooled: pack.reusing = true
                    ListView.onReused: pack.reusing = false
                    width: Theme.dp(40)
                    height: Theme.dp(40)
                    radius: Theme.dp(8)
                    color: pack.active ? ThemeManager.selectedColor : (!pack.reusing && packMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor)
                    ZIcon {
                        visible: pack.packId === -1
                        anchors.centerIn: parent
                        name: "clock"
                        size: 20
                        color: pack.active ? Theme.zaloBlue : ThemeManager.iconColor
                    }
                    Image {
                        visible: pack.packId !== -1
                        anchors.fill: parent
                        anchors.margins: 5
                        source: MediaSource.toSource(pack.packIconUrl)
                        asynchronous: true
                        fillMode: Image.PreserveAspectFit
                        sourceSize.width: 64
                    }
                    MouseArea {
                        id: packMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            packBar.savedX = packBar.contentX;
                            stickerSearch.text = "";
                            ZaloClient.stickers.selectCategory(pack.packId);
                        }
                    }
                    ZLazyTip {
                        host: pack
                        shown: !pack.reusing && packMouse.containsMouse && (pack.packName !== "" || pack.packId === -1)
                        text: pack.packId === -1 ? I18n.t("Gần đây", "Recent") : pack.packName
                    }
                }
            }
        }
    }

    Component {
        id: gifTabComp
        ColumnLayout {
            spacing: 8

            ZTextField {
                id: gifSearch
                objectName: "gifSearch"
                Layout.fillWidth: true
                onActiveFocusChanged: root.searchFocused = gifSearch.activeFocus
                Component.onCompleted: if (root.focusSearch) gifSearch.forceActiveFocus()
                Connections {
                    target: root
                    function onFocusSearchChanged(): void { if (root.focusSearch) gifSearch.forceActiveFocus(); }
                }
                Component.onDestruction: if (root.searchFocused) root.searchFocused = false
                placeholderText: I18n.t("Tìm ảnh GIF", "Search GIFs")
                onTextChanged: gifSearchTimer.restart()
                onAccepted: {
                    gifSearchTimer.stop();
                    ZaloClient.gifs.search(TextUtils.trimmed(text));
                }
                Timer {
                    id: gifSearchTimer
                    interval: 400
                    onTriggered: ZaloClient.gifs.search(TextUtils.trimmed(gifSearch.text))
                }
            }

            ListView {
                id: gifCategoryList
                objectName: "gifCategoryList"
                visible: gifCategoryList.count > 0
                Layout.fillWidth: true
                Layout.preferredHeight: visible ? Theme.dp(28) : 0
                orientation: ListView.Horizontal
                spacing: Theme.dp(6)
                clip: true
                reuseItems: true
                boundsBehavior: Flickable.StopAtBounds
                model: ZaloClient.gifs.categories.length
                ZSideWheel { list: gifCategoryList }
                delegate: Rectangle {
                    id: gifCatChip
                    required property int index
                    readonly property string catName: VariantRoles.indexedRoleText(ZaloClient.gifs.categories, gifCatChip.index, "name")
                    readonly property string catEnName: VariantRoles.indexedRoleText(ZaloClient.gifs.categories, gifCatChip.index, "enName")
                    readonly property string catQuery: VariantRoles.indexedRoleText(ZaloClient.gifs.categories, gifCatChip.index, "query")
                    readonly property bool selected: TextUtils.trimmed(gifSearch.text) === gifCatChip.catQuery
                    property bool reusing: false
                    ListView.onPooled: gifCatChip.reusing = true
                    ListView.onReused: gifCatChip.reusing = false
                    height: gifCategoryList.height
                    width: gifCatText.implicitWidth + Theme.dp(20)
                    radius: height / 2
                    color: gifCatChip.selected ? ThemeManager.accentTonalColor
                                               : (!gifCatChip.reusing && gifCatMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.inputFillColor)
                    ZText {
                        id: gifCatText
                        anchors.centerIn: parent
                        text: I18n.currentLanguage === "en" ? gifCatChip.catEnName : gifCatChip.catName
                        font.pixelSize: Theme.fontCaption
                        color: gifCatChip.selected ? Theme.zaloBlueTonalText : ThemeManager.textColor
                    }
                    MouseArea {
                        id: gifCatMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            const next = gifCatChip.selected ? "" : gifCatChip.catQuery;
                            gifSearch.text = next;
                            gifSearchTimer.stop();
                            ZaloClient.gifs.search(next);
                        }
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
                    delegate: Rectangle {
                        id: gifCell
                        required property string preview
                        required property string url
                        width: gifGrid.cellWidth
                        height: gifGrid.cellHeight
                        radius: 8
                        color: gifMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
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
                        MouseArea {
                            id: gifMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.gifSelected(gifCell.url)
                        }
                    }
                }
                ZEmptyState {
                    anchors.centerIn: parent
                    width: gifPane.width - 24
                    visible: ZaloClient.gifs.results.length === 0
                    busy: ZaloClient.gifs.loading
                    iconName: "gif"
                    title: ZaloClient.gifs.loading ? ""
                           : !ZaloClient.isLoggedIn ? I18n.t("Cần kết nối tới Zalo để dùng ảnh GIF.", "Connect to Zalo to use GIFs.")
                           : I18n.t("Không tìm thấy ảnh GIF phù hợp.", "No matching GIFs.")
                }
            }
        }
    }
}
