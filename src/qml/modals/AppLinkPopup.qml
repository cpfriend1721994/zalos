pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopup {
    id: root
    objectName: "appLinkPopup"
    parent: ZOverlay.overlay
    anchors.centerIn: parent
    margins: Theme.dp(8)
    width: Math.min(Theme.dp(360), root.overlayItem ? root.overlayItem.width - Theme.dp(32) : Theme.dp(360))
    height: Math.min(appLinkCol.implicitHeight + Theme.dp(40), root.overlayItem ? root.overlayItem.height - Theme.dp(24) : Theme.dp(485))
    modal: true
    padding: Theme.dp(20)
    closePolicy: ZPopupBase.CloseOnEscape | ZPopupBase.CloseOnPressOutside

    property string url: ""
    property string title: ""
    property string thumb: ""
    readonly property Item overlayItem: ZOverlay.overlay
    QrCodeView {
        id: linkQr
    }

    function show(link: string, caption: string, image: string): void {
        root.url = link;
        root.title = caption;
        root.thumb = image;
        linkQr.text = link;
        root.open();
    }

    background: Rectangle {
        color: ThemeManager.surfaceColor
        radius: Theme.radiusLarge
        border.color: ThemeManager.popupBorderColor
    }

    contentItem: Flickable {
        id: appLinkFlick
        clip: true
        contentWidth: width
        contentHeight: appLinkCol.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: appLinkCol
            width: appLinkFlick.contentItem.width
            spacing: 12

        ZText {
            Layout.fillWidth: true
            text: I18n.t("Nội dung chỉ mở được trong ứng dụng Zalo", "This content opens only in the Zalo app")
            wrapMode: Text.Wrap
            font.pixelSize: Theme.fontSubtitle
            font.weight: Font.DemiBold
        }

        RowLayout {
            visible: root.title.length > 0 || root.thumb.length > 0
            Layout.fillWidth: true
            spacing: 10

            Image {
                visible: root.thumb.length > 0
                Layout.preferredWidth: Theme.dp(64)
                Layout.preferredHeight: Theme.dp(64)
                source: root.thumb
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                smooth: true
                mipmap: true
                sourceSize.width: 128
                sourceSize.height: 128
            }

            ZText {
                Layout.fillWidth: true
                text: root.title
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
            }
        }

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Theme.dp(200)
            Layout.preferredHeight: Theme.dp(200)
            radius: Theme.radiusMedium
            color: "#FFFFFF"

            Image {
                anchors.fill: parent
                anchors.margins: Theme.dp(8)
                source: linkQr.imageUrl
                asynchronous: true
                smooth: false
                fillMode: Image.PreserveAspectFit
            }
        }

        ZText {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: I18n.t("Quét bằng Zalo trên điện thoại để xem", "Scan with Zalo on your phone to view")
            wrapMode: Text.Wrap
            color: ThemeManager.secondaryTextColor
        }

        TextEdit {
            textFormat: TextEdit.PlainText
            Layout.fillWidth: true
            readOnly: true
            selectByMouse: true
            text: root.url
            wrapMode: TextEdit.WrapAnywhere
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            color: ThemeManager.secondaryTextColor
            selectionColor: ThemeManager.accentColor
            selectedTextColor: ThemeManager.selectionTextColor
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Item { Layout.fillWidth: true }

            ZButton {
                variant: "secondary"
                text: I18n.t("Mở trong trình duyệt", "Open in browser")
                onClicked: { ZaloClient.links.openExternalUrl(root.url); root.close(); }
            }

            ZButton {
                text: I18n.t("Đóng", "Close")
                onClicked: root.close()
            }
        }
        }
    }
}
