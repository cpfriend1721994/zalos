pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: previews
    required property ConversationInfoView info
    signal sectionRequested(string section)
    signal openViewerRequested(string msgId)
    spacing: Theme.dp(4)

    component PreviewRow: Rectangle {
        id: previewRow
        required property string title
        required property string url
        property color textColor: ThemeManager.textColor
        property bool elideEnd: false
        signal opened()
        Layout.fillWidth: true
        implicitHeight: Theme.dp(28)
        radius: Theme.radiusSmall
        color: rowMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor

        MouseArea {
            id: rowMouse
            anchors.fill: previewRow
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: previewRow.opened()
        }

        ZText {
            anchors.left: previewRow.left
            anchors.right: previewRow.right
            anchors.verticalCenter: previewRow.verticalCenter
            anchors.leftMargin: Theme.dp(6)
            anchors.rightMargin: Theme.dp(6)
            text: TextUtils.flattenLines(previewRow.title)
            maximumLineCount: 1
            elide: previewRow.elideEnd ? Text.ElideRight : Text.ElideMiddle
            font.pixelSize: Theme.fontSmall
            color: previewRow.textColor
        }
    }

    InfoSectionHeader {
        objectName: "infoSectionMedia"
        iconName: "image"
        title: I18n.t("Ảnh/Video", "Photos/Videos")
        count: previews.info.sharedMediaCount
        onActivated: previews.sectionRequested("media")
    }
    GridLayout {
        visible: previews.info.sharedMediaCount > 0
        Layout.fillWidth: true
        Layout.leftMargin: Theme.dp(4)
        Layout.rightMargin: Theme.dp(4)
        Layout.bottomMargin: Theme.dp(4)
        columns: 4
        columnSpacing: 4
        rowSpacing: 4
        Repeater {
            model: previews.info.mediaPreview
            delegate: InfoMediaCell {
                Layout.fillWidth: true
                Layout.preferredHeight: width
                radius: 4
                color: ThemeManager.isDarkMode ? ThemeManager.surfaceColor : Theme.mediaPlaceholder
                onOpened: function(msgId: string): void { previews.openViewerRequested(msgId); }
            }
        }
    }

    InfoSectionHeader {
        objectName: "infoSectionFiles"
        Layout.topMargin: Theme.dp(4)
        iconName: "file"
        title: I18n.t("File", "Files")
        count: previews.info.sharedFilesCount
        onActivated: previews.sectionRequested("files")
    }
    Repeater {
        model: previews.info.filePreview
        delegate: PreviewRow {
            id: fileRow
            onOpened: ZaloClient.files.open(fileRow.url, fileRow.title)
        }
    }

    InfoSectionHeader {
        objectName: "infoSectionLinks"
        Layout.topMargin: Theme.dp(4)
        iconName: "link"
        title: I18n.t("Link", "Links")
        count: previews.info.sharedLinksCount
        onActivated: previews.sectionRequested("links")
    }
    Repeater {
        model: previews.info.linkPreview
        delegate: PreviewRow {
            id: linkRow
            objectName: "infoLinkPreview"
            textColor: Theme.linkColor
            elideEnd: true
            onOpened: ZaloClient.links.openLink(linkRow.url)
        }
    }
}
