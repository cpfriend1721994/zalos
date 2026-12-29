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
            delegate: Item {
                id: mediaCell
                required property string msgId
                required property string thumb
                required property bool isVideo
                Layout.fillWidth: true
                Layout.preferredHeight: width
                Rectangle {
                    anchors.fill: parent
                    radius: 4
                    color: ThemeManager.isDarkMode ? ThemeManager.surfaceColor : Theme.mediaPlaceholder
                    ZIcon {
                        objectName: "sharedMediaGlyph"
                        anchors.centerIn: parent
                        visible: !(mediaThumb.status === Image.Ready && TextUtils.urlText(mediaThumb.source) !== "")
                                 && !mediaCell.isVideo
                        name: "image"
                        size: 20
                        color: ThemeManager.secondaryTextColor
                    }
                }
                Image {
                    id: mediaThumb
                    anchors.fill: parent
                    source: mediaCell.thumb !== "" ? MediaSource.toSource(mediaCell.thumb) : ""
                    asynchronous: true
                    fillMode: Image.PreserveAspectCrop
                    sourceSize.width: 160
                    clip: true
                }
                ZIcon {
                    visible: mediaCell.isVideo
                    anchors.centerIn: parent
                    name: "play"
                    size: 20
                    color: "#FFFFFF"
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: previews.openViewerRequested(mediaCell.msgId)
                }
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
        delegate: Rectangle {
            id: fileRow
            required property string title
            required property string url
            Layout.fillWidth: true
            implicitHeight: Theme.dp(28)
            radius: Theme.radiusSmall
            color: fileHover.hovered ? ThemeManager.hoverColor : ThemeManager.hoverClearColor

            HoverHandler { id: fileHover }

            MouseArea {
                anchors.fill: fileRow
                cursorShape: Qt.PointingHandCursor
                onClicked: ZaloClient.files.open(fileRow.url, fileRow.title)
            }

            ZText {
                anchors.left: fileRow.left
                anchors.right: fileRow.right
                anchors.verticalCenter: fileRow.verticalCenter
                anchors.leftMargin: Theme.dp(6)
                anchors.rightMargin: Theme.dp(6)
                text: TextUtils.flattenLines(fileRow.title)
                maximumLineCount: 1
                elide: Text.ElideMiddle
                font.pixelSize: Theme.fontSmall
            }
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
        delegate: Rectangle {
            id: linkRow
            objectName: "infoLinkPreview"
            required property string title
            required property string url
            Layout.fillWidth: true
            implicitHeight: Theme.dp(28)
            radius: Theme.radiusSmall
            color: linkHover.hovered ? ThemeManager.hoverColor : ThemeManager.hoverClearColor

            HoverHandler { id: linkHover }

            MouseArea {
                anchors.fill: linkRow
                cursorShape: Qt.PointingHandCursor
                onClicked: ZaloClient.links.openLink(linkRow.url)
            }

            ZText {
                anchors.left: linkRow.left
                anchors.right: linkRow.right
                anchors.verticalCenter: linkRow.verticalCenter
                anchors.leftMargin: Theme.dp(6)
                anchors.rightMargin: Theme.dp(6)
                text: TextUtils.flattenLines(linkRow.title)
                maximumLineCount: 1
                elide: Text.ElideRight
                font.pixelSize: Theme.fontSmall
                color: Theme.linkColor
            }
        }
    }
}
