pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: cell
    required property string msgId
    required property string thumb
    required property bool isVideo
    property int decodeWidth: 160
    signal opened(string msgId)

    ZIcon {
        objectName: "sharedMediaGlyph"
        anchors.centerIn: cell
        visible: thumbImage.status !== Image.Ready && !cell.isVideo
        name: "image"
        size: 20
        color: ThemeManager.secondaryTextColor
    }
    Image {
        id: thumbImage
        anchors.fill: cell
        source: cell.thumb !== "" ? TextUtils.mediaSourceUrl(cell.thumb) : ""
        asynchronous: true
        fillMode: Image.PreserveAspectCrop
        sourceSize.width: cell.decodeWidth
        clip: true
    }
    ZIcon {
        visible: cell.isVideo
        anchors.centerIn: cell
        name: "play"
        size: 20
        color: "#FFFFFF"
    }
    MouseArea {
        anchors.fill: cell
        cursorShape: Qt.PointingHandCursor
        onClicked: cell.opened(cell.msgId)
    }
}
