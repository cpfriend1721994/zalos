pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: previews
    required property list<var> sharedMedia
    required property list<var> sharedFiles
    required property list<var> sharedLinks
    readonly property int sharedMediaCount: previews.sharedMedia.length
    readonly property int sharedFilesCount: previews.sharedFiles.length
    readonly property int sharedLinksCount: previews.sharedLinks.length
    signal sectionRequested(string section)
    signal openViewerRequested(string msgId)
    spacing: 8

    InfoSectionHeader {
        objectName: "infoSectionMedia"
        Layout.leftMargin: Theme.dp(12)
        Layout.rightMargin: Theme.dp(12)
        iconName: "image"
        title: I18n.t("Ảnh/Video", "Photos/Videos")
        count: previews.sharedMediaCount
        onActivated: previews.sectionRequested("media")
    }
    GridLayout {
        visible: previews.sharedMediaCount > 0
        Layout.fillWidth: true
        Layout.leftMargin: Theme.dp(16)
        Layout.rightMargin: Theme.dp(16)
        columns: 4
        columnSpacing: 4
        rowSpacing: 4
        Repeater {
            model: Math.min(8, previews.sharedMediaCount)
            delegate: Item {
                id: mediaCell
                required property int index
                SharedMediaView {
                    id: mediaView
                    source: previews.sharedMedia[mediaCell.index] || ({})
                }
                Layout.fillWidth: true
                Layout.preferredHeight: width
                Rectangle {
                    anchors.fill: parent
                    radius: 4
                    color: Theme.mediaPlaceholder
                    ZIcon {
                        objectName: "sharedMediaGlyph"
                        anchors.centerIn: parent
                        visible: !(mediaThumb.status === Image.Ready && TextUtils.urlText(mediaThumb.source) !== "")
                                 && !mediaView.isVideo
                        name: "image"
                        size: 20
                        color: ThemeManager.secondaryTextColor
                    }
                }
                Image {
                    id: mediaThumb
                    anchors.fill: parent
                    source: mediaView.thumb !== "" ? MediaSource.toSource(mediaView.thumb) : ""
                    asynchronous: true
                    fillMode: Image.PreserveAspectCrop
                    sourceSize.width: 160
                    clip: true
                }
                ZIcon {
                    visible: mediaView.isVideo
                    anchors.centerIn: parent
                    name: "play"
                    size: 20
                    color: "#FFFFFF"
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: previews.openViewerRequested(mediaView.msgId)
                }
            }
        }
    }

    Rectangle {
        antialiasing: true
        Layout.leftMargin: Theme.dp(8)
        Layout.rightMargin: Theme.dp(8)
        Layout.fillWidth: true
        Layout.topMargin: 8
        Layout.bottomMargin: 8
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    InfoSectionHeader {
        objectName: "infoSectionFiles"
        Layout.leftMargin: Theme.dp(12)
        Layout.rightMargin: Theme.dp(12)
        iconName: "file"
        title: I18n.t("File", "Files")
        count: previews.sharedFilesCount
        onActivated: previews.sectionRequested("files")
    }
    Repeater {
        model: Math.min(3, previews.sharedFilesCount)
        delegate: ZText {
            id: fileLine
            required property int index
            SharedLinkView {
                id: fileView
                source: previews.sharedFiles[fileLine.index] || ({})
            }
            Layout.fillWidth: true
            Layout.leftMargin: Theme.dp(16)
            Layout.rightMargin: Theme.dp(16)
            text: fileView.title
            elide: Text.ElideMiddle
            font.pixelSize: Theme.fontSmall
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: ZaloClient.openFileMessage(fileView.url, fileView.title)
            }
        }
    }

    Rectangle {
        antialiasing: true
        Layout.leftMargin: Theme.dp(8)
        Layout.rightMargin: Theme.dp(8)
        Layout.fillWidth: true
        Layout.topMargin: 8
        Layout.bottomMargin: 8
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    InfoSectionHeader {
        objectName: "infoSectionLinks"
        Layout.leftMargin: Theme.dp(12)
        Layout.rightMargin: Theme.dp(12)
        iconName: "link"
        title: I18n.t("Link", "Links")
        count: previews.sharedLinksCount
        onActivated: previews.sectionRequested("links")
    }
    Repeater {
        model: Math.min(3, previews.sharedLinksCount)
        delegate: ZText {
            id: linkLine
            required property int index
            SharedLinkView {
                id: linkView
                source: previews.sharedLinks[linkLine.index] || ({})
            }
            Layout.fillWidth: true
            Layout.leftMargin: Theme.dp(16)
            Layout.rightMargin: Theme.dp(16)
            text: linkView.title
            elide: Text.ElideRight
            font.pixelSize: Theme.fontSmall
            color: Theme.linkColor
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: ZaloClient.openLink(linkView.url)
            }
        }
    }
}
