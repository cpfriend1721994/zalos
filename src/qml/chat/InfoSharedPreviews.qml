pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: previews
    required property ConversationInfoView info
    signal sectionRequested(string section)
    signal openViewerRequested(string msgId)
    spacing: Theme.dp4

    component PreviewRow: ZTile {
        id: previewRow
        required property string title
        required property string url
        property bool elideEnd: false
        signal opened()
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp28
        radius: Theme.radiusSmall
        leftAligned: true
        leftInset: Theme.dp6
        rightInset: Theme.dp6
        text: TextUtils.flattenLines(previewRow.title)
        fontPx: Theme.fontCaption
        elideMiddle: !previewRow.elideEnd
        onClicked: previewRow.opened()
    }

    InfoSectionHeader {
        objectName: "infoSectionMedia"
        iconName: "image"
        title: I18n.t("Ảnh/Video", "Photos/Videos")
        count: previews.info.sharedMediaCount
        onClicked: previews.sectionRequested("media")
    }
    GridLayout {
        visible: previews.info.sharedMediaCount > 0
        Layout.fillWidth: true
        Layout.leftMargin: Theme.dp4
        Layout.rightMargin: Theme.dp4
        Layout.bottomMargin: Theme.dp4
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
        Layout.topMargin: Theme.dp4
        iconName: "file"
        title: I18n.t("File", "Files")
        count: previews.info.sharedFilesCount
        onClicked: previews.sectionRequested("files")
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
        Layout.topMargin: Theme.dp4
        iconName: "link"
        title: I18n.t("Link", "Links")
        count: previews.info.sharedLinksCount
        onClicked: previews.sectionRequested("links")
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
