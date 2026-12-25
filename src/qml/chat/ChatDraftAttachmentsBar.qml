pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZSurface {
    border.width: 0
    id: draftAttachmentsBar
    required property DraftAttachmentModel rows
    required property int count
    signal removeRequested(int index)
    signal viewRequested(string url)
    signal clearRequested()
    implicitHeight: Theme.dp(76)

    RowLayout {
        anchors.fill: draftAttachmentsBar
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 10

        ZText {
            text: I18n.t("Đính kèm:", "Attachments:") + " (" + draftAttachmentsBar.count + ")"
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
            color: ThemeManager.secondaryTextColor
        }

        ListView {
            id: draftList
            Layout.fillWidth: true
            Layout.fillHeight: true
            orientation: ListView.Horizontal
            spacing: 8
            clip: true
            model: draftAttachmentsBar.rows
            delegate: Rectangle {
                id: draftChip
                required property string url
                required property string name
                required property bool isImage
                required property bool isVideo
                required property int index
                width: draftChip.isImage ? Theme.dp(56) : Math.min(Theme.dp(180), draftNameText.implicitWidth + Theme.dp(48))
                height: Theme.dp(56)
                y: Math.round((draftList.height - draftChip.height) / 2)
                radius: Theme.dp(6)
                color: ThemeManager.hoverColor
                border.color: ThemeManager.borderColor
                border.width: 1
                clip: true

                Image {
                    visible: draftChip.isImage
                    anchors.fill: draftChip
                    source: draftChip.isImage ? draftChip.url : ""
                    autoTransform: true
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    sourceSize.width: 112
                    sourceSize.height: 112
                }

                RowLayout {
                    visible: !draftChip.isImage
                    anchors.fill: draftChip
                    anchors.leftMargin: Theme.dp(8)
                    anchors.rightMargin: Theme.dp(24)
                    spacing: Theme.dp(6)
                    ZIcon {
                        name: draftChip.isVideo ? "video" : "file"
                        size: 18
                        color: Theme.zaloBlue
                    }
                    ZText {
                        id: draftNameText
                        Layout.fillWidth: true
                        text: draftChip.name
                        font.pixelSize: Theme.fontCaption
                        elide: Text.ElideMiddle
                    }
                }

                MouseArea {
                    objectName: "draftViewArea"
                    anchors.fill: draftChip
                    visible: draftChip.isImage
                    cursorShape: Qt.PointingHandCursor
                    onClicked: draftAttachmentsBar.viewRequested(draftChip.url)
                }

                Rectangle {
                    id: removeDraftBadge
                    objectName: "draftRemoveBadge"
                    anchors.top: draftChip.top
                    anchors.right: draftChip.right
                    anchors.margins: Theme.dp(2)
                    width: Theme.dp(18)
                    height: Theme.dp(18)
                    radius: width / 2
                    color: removeDraftMouse.containsMouse ? Theme.badgeRed : "#99000000"
                    ZIcon { anchors.centerIn: removeDraftBadge; name: "close"; size: 10; color: "#FFFFFF" }
                    MouseArea {
                        id: removeDraftMouse
                        anchors.fill: removeDraftBadge
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: draftAttachmentsBar.removeRequested(draftChip.index)
                    }
                }
            }
        }

        ZButton {
            variant: "danger"
            text: I18n.t("Xóa hết", "Clear all")
            onClicked: draftAttachmentsBar.clearRequested()
        }
    }
}
