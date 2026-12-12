pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: root

    property list<var> items: []

    readonly property int mediaCount: root.countOf("media")
    readonly property int fileCount: root.countOf("file")
    readonly property int linkCount: root.countOf("link")
    readonly property int mapCount: root.countOf("map")
    readonly property int bankCount: root.countOf("bank")
    readonly property real fileBytes: root.sumFileBytes()
    readonly property list<var> overviewRows: [
        { label: I18n.t("Ảnh & video", "Photos & videos"), value: root.mediaCount },
        { label: I18n.t("File", "Files"), value: root.fileCount },
        { label: I18n.t("Liên kết", "Links"), value: root.linkCount },
        { label: I18n.t("Bản đồ", "Map"), value: root.mapCount },
        { label: I18n.t("Ngân hàng", "Bank"), value: root.bankCount }
    ]

    component OverviewRow: RowLayout {
        id: overviewRow
        property string label: ""
        property int value: 0
        Layout.fillWidth: true

        Text {
            Layout.fillWidth: true
            textFormat: Text.PlainText
            text: overviewRow.label
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            color: ThemeManager.secondaryTextColor
        }

        Text {
            textFormat: Text.PlainText
            text: String(overviewRow.value)
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            font.weight: Font.DemiBold
            color: ThemeManager.textColor
        }
    }

    function countOf(kind: string): int {
        let n = 0;
        for (let i = 0; i < root.items.length; ++i) {
            if (JsonField.str(root.items[i], "itemType") === kind) n += 1;
        }
        return n;
    }

    function sumFileBytes(): real {
        let total = 0;
        for (let i = 0; i < root.items.length; ++i) {
            if (JsonField.str(root.items[i], "itemType") === "file") total += JsonField.num(root.items[i], "fileSize");
        }
        return total;
    }

    function formatBytes(bytes: real): string {
        return TextUtils.fileSize(bytes, I18n.currentLanguage === "en");
    }

    function closeModal(): void {
        ZaloClient.ui.showMyDocsProfileModal = false;
    }

    Component.onCompleted: root.items = ZaloClient.cloudSharedItems("all")

    Rectangle {
        anchors.fill: parent
        color: "#66000000"

        MouseArea {
            anchors.fill: parent
            onClicked: root.closeModal()
        }
    }

    Rectangle {
        id: card
        anchors.centerIn: parent
        width: Math.max(0, Math.min(parent.width - Theme.dp(32), Theme.dp(396)))
        height: Math.min(parent.height - Theme.dp(40), bodyColumn.implicitHeight + Theme.dp(24))
        radius: Theme.radiusLarge
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
        clip: true

        MouseArea { anchors.fill: parent }

        Flickable {
            anchors.fill: parent
            contentWidth: width
            contentHeight: bodyColumn.implicitHeight + Theme.dp(24)
            clip: true

            ColumnLayout {
                id: bodyColumn
                width: parent.width
                spacing: Theme.dp(16)

                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dp(12)
                    Layout.rightMargin: Theme.dp(12)
                    Layout.topMargin: Theme.dp(12)
                    spacing: Theme.dp(8)

                    ZIconButton {
                        iconName: "arrow_left"
                        tooltip: I18n.t("Đóng", "Close")
                        onClicked: root.closeModal()
                    }

                    Text {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: I18n.t("Tài liệu của tôi", "My Documents")
                        elide: Text.ElideRight
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSubtitle
                        font.weight: Font.DemiBold
                        color: ThemeManager.textColor
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dp(24)
                    Layout.rightMargin: Theme.dp(24)
                    spacing: Theme.dp(10)

                    ZAvatar {
                        Layout.alignment: Qt.AlignHCenter
                        size: 84
                        name: "My Documents"
                    }

                    Text {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        textFormat: Text.PlainText
                        text: I18n.t("My Documents", "My Documents")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontTitle
                        font.weight: Font.DemiBold
                        color: ThemeManager.textColor
                    }

                    Text {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        text: I18n.t("Lưu trữ và truy cập nhanh những nội dung quan trọng của bạn ngay trên Zalo",
                                     "Keep and quickly access your important content on Zalo")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        color: ThemeManager.secondaryTextColor
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dp(16)
                    Layout.rightMargin: Theme.dp(16)
                    implicitHeight: overviewColumn.implicitHeight + Theme.dp(24)
                    radius: Theme.radiusMedium
                    color: ThemeManager.inputFillColor

                    ColumnLayout {
                        id: overviewColumn
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: Theme.dp(12)
                        spacing: Theme.dp(8)

                        Text {
                            textFormat: Text.PlainText
                            text: I18n.t("Tổng quan", "Overview")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            font.weight: Font.DemiBold
                            color: ThemeManager.textColor
                        }

                        OverviewRow {
                            label: I18n.t("Ảnh & video", "Photos & videos")
                            value: root.mediaCount
                        }

                        OverviewRow {
                            label: I18n.t("File", "Files")
                            value: root.fileCount
                        }

                        OverviewRow {
                            label: I18n.t("Liên kết", "Links")
                            value: root.linkCount
                        }

                        OverviewRow {
                            label: I18n.t("Bản đồ", "Map")
                            value: root.mapCount
                        }

                        OverviewRow {
                            label: I18n.t("Ngân hàng", "Bank")
                            value: root.bankCount
                        }

                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            textFormat: Text.PlainText
                            text: I18n.t("Dung lượng file đã tải: ", "Downloaded file size: ") + root.formatBytes(root.fileBytes)
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontCaption
                            color: ThemeManager.secondaryTextColor
                        }

                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            textFormat: Text.PlainText
                            text: I18n.t("Thống kê theo các mục đã tải về máy.", "Counts cover items loaded on this device.")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontCaption
                            color: ThemeManager.secondaryTextColor
                        }
                    }
                }
            }
        }
    }
}
