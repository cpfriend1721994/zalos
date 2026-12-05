pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    readonly property bool windowShowing: UiWindow.showing
    width: parent ? Math.min(Theme.dp(380), parent.width - Theme.dp(32)) : Theme.dp(380)
    height: Math.min(parent ? parent.height - Theme.dp(32) : Theme.dp(420), Theme.dp(420))
    radius: Theme.dp(12)
    color: ThemeManager.surfaceColor
    border.color: ThemeManager.borderColor
    border.width: 1
    clip: true

    signal emojiSelected(string emoji)
    signal stickerSelected(var sticker)
    signal gifSelected(string url)

    property int tab: 0

    Component.onCompleted: {
        if (ZaloClient.emojis.searchQuery.length > 0) ZaloClient.emojis.search("");
        if (ZaloClient.stickers.searchQuery.length > 0) ZaloClient.stickers.search("");
        if (ZaloClient.gifKeyword().length > 0) ZaloClient.loadGifs("");
    }

    onVisibleChanged: {
        if (!visible) return;
        if (root.tab === 0) emojiSectionList.positionViewAtBeginning();
        else if (root.tab === 1) ZaloClient.stickers.load();
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 16

            Repeater {
                model: [I18n.t("Biểu tượng cảm xúc", "Emoji"), I18n.t("Sticker", "Sticker"), I18n.t("GIF", "GIF")]
                Item {
                    id: tabItem
                    required property int index
                    required property string modelData
                    readonly property bool current: root.tab === tabItem.index
                    implicitWidth: tabLabel.implicitWidth
                    implicitHeight: 28

                    Text {
                        textFormat: Text.PlainText
                        id: tabLabel
                        anchors.centerIn: parent
                        text: tabItem.modelData
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        font.weight: tabItem.current ? Font.DemiBold : Font.Normal
                        color: tabItem.current ? Theme.zaloBlue : ThemeManager.secondaryTextColor
                    }
                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: 2
                        color: tabItem.current ? Theme.zaloBlue : "transparent"
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.tab = tabItem.index;
                            if (tabItem.index === 1) {
                                ZaloClient.stickers.load();
                                stickerSearch.forceActiveFocus();
                            } else if (tabItem.index === 2) {
                                if (ZaloClient.gifResults.length === 0) ZaloClient.loadGifs(gifSearch.text.trim());
                                gifSearch.forceActiveFocus();
                            }
                        }
                    }
                }
            }
            Item { Layout.fillWidth: true }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: ThemeManager.borderColor
        }

        Timer {
            id: emojiSearchTimer
            interval: 150
            onTriggered: ZaloClient.emojis.search(emojiSearch.text)
        }

        ZTextField {
            id: emojiSearch
            visible: root.tab === 0
            Layout.fillWidth: true
            placeholderText: I18n.t("Tìm biểu tượng (ví dụ: cười, tim, :), cà phê)", "Search emoji (e.g. smile, heart, :), coffee)")
            onTextChanged: {
                if (text.length === 0) {
                    emojiSearchTimer.stop();
                    ZaloClient.emojis.search("");
                } else {
                    emojiSearchTimer.restart();
                }
            }
        }

        Item {
            id: emojiListContainer
            visible: root.tab === 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            readonly property int columns: Math.max(6, Math.floor((width - 8) / 42))
            readonly property int cellSize: Math.floor((width - 8) / columns)

            ListView {
                id: emojiSectionList
                anchors.fill: parent
                clip: true
                spacing: 0
                cacheBuffer: 80
                reuseItems: true
                model: ZaloClient.emojis.flatRows(emojiListContainer.columns, ZaloClient.emojis.revision)
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                property string hoveredCode: ""

                delegate: Item {
                    id: rowDelegate
                    required property var modelData
                    readonly property bool isHeader: Boolean(rowDelegate.modelData.isHeader)
                    readonly property string nameVi: rowDelegate.modelData.nameVi || ""
                    readonly property string nameEn: rowDelegate.modelData.nameEn || ""
                    readonly property var rowItems: rowDelegate.modelData.items || []
                    width: ListView.view ? ListView.view.width - 8 : emojiListContainer.width - 8
                    height: isHeader ? 24 : 40

                    Text {
                        textFormat: Text.PlainText
                        visible: rowDelegate.isHeader
                        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; bottomMargin: 2 }
                        text: I18n.t(rowDelegate.nameVi, rowDelegate.nameEn)
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.DemiBold
                        color: ThemeManager.secondaryTextColor
                        elide: Text.ElideRight
                    }

                    Row {
                        visible: !rowDelegate.isHeader
                        anchors.fill: parent

                        Repeater {
                            model: rowDelegate.isHeader ? 0 : rowDelegate.rowItems.length
                            delegate: Rectangle {
                                id: emojiCell
                                required property int index
                                readonly property var cellData: rowDelegate.rowItems[emojiCell.index] || ({})
                                readonly property string glyph: emojiCell.cellData.glyph || ""
                                readonly property string code: emojiCell.cellData.code || ""
                                readonly property string insertText: emojiCell.cellData.insert || emojiCell.glyph
                                readonly property string icon: emojiCell.cellData.icon || ""
                                width: emojiListContainer.cellSize
                                height: Theme.dp(40)
                                radius: Theme.dp(8)
                                color: emojiMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor

                                Text {
                                    textFormat: Text.PlainText
                                    visible: emojiCell.icon.length === 0
                                    anchors.centerIn: parent
                                    text: emojiCell.glyph
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontEmojiPicker
                                }
                                Image {
                                    readonly property int iconPx: Math.round(Theme.fontEmojiPicker * 0.9)
                                    visible: emojiCell.icon.length > 0
                                    anchors.centerIn: parent
                                    width: iconPx
                                    height: iconPx
                                    source: visible ? "image://icon/" + emojiCell.icon + "/" + iconPx : ""
                                    sourceSize: Qt.size(iconPx, iconPx)
                                }
                                MouseArea {
                                    id: emojiMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onEntered: emojiSectionList.hoveredCode = emojiCell.code
                                    onExited: if (emojiSectionList.hoveredCode === emojiCell.code) emojiSectionList.hoveredCode = ""
                                    onClicked: {
                                        ZaloClient.emojis.recordRecent(emojiCell.insertText);
                                        root.emojiSelected(emojiCell.insertText);
                                    }
                                }
                            }
                        }
                    }
                }
                ZTip {
                    shown: hoveredCode.length > 0
                    text: hoveredCode
                }
            }

            Text {
                anchors.centerIn: parent
                width: parent.width - 24
                visible: ZaloClient.emojis.sections.length === 0
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: I18n.t("Không tìm thấy biểu tượng phù hợp.", "No matching emoji.")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }
        }

        ZTextField {
            id: gifSearch
            objectName: "gifSearch"
            visible: root.tab === 2
            Layout.fillWidth: true
            placeholderText: I18n.t("Tìm ảnh GIF", "Search GIFs")
            onTextChanged: gifSearchTimer.restart()
            onAccepted: {
                gifSearchTimer.stop();
                ZaloClient.loadGifs(text.trim());
            }
            Timer {
                id: gifSearchTimer
                interval: 400
                onTriggered: ZaloClient.loadGifs(gifSearch.text.trim())
            }
        }

        Item {
            visible: root.tab === 2
            Layout.fillWidth: true
            Layout.fillHeight: true

            GridView {
                id: gifGrid
                objectName: "gifGrid"
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                anchors.fill: parent
                clip: true
                cacheBuffer: 200
                cellWidth: Math.floor(width / 2)
                cellHeight: Math.floor(cellWidth * 0.75)
                model: root.tab === 2 ? ZaloClient.gifResults : 0
                delegate: Rectangle {
                    id: gifCell
                    required property var modelData
                    width: GridView.view.cellWidth
                    height: GridView.view.cellHeight
                    radius: 8
                    color: gifMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    readonly property bool inView: gifCell.y + gifCell.height > gifGrid.contentY
                                                   && gifCell.y < gifGrid.contentY + gifGrid.height
                    AnimatedImage {
                        anchors.fill: parent
                        anchors.margins: 4
                        source: gifCell.modelData.preview
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        cache: false
                        playing: gifCell.inView && root.visible && root.tab === 2 && root.windowShowing
                    }
                    MouseArea {
                        id: gifMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.gifSelected(gifCell.modelData.url)
                    }
                }
            }
            ZBusyIndicator {
                anchors.centerIn: parent
                visible: ZaloClient.gifLoading && ZaloClient.gifResults.length === 0
                running: visible && root.windowShowing
            }
            Text {
                textFormat: Text.PlainText
                anchors.centerIn: parent
                width: parent.width - 24
                visible: !ZaloClient.gifLoading && ZaloClient.gifResults.length === 0
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: !ZaloClient.isLoggedIn ? I18n.t("Cần kết nối tới Zalo để dùng ảnh GIF.", "Connect to Zalo to use GIFs.")
                                             : I18n.t("Không tìm thấy ảnh GIF phù hợp.", "No matching GIFs.")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }
        }

        ZTextField {
            id: stickerSearch
            visible: root.tab === 1
            Layout.fillWidth: true
            placeholderText: I18n.t("Tìm sticker (ví dụ: chào, cảm ơn, haha)", "Search stickers (e.g. hello, thanks)")
            onAccepted: {
                stickerSearchTimer.stop()
                ZaloClient.stickers.search(text.trim())
            }
            onTextChanged: {
                if (text.trim().length === 0) {
                    stickerSearchTimer.stop()
                    if (ZaloClient.stickers.searchQuery.length > 0)
                        ZaloClient.stickers.search("")
                } else {
                    stickerSearchTimer.restart()
                }
            }
            Timer {
                id: stickerSearchTimer
                interval: 300
                onTriggered: ZaloClient.stickers.search(stickerSearch.text.trim())
            }
        }

        Item {
            visible: root.tab === 1
            Layout.fillWidth: true
            Layout.fillHeight: true

            Text {
                textFormat: Text.PlainText
                id: stickerHeader
                anchors { left: parent.left; right: parent.right; top: parent.top }
                visible: text.length > 0
                text: ZaloClient.stickers.searchQuery.length > 0
                      ? I18n.t("Kết quả tìm kiếm", "Search results")
                      : ZaloClient.stickers.currentCategoryName
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                font.weight: Font.DemiBold
                color: ThemeManager.secondaryTextColor
                elide: Text.ElideRight
            }

            GridView {
                id: stickerGrid
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                anchors {
                    left: parent.left
                    right: parent.right
                    top: stickerHeader.visible ? stickerHeader.bottom : parent.top
                    topMargin: stickerHeader.visible ? 4 : 0
                    bottom: parent.bottom
                }
                clip: true
                cacheBuffer: 120
                cellWidth: Math.floor(width / Math.max(3, Math.floor(width / 84)))
                cellHeight: cellWidth
                model: ZaloClient.stickers.stickers
                delegate: Rectangle {
                    id: cell
                    required property var modelData
                    width: GridView.view.cellWidth
                    height: GridView.view.cellHeight
                    radius: 8
                    color: stickerMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    ZSticker {
                        anchors.fill: parent
                        anchors.margins: 6
                        info: cell.modelData
                        playing: stickerMouse.containsMouse
                    }
                    MouseArea {
                        id: stickerMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.stickerSelected(cell.modelData)
                    }
                }
            }

            ZBusyIndicator {
                anchors.centerIn: parent
                visible: ZaloClient.stickers.loading && ZaloClient.stickers.stickers.length === 0
                running: visible && root.windowShowing
            }
            Text {
                textFormat: Text.PlainText
                anchors.centerIn: parent
                width: parent.width - 24
                visible: !ZaloClient.stickers.loading && ZaloClient.stickers.stickers.length === 0
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: !ZaloClient.isLoggedIn ? I18n.t("Cần kết nối tới Zalo để dùng sticker.", "Connect to Zalo to use stickers.")
                      : ZaloClient.stickers.searchQuery.length > 0 ? I18n.t("Không tìm thấy sticker phù hợp.", "No matching stickers.")
                      : ZaloClient.stickers.categories.length === 0 ? I18n.t("Nhập từ khóa rồi nhấn Enter để tìm sticker.", "Type a keyword and press Enter.")
                      : I18n.t("Bộ sticker này chưa có gì.", "This pack is empty.")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }
        }

        ListView {
            id: packBar
            visible: root.tab === 1 && ZaloClient.stickers.categories.length > 0
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(40)
            orientation: ListView.Horizontal
            spacing: Theme.dp(4)
            clip: true
            model: ZaloClient.stickers.categories
            delegate: Rectangle {
                id: pack
                required property var modelData
                readonly property int packId: pack.modelData.id !== undefined ? pack.modelData.id : -1
                readonly property string packIconUrl: pack.modelData.iconUrl || ""
                readonly property string packName: pack.modelData.name || ""
                readonly property bool active: ZaloClient.stickers.searchQuery.length === 0 && ZaloClient.stickers.currentCategory === pack.packId
                width: Theme.dp(40)
                height: Theme.dp(40)
                radius: Theme.dp(8)
                color: pack.active ? ThemeManager.selectedColor : (packMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor)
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
                        stickerSearch.text = "";
                        ZaloClient.stickers.selectCategory(pack.packId);
                    }
                }
                ZTip {
                    shown: packMouse.containsMouse && (pack.packName.length > 0 || pack.packId === -1)
                    text: pack.packId === -1 ? I18n.t("Gần đây", "Recent") : pack.packName
                }
            }
        }
    }
}
