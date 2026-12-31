pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: card
    property MessageExtraView extra
    property string href
    property string linkifiedDesc
    property string linkifiedText
    property string mediaUrl
    property string text
    spacing: 4
    readonly property bool hasNote: card.href !== "" && card.extra.linkTitle !== ""
    ZRichText {
        id: linkCardNote
        visible: card.hasNote
        Layout.fillWidth: true
        Layout.bottomMargin: 4
        text: card.hasNote ? card.linkifiedText : ""
        wrapMode: Text.Wrap
        elide: Text.ElideNone
    }
    Rectangle {
        id: linkPreviewBox
        visible: card.mediaUrl !== "" && linkPreviewImg.status !== Image.Error
        Layout.fillWidth: true
        Layout.preferredHeight: visible ? 150 : 0
        radius: Theme.dp6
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
            source: TextUtils.mediaSourceUrl(card.mediaUrl)
            asynchronous: true
            fillMode: Image.PreserveAspectCrop
            sourceSize.width: 320
            clip: true
        }
    }
    ZRichText {
        Layout.fillWidth: true
        text: card.hasNote ? card.extra.linkTitle : (card.href !== "" ? card.text : card.linkifiedText)
        textFormat: card.href !== "" ? Text.PlainText : Text.StyledText
        wrapMode: Text.Wrap
        maximumLineCount: 2
        font.pixelSize: Theme.fontBodyLarge
        font.weight: Font.DemiBold
    }
    ZRichText {
        visible: card.extra.linkDesc !== ""
        Layout.fillWidth: true
        text: card.href !== "" ? card.extra.linkDesc : card.linkifiedDesc
        textFormat: card.href !== "" ? Text.PlainText : Text.StyledText
        wrapMode: Text.Wrap
        maximumLineCount: card.href !== "" ? 2 : 8
        font.pixelSize: Theme.fontSmall
        color: ThemeManager.secondaryTextColor
    }
    ZText {
        visible: card.href !== ""
        Layout.fillWidth: true
        text: card.extra.linkDomain || card.href
        elide: Text.ElideRight
        font.pixelSize: Theme.fontSmall
        color: Theme.linkColor
    }
    TapHandler {
        enabled: card.href !== "" && linkCardNote.hoveredLink === ""
        onTapped: ZaloClient.links.openLink(card.href, card.hasNote ? card.extra.linkTitle : card.text, card.mediaUrl)
    }
    HoverHandler { cursorShape: card.href !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor }
}
