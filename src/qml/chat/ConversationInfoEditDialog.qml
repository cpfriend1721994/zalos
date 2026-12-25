pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

ZDialog {
    id: infoEditDialog
    required property string groupDesc
    signal changePhotoRequested()
    objectName: "infoEditDialog"
    parent: T.Overlay.overlay
    anchors.centerIn: T.Overlay.overlay
    width: T.Overlay.overlay ? Math.min(Theme.dp(380), T.Overlay.overlay.width - Theme.dp(32)) : Theme.dp(380)
    title: ZaloClient.currentConversationIsGroup ? I18n.t("Sửa thông tin nhóm", "Edit group info") : I18n.t("Đổi biệt danh", "Edit alias")
    titleCentered: true
    contentSpacing: Theme.dp(12)

    property url pendingAvatarUrl: ""
    property string pendingAvatarPath: ""
    property string saveNewName: ""
    property string saveNewDesc: ""

    function openEditor(): void {
        nameField.text = ZaloClient.currentConversationName;
        descArea.text = infoEditDialog.groupDesc;
        infoEditDialog.pendingAvatarUrl = "";
        infoEditDialog.pendingAvatarPath = "";
        infoEditDialog.open();
    }

    function sameText(a: string, b: string): bool {
        return a === b;
    }

    function save(): void {
        infoEditDialog.saveNewName = TextUtils.trimmed(nameField.text);
        const oldName = TextUtils.trimmed(ZaloClient.currentConversationName);
        const nameChanged = !infoEditDialog.sameText(infoEditDialog.saveNewName, oldName);
        const nameToSave = infoEditDialog.saveNewName;
        if (nameChanged) {
            if (ZaloClient.currentConversationIsGroup) {
                if (nameToSave !== "") ZaloClient.groupAdmin.changeGroupName(ZaloClient.currentConversationId, nameToSave);
            } else {
                ZaloClient.changeFriendAlias(ZaloClient.currentConversationId, nameToSave);
            }
        }
        infoEditDialog.saveNewDesc = TextUtils.trimmed(descArea.text);
        const oldDesc = TextUtils.trimmed(infoEditDialog.groupDesc);
        const descChanged = !infoEditDialog.sameText(infoEditDialog.saveNewDesc, oldDesc);
        const rawDesc = descArea.text;
        if (ZaloClient.currentConversationIsGroup && descChanged) {
            ZaloClient.groupAdmin.changeGroupDescription(ZaloClient.currentConversationId, rawDesc);
        }
        const avatarPath = infoEditDialog.pendingAvatarPath;
        if (ZaloClient.currentConversationIsGroup && avatarPath !== "") {
            ZaloClient.groupAdmin.changeGroupAvatar(ZaloClient.currentConversationId, avatarPath);
        }
        infoEditDialog.pendingAvatarUrl = "";
        infoEditDialog.pendingAvatarPath = "";
        infoEditDialog.close();
    }

    ColumnLayout {
        visible: ZaloClient.currentConversationIsGroup
        Layout.fillWidth: true
        spacing: Theme.dp(6)

        ZText {
            font.weight: Font.DemiBold
            text: I18n.t("Ảnh nhóm", "Group photo")
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(10)

            ColumnLayout {
                spacing: Theme.dp(4)

                ZAvatar {
                    Layout.alignment: Qt.AlignHCenter
                    size: 56
                    avatarUrl: ZaloClient.currentConversationAvatar
                    name: ZaloClient.currentConversationName
                    isGroup: true
                    memberCount: ZaloClient.currentConversationMemberCount
                    memberAvatars: ZaloClient.groupComposite(ZaloClient.currentConversationId, ZaloClient.currentConversationMemberCount)
                }

                ZText {
                    Layout.alignment: Qt.AlignHCenter
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                    text: I18n.t("Hiện tại", "Current")
                }
            }

            ZIcon {
                name: "chevron_right"
                size: 16
                color: ThemeManager.secondaryTextColor
            }

            ColumnLayout {
                spacing: Theme.dp(4)

                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    width: Theme.dp(56)
                    height: Theme.dp(56)
                    radius: width / 2
                    color: ThemeManager.inputFillColor
                    border.color: ThemeManager.borderColor
                    border.width: 1
                    clip: true

                    Image {
                        anchors.fill: parent
                        visible: infoEditDialog.pendingAvatarPath !== ""
                        source: infoEditDialog.pendingAvatarUrl
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        sourceSize.width: Theme.dp(112)
                    }

                    ZIcon {
                        anchors.centerIn: parent
                        visible: infoEditDialog.pendingAvatarPath === ""
                        name: "photo_camera"
                        size: 18
                        color: ThemeManager.secondaryTextColor
                    }
                }

                ZText {
                    Layout.alignment: Qt.AlignHCenter
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                    text: infoEditDialog.pendingAvatarPath !== "" ? I18n.t("Mới", "New")
                                                                       : I18n.t("Chưa chọn", "Not chosen")
                }
            }

            Item { Layout.fillWidth: true }

            ZButton {
                objectName: "infoEditAvatar"
                variant: "secondary"
                iconName: "photo_camera"
                text: I18n.t("Đổi ảnh", "Change photo")
                onClicked: {
                    infoEditDialog.close();
                    infoEditDialog.changePhotoRequested();
                }
            }
        }
    }

    ZText {
        Layout.fillWidth: true
        font.weight: Font.DemiBold
        text: ZaloClient.currentConversationIsGroup ? I18n.t("Tên nhóm", "Group name") : I18n.t("Biệt danh", "Alias")
    }

    ZTextField {
        id: nameField
        objectName: "infoEditName"
        Layout.fillWidth: true
        placeholderText: ZaloClient.currentConversationIsGroup ? I18n.t("Tên nhóm", "Group name") : I18n.t("Biệt danh", "Alias")
    }

    ZText {
        visible: ZaloClient.currentConversationIsGroup
        Layout.fillWidth: true
        font.weight: Font.DemiBold
        text: I18n.t("Mô tả", "Description")
    }

    Rectangle {
        visible: ZaloClient.currentConversationIsGroup
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(104)
        radius: Theme.radiusSmall
        color: ThemeManager.inputFillColor
        border.color: descArea.activeFocus ? Theme.zaloBlue : ThemeManager.borderColor
        border.width: 1

        ZTextArea {
            id: descArea
            objectName: "infoEditDesc"
            anchors.fill: parent
            anchors.margins: Theme.dp(10)
            placeholderText: I18n.t("Thêm mô tả cho nhóm", "Add a group description")
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(8)

        Item { Layout.fillWidth: true }

        ZButton {
            objectName: "infoEditCancel"
            variant: "secondary"
            text: I18n.t("Hủy", "Cancel")
            onClicked: infoEditDialog.close()
        }

        ZButton {
            objectName: "infoEditSave"
            variant: "secondary"
            text: I18n.t("Lưu", "Save")
            onClicked: infoEditDialog.save()
        }
    }
}
