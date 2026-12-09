pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    color: ThemeManager.chatBackgroundColor

    property int activeTab: 0
    readonly property list<var> tabs: [
        I18n.t("Tất cả", "All"),
        I18n.t("Tài liệu", "Documents"),
        I18n.t("Ảnh & Video", "Photos & Videos"),
        I18n.t("Liên kết", "Links")
    ]

    property list<var> cloudItems: []

    function tabKind(idx: int): string {
        if (idx === 1) return "file";
        if (idx === 2) return "media";
        if (idx === 3) return "link";
        return "all";
    }

    function refresh(): void {
        root.cloudItems = ZaloClient.cloudSharedItems(root.tabKind(root.activeTab));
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
        var d = new Date(ts);
        return Qt.formatDateTime(d, "dd/MM/yyyy HH:mm");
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
            Layout.preferredHeight: Theme.dp(44)
            color: ThemeManager.surfaceColor
            border.color: ThemeManager.borderColor
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(20)
                spacing: Theme.dp(10)

                Repeater {
                    model: root.tabs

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
                            text: tabChip.modelData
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

                Item { Layout.fillWidth: true }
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
                        text: root.cloudItems.length + " " + I18n.t("mục", "items")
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

            ListView {
                id: cloudList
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
                visible: root.cloudItems.length > 0

                model: root.cloudItems

                delegate: Rectangle {
                    id: itemCard
                    required property var modelData
                    required property int index
                    property bool reusing: false
                    ListView.onPooled: itemCard.reusing = true
                    ListView.onReused: itemCard.reusing = false

                    width: cloudList.width
                    height: Theme.dp(62)
                    radius: Theme.dp(10)
                    color: itemMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.surfaceColor
                    border.color: ThemeManager.borderColor
                    border.width: 1
                    Behavior on color { enabled: !itemCard.reusing; ColorAnimation { duration: 120 } }

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: Theme.dp(10)
                        spacing: Theme.dp(12)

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
                                source: JsonField.str(itemCard.modelData, "itemType") === "media" && JsonField.str(itemCard.modelData, "thumb").length > 0
                                        ? MediaSource.toSource(JsonField.str(itemCard.modelData, "thumb")) : ""
                                sourceSize.width: 84
                                sourceSize.height: 84
                                asynchronous: true
                                fillMode: Image.PreserveAspectCrop
                            }

                            ZIcon {
                                anchors.centerIn: parent
                                visible: !cloudThumb.shown
                                name: JsonField.str(itemCard.modelData, "itemType") === "file" ? "file"
                                      : (JsonField.str(itemCard.modelData, "itemType") === "link" ? "link" : "image")
                                size: 20
                                color: Theme.zaloBlue
                            }

                            Rectangle {
                                anchors.centerIn: parent
                                width: Theme.dp(22)
                                height: Theme.dp(22)
                                radius: width / 2
                                color: "#99000000"
                                visible: JsonField.str(itemCard.modelData, "itemType") === "media" && JsonField.flag(itemCard.modelData, "isVideo")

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
                                name: JsonField.str(itemCard.modelData, "itemType") === "link" ? "link" : "file"
                                size: 16
                                color: ThemeManager.secondaryTextColor
                            }

                            MouseArea {
                                id: actionMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (JsonField.str(itemCard.modelData, "itemType") === "link") {
                                        ZaloClient.openLink(JsonField.str(itemCard.modelData, "url"), JsonField.str(itemCard.modelData, "title"));
                                    } else {
                                        ZaloClient.openFileMessage(JsonField.str(itemCard.modelData, "url"), JsonField.str(itemCard.modelData, "title"));
                                    }
                                }
                            }
                        }
                    }

                    MouseArea {
                        id: itemMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (JsonField.str(itemCard.modelData, "itemType") === "link") {
                                ZaloClient.openLink(JsonField.str(itemCard.modelData, "url"), JsonField.str(itemCard.modelData, "title"));
                            } else {
                                ZaloClient.openFileMessage(JsonField.str(itemCard.modelData, "url"), JsonField.str(itemCard.modelData, "title"));
                            }
                        }
                    }
                }
            }

            ZEmptyState {
                id: cloudEmptyState
                readonly property bool loadingNow: ZaloClient.isSyncing || ZaloClient.isLoadingHistory
                anchors.centerIn: parent
                width: Math.min(root.width - 40, 320)
                visible: root.cloudItems.length === 0
                busy: cloudEmptyState.loadingNow
                iconName: "my_docs"
                title: cloudEmptyState.loadingNow
                       ? I18n.t("Đang tải Tài liệu của tôi…", "Loading My Documents…")
                       : I18n.t("Chưa có dữ liệu trong Tài liệu của tôi", "My Documents is empty")
                subtitle: cloudEmptyState.loadingNow ? ""
                          : I18n.t("Gửi hình ảnh, tài liệu hoặc liên kết vào Tài liệu của tôi để lưu trữ và truy cập mọi lúc.",
                                   "Send photos, files, or links to My Documents to access them anytime.")
                actionText: cloudEmptyState.loadingNow ? "" : I18n.t("Mở hội thoại Tài liệu của tôi", "Open My Documents chat")
                onActionTriggered: ZaloClient.openMyCloud()
            }
        }
    }
}
