pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: pendingBanner
    objectName: "pendingJoinBanner"
    required property int count
    signal reviewRequested()
    visible: pendingBanner.count > 0
    implicitHeight: Theme.dp(36)
    color: ThemeManager.chatChromeColor

    RowLayout {
        anchors.fill: pendingBanner
        anchors.leftMargin: Theme.dp(16)
        anchors.rightMargin: Theme.dp(12)
        anchors.bottomMargin: 1
        spacing: Theme.dp(8)
        ZIcon { name: "user_add"; size: 16; color: Theme.zaloBlue }
        ZText {
            Layout.fillWidth: true
            text: I18n.t("%1 người đang chờ phê duyệt", "%1 people waiting for approval").arg(pendingBanner.count)
            elide: Text.ElideRight
            font.pixelSize: Theme.fontSmall
        }
        ZLinkText {
            objectName: "pendingJoinReviewLink"
            text: I18n.t("Xem", "View")
            font.weight: Font.DemiBold
            color: Theme.zaloBlue
            hitMargin: 6
            onClicked: pendingBanner.reviewRequested()
        }
    }
}
