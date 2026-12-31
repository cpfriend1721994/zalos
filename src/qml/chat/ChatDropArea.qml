pragma ComponentBehavior: Bound
import QtQuick
import Zalos

DropArea {
    id: dropArea
    anchors.fill: parent
    z: 50
    keys: ["text/uri-list", "text/plain"]
    signal filesDropped(urls: var)
    signal textDropped(content: string)
    signal dropFinished()
    onDropped: function(drop: DropEvent): void {
        if (drop.hasUrls && drop.urls.length > 0) {
            dropArea.filesDropped(drop.urls);
        } else if (drop.hasText && drop.text !== "") {
            dropArea.textDropped(drop.text);
        }
        dropArea.dropFinished();
        drop.acceptProposedAction();
    }
    Rectangle {
        visible: dropArea.containsDrag
        anchors.fill: parent
        anchors.margins: 8
        radius: 8
        color: Theme.dropOverlay
        opacity: 0.95
        border.width: 2
        border.color: Theme.zaloBlue
        ZText {
            anchors.centerIn: parent
            text: I18n.t("Thả tệp, thư mục, ảnh hoặc chữ vào đây để thêm vào tin nhắn", "Drop files, folders, photos or text here to add them to your message")
            font.pixelSize: Theme.fontTitleLarge
            font.weight: Font.DemiBold
            color: Theme.zaloBlue
        }
    }
}
