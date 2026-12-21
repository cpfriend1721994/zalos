pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: topicRow
    property var topic: ({})
    property bool hoverable: true
    property bool showMore: true
    property color subtleColor: ThemeManager.secondaryTextColor
    signal activated()
    signal moreClicked(Item anchorItem)

    PinTopicView {
        id: topicView
        source: topicRow.topic
    }

    readonly property string topicId: topicView.topicId

    readonly property int topicType: topicView.topicType
    readonly property string senderName: topicView.senderName
    readonly property int thumbCount: ZaloClient.pins.pinLimit >= 0 ? ZaloClient.pinPreviewCount(topicView.topicId) : 0
    readonly property string thumb: ZaloClient.brokenMediaRevision >= 0 ? ZaloClient.pinPreviewUrl(topicView.topicId) : ""
    readonly property bool thumbShown: topicThumb.status === Image.Ready && TextUtils.urlText(topicThumb.source) !== ""

    function typeTitle(): string {
        if (topicRow.topicType === 1) return I18n.t("Ghi chú", "Note");
        if (topicRow.topicType === 3) return I18n.t("Bình chọn", "Poll");
        return I18n.t("Tin nhắn", "Message");
    }
    function typeColor(): color {
        if (topicRow.topicType === 1) return Theme.goldStar;
        if (topicRow.topicType === 3) return Theme.onlineGreen;
        return Theme.zaloBlue;
    }
    function contentText(): string {
        const title = topicView.title;
        let tag = "";
        switch (topicView.msgType) {
        case 31: tag = I18n.t("[Tin nhắn thoại]", "[Voice message]"); break;
        case 32: tag = I18n.t("[Hình ảnh]", "[Photo]"); break;
        case 36: tag = I18n.t("[Sticker]", "[Sticker]"); break;
        case 37: tag = I18n.t("[Hình vẽ]", "[Doodle]"); break;
        case 43: tag = I18n.t("[Vị trí]", "[Location]"); break;
        case 44: tag = I18n.t("[Video]", "[Video]"); break;
        case 46: tag = I18n.t("[File]", "[File]"); break;
        case 49: tag = I18n.t("[GIF]", "[GIF]"); break;
        default: break;
        }
        if (tag.length === 0) return title !== "" ? title : I18n.t("[Tin nhắn]", "[Message]");
        return title !== "" ? tag + " " + title : tag;
    }

    color: topicRow.hoverable && topicRowHover.hovered ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
    HoverHandler { id: topicRowHover }
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: topicRow.activated()
    }
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 10
        spacing: 12
        ZIcon {
            name: topicRow.topicType === 3 ? "poll" : (topicRow.topicType === 1 ? "file" : "chat")
            size: 20
            color: topicRow.typeColor()
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            ZText {
                Layout.fillWidth: true
                text: topicRow.typeTitle()
                elide: Text.ElideRight
                font.weight: Font.DemiBold
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 4
                ZText {
                    visible: text !== ""
                    Layout.maximumWidth: 160
                    text: topicRow.senderName !== "" ? topicRow.senderName + ":" : ""
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontSmall
                    color: topicRow.subtleColor
                }
                Rectangle {
                    objectName: "pinTopicThumb"
                    visible: topicRow.thumbCount > 0
                    Layout.preferredWidth: Theme.dp(18)
                    Layout.preferredHeight: Theme.dp(18)
                    radius: Theme.dp(4)
                    clip: true
                    color: Theme.mediaPlaceholder
                    ZIcon {
                        objectName: "pinTopicThumbGlyph"
                        anchors.centerIn: parent
                        visible: !topicRow.thumbShown
                        name: "image"
                        size: 12
                        color: topicRow.subtleColor
                    }
                    Image {
                        id: topicThumb
                        anchors.fill: parent
                        source: topicRow.thumb !== "" ? MediaSource.toSource(topicRow.thumb) : ""
                        sourceSize.width: 36
                        sourceSize.height: 36
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        visible: topicRow.thumbShown
                        onStatusChanged: if (status === Image.Error) ZaloClient.markMediaBrokenLater(topicRow.thumb)
                    }
                }
                ZText {
                    Layout.fillWidth: true
                    text: topicRow.contentText()
                    maximumLineCount: 1
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontSmall
                    color: topicRow.subtleColor
                }
            }
        }
        PinMoreButton {
            id: topicRowMore
            visible: topicRow.showMore
            onClicked: topicRow.moreClicked(topicRowMore)
        }
    }
}
