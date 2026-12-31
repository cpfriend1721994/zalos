pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZModal {
    id: root
    cardWidth: Theme.dp(420)
    title: I18n.t("Vào nhóm qua link", "Join group via link")
    headerIcon: "link"
    closeLayoutSize: Theme.dp(28)
    closeIconColor: ThemeManager.iconColor
    onCloseRequested: ZaloClient.groupAdmin.closeJoin()
    readonly property GroupPreviewView preview: ZaloClient.social.groupPreview

    Component.onCompleted: {
        linkField.text = root.preview.link;
        if (linkField.length === 0) linkField.forceActiveFocus();
    }

    Flickable {
        id: joinFlick
        ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredHeight: content.implicitHeight
        contentWidth: width
        contentHeight: content.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: content
            width: joinFlick.contentItem.width
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ZTextField {
                    id: linkField
                    Layout.fillWidth: true
                    placeholderText: "https://zalo.me/g/…"
                    onAccepted: ZaloClient.groupAdmin.previewLink(text)
                }
                ZButton {
                    variant: "secondary"
                    text: I18n.t("Xem", "Open")
                    enabled: !TextUtils.isBlank(linkField.text) && !root.preview.loading
                    onClicked: ZaloClient.groupAdmin.previewLink(linkField.text)
                }
            }

            ZLoadingRow {
                visible: root.preview.loading
                text: I18n.t("Đang tải thông tin nhóm…", "Loading the group…")
            }
            ZText {
                visible: root.preview.error !== ""
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: root.preview.error
                font.pixelSize: Theme.fontSmall
                color: Theme.badgeRed
            }

            ColumnLayout {
                visible: root.preview.groupId !== ""
                Layout.fillWidth: true
                spacing: 8
                ZAvatar {
                    Layout.alignment: Qt.AlignHCenter
                    size: 72
                    avatarUrl: root.preview.avatar
                    name: root.preview.name
                    showStatusDot: false
                }
                ZTitle {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    text: root.preview.name
                }
                ZHint {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: I18n.t("%1 thành viên", "%1 members").arg(root.preview.totalMember)
                }
                ZRichText {
                    visible: root.preview.desc !== ""
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    maximumLineCount: 4
                    source: root.preview.desc
                }
                Row {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: -6
                    Repeater {
                        model: root.preview.members
                        ZAvatar {
                            id: previewMemberAvatar
                            required property SocialMemberView modelData
     property string mName: previewMemberAvatar.modelData.name
                            size: 28
                            avatarUrl: previewMemberAvatar.modelData.avatar
                            name: previewMemberAvatar.modelData.name
                            showStatusDot: false
                        }
                    }
                }
                ZHint {
                    visible: root.preview.needsApproval && !root.preview.isMember
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    text: I18n.t("Nhóm cần trưởng hoặc phó nhóm duyệt trước khi bạn vào nhóm.",
                                 "The owner or a deputy must approve you before you join.")
                }
                ZButton {
                    Layout.fillWidth: true
                    enabled: !root.preview.joining
                    text: root.preview.isMember ? I18n.t("Mở nhóm", "Open group")
                          : root.preview.joining ? I18n.t("Đang tham gia…", "Joining…")
                          : root.preview.needsApproval ? I18n.t("Gửi yêu cầu tham gia", "Ask to join")
                          : I18n.t("Tham gia nhóm", "Join group")
                    onClicked: ZaloClient.groupAdmin.join()
                }
            }
        }
    }
}
