pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: card
    property var extra
    property string href
    property bool isLink
    property string mediaUrl
    property string text
    spacing: 4
    Rectangle {
        id: linkPreviewBox
        visible: card.mediaUrl.length > 0 && linkPreviewImg.status !== Image.Error
        Layout.fillWidth: true
        Layout.preferredHeight: visible ? 150 : 0
        radius: Theme.dp(6)
        color: Theme.mediaPlaceholder
        clip: true
        Loader {
            anchors.centerIn: parent
            active: linkPreviewImg.status === Image.Loading && linkPreviewBox.visible
            source: active ? Qt.resolvedUrl("../common/ZBusyIndicator.qml") : ""
        }
        Image {
            id: linkPreviewImg
            anchors.fill: parent
            source: card.isLink ? MediaSource.toSource(card.mediaUrl) : ""
            asynchronous: true
            fillMode: Image.PreserveAspectCrop
            sourceSize.width: 320
            clip: true
        }
    }
    Text {
        id: linkCardTitle
        Layout.fillWidth: true
        text: card.href.length > 0 ? card.text : ZaloClient.linkifyText(card.text)
        textFormat: card.href.length > 0 ? Text.PlainText : Text.StyledText
        linkColor: Theme.linkColor
        onLinkActivated: function(link) { ZaloClient.openLink(link); }
        HoverHandler { cursorShape: linkCardTitle.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor }
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBodyLarge
        font.weight: Font.DemiBold
        color: ThemeManager.textColor
    }
    Text {
        id: linkCardDesc
        visible: card.isLink && JsonField.str(card.extra, "desc").length > 0
        Layout.fillWidth: true
        text: !card.isLink ? "" : (card.href.length > 0 ? JsonField.str(card.extra, "desc") : ZaloClient.linkifyText(JsonField.str(card.extra, "desc")))
        textFormat: card.href.length > 0 ? Text.PlainText : Text.StyledText
        linkColor: Theme.linkColor
        onLinkActivated: function(link) { ZaloClient.openLink(link); }
        HoverHandler { cursorShape: linkCardDesc.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor }
        wrapMode: Text.Wrap
        maximumLineCount: card.href.length > 0 ? 2 : 8
        elide: Text.ElideRight
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSmall
        color: ThemeManager.secondaryTextColor
    }
    Text {
        visible: card.href.length > 0
        Layout.fillWidth: true
        text: card.isLink ? (JsonField.str(card.extra, "domain") || card.href) : ""
        textFormat: Text.PlainText
        elide: Text.ElideRight
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSmall
        color: Theme.linkColor
    }
    TapHandler {
        enabled: card.href.length > 0
        onTapped: ZaloClient.openLink(card.href, card.text, card.mediaUrl)
    }
    HoverHandler { cursorShape: card.href.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor }
}
