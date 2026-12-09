pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Item {
    id: root
    anchors.fill: parent
    readonly property GroupPreviewView preview: ZaloClient.social.groupPreview
    readonly property string previewGroupId: root.preview.groupId
    readonly property string previewLink: root.preview.link
    readonly property bool previewLoading: root.preview.loading
    readonly property string previewError: root.preview.error
    readonly property string previewAvatar: root.preview.avatar
    readonly property string previewName: root.preview.name
    readonly property int previewTotalMember: root.preview.totalMember
    readonly property string previewDesc: root.preview.desc
    readonly property bool previewNeedsApproval: root.preview.needsApproval
    readonly property bool previewIsMember: root.preview.isMember
    readonly property bool previewJoining: root.preview.joining
    readonly property bool hasGroup: root.previewGroupId.length > 0

    function close(): void { ZaloClient.groupAdmin.closeJoin(); }

    Component.onCompleted: {
        linkField.text = root.previewLink;
        if (linkField.text.length === 0) linkField.forceActiveFocus();
    }

    ZModalScrim {
        onDismissed: root.close()
    }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(root.width - Theme.dp(32), Theme.dp(420))
        height: Math.min(root.height - Theme.dp(40), content.implicitHeight + Theme.dp(40))
        radius: Theme.dp(12)
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
        clip: true
        MouseArea { anchors.fill: parent }

        Flickable {
            T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
            anchors.fill: parent
            anchors.margins: 20
            contentWidth: width
            contentHeight: content.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ColumnLayout {
                id: content
                width: parent.width
                spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ZIcon { name: "link"; size: 20; color: Theme.zaloBlue }
                Text {
                    Layout.fillWidth: true
                    text: I18n.t("Tham gia nhóm bằng link", "Join a group by link")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }
                ZIconButton {
                    Layout.preferredWidth: Theme.dp(28)
                    Layout.preferredHeight: Theme.dp(28)
                    iconName: "close"
                    iconSize: 16
                    iconColor: ThemeManager.iconColor
                    tooltip: I18n.t("Đóng", "Close")
                    onClicked: root.close()
                }
            }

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
                    enabled: !TextUtils.isBlank(linkField.text) && !root.previewLoading
                    onClicked: ZaloClient.groupAdmin.previewLink(linkField.text)
                }
            }

            RowLayout {
                id: groupJoinLoadingRow
                visible: root.previewLoading
                Layout.fillWidth: true
                spacing: Theme.dp(8)
                ZBusyIndicator {
                    width: Theme.dp(16)
                    height: Theme.dp(16)
                    running: groupJoinLoadingRow.visible
                }
                Text {
                    textFormat: Text.PlainText
                    text: I18n.t("Đang tải thông tin nhóm…", "Loading the group…")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                    color: ThemeManager.secondaryTextColor
                }
            }
            Text {
                textFormat: Text.PlainText
                visible: root.previewError.length > 0
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: root.previewError
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: Theme.badgeRed
            }

            ColumnLayout {
                visible: root.hasGroup
                Layout.fillWidth: true
                spacing: 8
                ZAvatar {
                    Layout.alignment: Qt.AlignHCenter
                    size: 72
                    avatarUrl: root.previewAvatar
                    name: root.previewName
                    showStatusDot: false
                }
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    text: root.previewName
                    textFormat: Text.PlainText
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: I18n.t("%1 thành viên", "%1 members").arg(root.previewTotalMember)
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                    color: ThemeManager.secondaryTextColor
                }
                Text {
                    visible: root.previewDesc.length > 0
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    maximumLineCount: 4
                    elide: Text.ElideRight
                    id: previewDescText
                    text: ZaloClient.linkifyText(root.previewDesc)
                    textFormat: Text.StyledText
                    linkColor: Theme.linkColor
                    onLinkActivated: function(link) { ZaloClient.openLink(link); }
                    HoverHandler { cursorShape: previewDescText.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor }
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    color: ThemeManager.textColor
                }
                Row {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: -6
                    Repeater {
                        model: root.preview.members
                        ZAvatar {
                            id: previewMemberAvatar
                            required property SocialMemberView modelData
                            readonly property string mAvatar: previewMemberAvatar.modelData.avatar
                            readonly property string mName: previewMemberAvatar.modelData.name
                            size: 28
                            avatarUrl: previewMemberAvatar.mAvatar
                            name: previewMemberAvatar.mName
                            showStatusDot: false
                        }
                    }
                }
                Text {
                    textFormat: Text.PlainText
                    visible: root.previewNeedsApproval && !root.previewIsMember
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    text: I18n.t("Nhóm cần trưởng hoặc phó nhóm duyệt trước khi bạn vào nhóm.",
                                 "The owner or a deputy must approve you before you join.")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                    color: ThemeManager.secondaryTextColor
                }
                ZButton {
                    Layout.fillWidth: true
                    enabled: !root.previewJoining
                    text: root.previewIsMember ? I18n.t("Mở nhóm", "Open group")
                          : root.previewJoining ? I18n.t("Đang tham gia…", "Joining…")
                          : root.previewNeedsApproval ? I18n.t("Gửi yêu cầu tham gia", "Ask to join")
                          : I18n.t("Tham gia nhóm", "Join group")
                    onClicked: ZaloClient.groupAdmin.join()
                }
            }
            }
        }
    }
}
