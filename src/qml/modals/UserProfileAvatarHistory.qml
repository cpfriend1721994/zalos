pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: avatarHistorySection
    required property AvatarHistoryModel historyModel
    required property bool editing
    signal deleteRequested(photoId: string)
    visible: ZaloClient.profile.isSelf && historyModel.count > 0
    Layout.fillWidth: true
    spacing: Theme.dp(8)

    ZHint {
        visible: avatarHistorySection.historyModel.count > 0
        text: I18n.t("Ảnh đại diện trước đây", "Previous avatars")
        Layout.topMargin: 4
    }

    ListView {
        visible: avatarHistorySection.historyModel.count > 0
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(64)
        orientation: ListView.Horizontal
        spacing: Theme.dp(8)
        clip: true
        model: avatarHistorySection.historyModel
        delegate: Item {
            id: avatarCell
            required property string thumb
            required property string url
            required property string photoId
            width: Theme.dp(60)
            height: Theme.dp(60)
            ZRoundedImage {
                anchors.fill: parent
                radius: Theme.dp(8)
                source: avatarCell.thumb !== "" ? avatarCell.thumb : avatarCell.url
            }
            MouseArea {
                id: mouseAreaTip6
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: ZaloClient.profile.reuseMyAvatar(avatarCell.photoId)
                ZLazyTip {
                    host: mouseAreaTip6
                    shown: mouseAreaTip6.containsMouse
                    text: I18n.t("Dùng lại ảnh này", "Use this avatar again")
                }
            }
            ZIconBadge {
                visible: avatarHistorySection.editing
                anchors.top: avatarCell.top
                anchors.right: avatarCell.right
                size: Theme.dp(18)
                color: "#99000000"
                iconName: "close"
                iconSize: 10
                iconColor: "#FFFFFF"
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        avatarHistorySection.deleteRequested(avatarCell.photoId);
                    }
                }
            }
        }
    }
}
