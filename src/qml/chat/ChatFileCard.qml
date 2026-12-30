pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: fileCardBox
    required property string msgId
    required property FileStateView uploadState
    required property string href
    required property string mediaUrl
    required property string text
    required property real fileSize
    required property real innerMax

    signal viewerRequested()

    readonly property string fileUrl: fileCardBox.href !== "" ? fileCardBox.href : fileCardBox.mediaUrl
    readonly property bool isVideoFile: fileCard.ext === "mp4" || fileCard.ext === "mov" || fileCard.ext === "webm" || fileCard.ext === "mkv" || fileCard.ext === "m4v" || fileCard.ext === "avi"
    readonly property int actionCount: (fileCard.hasLocalPath ? (fileCardBox.isVideoFile ? 1 : 2) : 0) + (fileCardBox.isVideoFile ? 1 : 0) + 1
    readonly property real chromeWidth: Theme.dp(40) + Theme.dp(28) + fileCardBox.actionCount * Theme.dp(32) + Math.max(0, fileCardBox.actionCount - 1) * Theme.dp(4)
    implicitWidth: Math.min(fileCardBox.innerMax, Math.max(Theme.dp(280), Math.ceil(fileNameMetrics.advanceWidth) + fileCardBox.chromeWidth))
    implicitHeight: fileCard.implicitHeight
    TextMetrics {
        id: fileNameMetrics
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBodyLarge
        font.weight: Font.DemiBold
        text: fileCardBox.text
    }
    MouseArea {
        id: fileOpenMouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: {
            if (fileCardBox.isVideoFile && fileCardBox.fileUrl !== "") {
                fileCardBox.viewerRequested();
            } else {
                ZaloClient.files.open(fileCardBox.fileUrl, fileCardBox.text);
            }
        }
        ZLazyTip {
            host: fileOpenMouse
            shown: fileOpenMouse.containsMouse && !downloadButton.hovered && !fileCard.actionHovered
            openDelay: 400
            text: fileCardBox.text
        }
    }
    RowLayout {
        id: fileCard
        anchors.fill: parent
        spacing: Theme.dp(12)
        property bool actionHovered: false
        readonly property FileStateView fileState: ZaloClient.files.stateOf(fileCardBox.fileUrl)
        readonly property bool uploading: fileCardBox.uploadState !== null && fileCardBox.uploadState.downloading
        readonly property bool transferring: fileCard.uploading || fileCard.fileState.downloading
        readonly property real transferred: fileCard.uploading ? fileCardBox.uploadState.progress : fileCard.fileState.progress
        readonly property bool hasLocalPath: fileCard.fileState.hasLocalPath
        readonly property string ext: TextUtils.fileExtension(fileCardBox.text || "")
        readonly property string typeColor: TextUtils.fileTypeColor(fileCard.ext)
        Rectangle {
            id: fileIconBox
            Layout.preferredWidth: Theme.dp(40)
            Layout.preferredHeight: Theme.dp(48)
            radius: Theme.dp(6)
            color: fileCard.typeColor
            ZText {
                anchors.centerIn: parent
                width: fileIconBox.width - Theme.dp(4)
                horizontalAlignment: Text.AlignHCenter
                text: TextUtils.substring(TextUtils.upper(fileCard.ext || "file"), 0, 4)
                color: "#FFFFFF"
                font.pixelSize: Theme.fontTiny
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(2)
            ZText {
                Layout.fillWidth: true
                text: fileCardBox.text
                maximumLineCount: 2
                wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                elide: Text.ElideRight
                font.pixelSize: Theme.fontBodyLarge
                font.weight: Font.DemiBold
            }
            ZText {
                Layout.fillWidth: true
                text: fileCard.uploading
                      ? I18n.t("Đang gửi %1%", "Sending %1%").arg(Math.round(fileCard.transferred * 100))
                      : fileCard.fileState.downloading
                      ? I18n.t("Đang tải %1%", "Downloading %1%").arg(Math.round(fileCard.fileState.progress * 100))
                      : (fileCard.hasLocalPath ? TextUtils.fileSize(fileCardBox.fileSize, I18n.currentLanguage === "en") + I18n.t(" · Đã tải", " · Downloaded")
                                               : TextUtils.fileSize(fileCardBox.fileSize, I18n.currentLanguage === "en"))
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }
            Rectangle {
                id: fileProgressTrack
                objectName: "fileProgressBar"
                visible: fileCard.transferring
                Layout.fillWidth: true
                Layout.preferredHeight: 3
                radius: 1.5
                color: ThemeManager.dividerColor
                Rectangle {
                    width: fileProgressTrack.width * fileCard.transferred
                    height: fileProgressTrack.height
                    radius: 1.5
                    color: Theme.zaloBlue
                }
            }
        }
        RowLayout {
            spacing: Theme.dp(4)
            z: 2
            Loader {
                active: fileCard.hasLocalPath && !fileCardBox.isVideoFile
                visible: active
                Layout.preferredWidth: Theme.dp(32)
                Layout.preferredHeight: Theme.dp(32)
                sourceComponent: ZIconButton {
                    id: openButton
                    objectName: "fileOpenButton"
                    radius: Theme.dp(4)
                    iconName: "open_external"
                    iconColor: ThemeManager.secondaryTextColor
                    tooltip: I18n.t("Mở tệp", "Open file")
                    onHoveredChanged: fileCard.actionHovered = openButton.hovered
                    onClicked: ZaloClient.files.open(fileCardBox.fileUrl, fileCardBox.text)
                }
            }
            Loader {
                active: fileCard.hasLocalPath
                visible: active
                Layout.preferredWidth: Theme.dp(32)
                Layout.preferredHeight: Theme.dp(32)
                sourceComponent: ZIconButton {
                    id: revealButton
                    objectName: "fileRevealButton"
                    radius: Theme.dp(4)
                    iconName: "folder"
                    iconColor: ThemeManager.secondaryTextColor
                    tooltip: I18n.t("Mở thư mục chứa tệp", "Show in folder")
                    onHoveredChanged: fileCard.actionHovered = revealButton.hovered
                    onClicked: ZaloClient.files.reveal(fileCard.fileState.path)
                }
            }
            Loader {
                active: fileCardBox.isVideoFile
                visible: active
                Layout.preferredWidth: Theme.dp(32)
                Layout.preferredHeight: Theme.dp(32)
                sourceComponent: ZIconButton {
                    id: playButton
                    radius: Theme.dp(4)
                    iconName: "play"
                    iconSize: 20
                    iconColor: ThemeManager.accentColor
                    tooltip: I18n.t("Xem video", "Watch video")
                    onHoveredChanged: fileCard.actionHovered = playButton.hovered
                    onClicked: fileCardBox.viewerRequested()
                }
            }
            ZIconButton {
                id: downloadButton
                objectName: "fileDownloadButton"
                Layout.preferredWidth: Theme.dp(32)
                Layout.preferredHeight: Theme.dp(32)
                radius: Theme.dp(4)
                iconName: fileCard.transferring ? "close" : "download"
                iconSize: 20
                iconColor: ThemeManager.secondaryTextColor
                tooltip: fileCard.uploading
                         ? I18n.t("Hủy gửi", "Cancel sending")
                         : fileCard.fileState.downloading
                         ? I18n.t("Hủy", "Cancel")
                         : fileCardBox.isVideoFile
                           ? I18n.t("Tải video về (lưu trong Tải xuống/Zalos)", "Download video (saved in Downloads/Zalos)")
                           : I18n.t("Tải tệp về (lưu trong Tải xuống/Zalos)", "Download file (saved in Downloads/Zalos)")
                onClicked: {
                    if (fileCard.uploading) ZaloClient.files.cancelUpload(fileCardBox.msgId);
                    else if (fileCard.fileState.downloading) ZaloClient.files.cancel(fileCardBox.fileUrl);
                    else ZaloClient.files.save(fileCardBox.fileUrl, fileCardBox.text);
                }
            }
        }
    }
}
