pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopup {
    id: zoom
    property string imageUrl: ""
    property string caption: ""
    property string detail: ""

    parent: ZOverlay.overlay
    anchors.centerIn: parent
    modal: true
    padding: Theme.dp20
    closePolicy: ZPopupBase.CloseOnEscape | ZPopupBase.CloseOnPressOutside
    Component.onCompleted: zoom.open()

    background: ZSurface {
        border.color: ThemeManager.popupBorderColor
        radius: Theme.dp16
    }

    contentItem: ColumnLayout {
        spacing: Theme.dp12
        ZText {
            Layout.alignment: Qt.AlignHCenter
            visible: zoom.caption !== ""
            text: zoom.caption
            font.pixelSize: Theme.fontTitle
            font.weight: Font.DemiBold
        }
        Image {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Theme.dp(300)
            Layout.preferredHeight: Theme.dp(300)
            sourceSize.width: Math.ceil(Theme.dp(300) * Screen.devicePixelRatio)
            sourceSize.height: Math.ceil(Theme.dp(300) * Screen.devicePixelRatio)
            source: zoom.imageUrl
            asynchronous: true
            smooth: false
            fillMode: Image.PreserveAspectFit
        }
        ZText {
            objectName: "qrPopupDetail"
            Layout.alignment: Qt.AlignHCenter
            Layout.maximumWidth: Theme.dp(300)
            visible: zoom.detail !== ""
            text: zoom.detail
            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
            horizontalAlignment: Text.AlignHCenter
        }
    }
}
