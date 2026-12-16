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
    color: ThemeManager.surfaceColor

    Rectangle {
        anchors.left: pendingBanner.left
        anchors.right: pendingBanner.right
        anchors.bottom: pendingBanner.bottom
        height: 1
        color: ThemeManager.borderColor
    }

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
        ZText {
            id: reviewLink
            objectName: "pendingJoinReviewLink"
            text: I18n.t("Xem", "View")
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
            font.underline: reviewMouse.containsMouse
            color: Theme.zaloBlue
            MouseArea {
                id: reviewMouse
                anchors.fill: reviewLink
                anchors.margins: -6
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: pendingBanner.reviewRequested()
            }
        }
    }
}
