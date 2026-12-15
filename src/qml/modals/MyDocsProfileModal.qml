pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: root

    property int mediaCount: 0
    property int fileCount: 0
    property int linkCount: 0
    property int mapCount: 0
    property int bankCount: 0
    property real fileBytes: 0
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

        ZText {
            Layout.fillWidth: true
            text: overviewRow.label
            font.pixelSize: Theme.fontCaption
            color: ThemeManager.secondaryTextColor
        }

        ZText {
            text: overviewRow.value
            font.pixelSize: Theme.fontCaption
            font.weight: Font.DemiBold
        }
    }

    function refreshCounts(): void {
        root.mediaCount = ZaloClient.cloudSharedCount("media");
        root.fileCount = ZaloClient.cloudSharedCount("file");
        root.linkCount = ZaloClient.cloudSharedCount("link");
        root.mapCount = ZaloClient.cloudSharedCount("map");
        root.bankCount = ZaloClient.cloudSharedCount("bank");
        root.fileBytes = ZaloClient.cloudSharedFileBytes();
    }

    function formatBytes(bytes: real): string {
        return TextUtils.fileSize(bytes, I18n.currentLanguage === "en");
    }

    function closeModal(): void {
        ZaloClient.ui.showMyDocsProfileModal = false;
    }

    Component.onCompleted: root.refreshCounts()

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
        width: Math.max(0, Math.min(root.width - Theme.dp(32), Theme.dp(396)))
        height: Math.min(root.height - Theme.dp(40), bodyColumn.implicitHeight + Theme.dp(24))
        radius: Theme.radiusLarge
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
        clip: true

        MouseArea { anchors.fill: parent }

        Flickable {
            id: bodyFlick
            anchors.fill: parent
            contentWidth: width
            contentHeight: bodyColumn.implicitHeight + Theme.dp(24)
            clip: true

            ColumnLayout {
                id: bodyColumn
                width: bodyFlick.contentItem.width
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

                    ZText {
                        Layout.fillWidth: true
                        text: I18n.t("Tài liệu của tôi", "My Documents")
                        elide: Text.ElideRight
                        font.pixelSize: Theme.fontSubtitle
                        font.weight: Font.DemiBold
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
                        avatarUrl: ZaloClient.myCloudAvatar !== "" ? ZaloClient.myCloudAvatar : ZaloClient.currentConversationAvatar
                        name: "My Documents"
                    }

                    ZText {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: I18n.t("My Documents", "My Documents")
                        font.pixelSize: Theme.fontTitle
                        font.weight: Font.DemiBold
                    }

                    ZText {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        text: I18n.t("Lưu trữ và truy cập nhanh những nội dung quan trọng của bạn ngay trên Zalo",
                                     "Keep and quickly access your important content on Zalo")
                        color: ThemeManager.secondaryTextColor
                    }
                }

                Rectangle {
                    id: overviewCard
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dp(16)
                    Layout.rightMargin: Theme.dp(16)
                    implicitHeight: overviewColumn.implicitHeight + Theme.dp(24)
                    radius: Theme.radiusMedium
                    color: ThemeManager.inputFillColor

                    ColumnLayout {
                        id: overviewColumn
                        anchors.left: overviewCard.left
                        anchors.right: overviewCard.right
                        anchors.top: overviewCard.top
                        anchors.margins: Theme.dp(12)
                        spacing: Theme.dp(8)

                        ZText {
                            text: I18n.t("Tổng quan", "Overview")
                            font.weight: Font.DemiBold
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

                        ZText {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            text: I18n.t("Dung lượng file đã tải: ", "Downloaded file size: ") + root.formatBytes(root.fileBytes)
                            font.pixelSize: Theme.fontCaption
                            color: ThemeManager.secondaryTextColor
                        }

                        ZText {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            text: I18n.t("Thống kê theo các mục đã tải về máy.", "Counts cover items loaded on this device.")
                            font.pixelSize: Theme.fontCaption
                            color: ThemeManager.secondaryTextColor
                        }
                    }
                }
            }
        }
    }
}
