pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

ZDialog {
    id: root
    objectName: "labelMembersDialog"
    parent: T.Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(Theme.dp(420), T.Overlay.overlay.width - Theme.dp(32))
    title: I18n.t("Hội thoại trong thẻ “%1”", "Chats in “%1”").arg(root.labelName)
    contentSpacing: Theme.dp(10)
    onClosed: ZaloClient.ui.closeLabelMembers()

    readonly property int labelId: ZaloClient.ui.labelMembersId
    readonly property LabelView currentLabel: {
        ZaloClient.labelRows.revision;
        return ZaloClient.labelRows.labelById(root.labelId);
    }
    readonly property string labelName: root.currentLabel !== null ? root.currentLabel.text : ""
    property list<var> candidates: []
    property var picked: ({})
    property int pickedCount: 0
    property string query: ""

    ListModel { id: memberModel }

    Timer {
        id: queryDebounce
        interval: 150
        onTriggered: root.rebuildRows()
    }

    function rebuildRows(): void {
        const q = TextUtils.lower(TextUtils.trimmed(root.query));
        const rows = q === "" ? root.candidates : TextUtils.rowsWithNameContaining(root.candidates, q);
        memberModel.clear();
        for (const row of rows) {
            memberModel.append({ convId: row.id, convName: row.name, convAvatar: row.avatar, convIsGroup: row.isGroup });
        }
    }

    function save(): void {
        ZaloClient.labels.setMembers(root.labelId, TextUtils.keysOf(root.picked));
        ZaloClient.ui.closeLabelMembers();
    }

    Component.onCompleted: {
        root.candidates = ZaloClient.labelMemberCandidates();
        const initial = ({});
        for (const row of root.candidates) {
            if (row.labelId === root.labelId) initial[row.id] = true;
        }
        root.picked = initial;
        root.pickedCount = TextUtils.keyCount(initial);
        root.rebuildRows();
        root.open();
    }

    ZTextField {
        id: searchField
        objectName: "labelMembersSearch"
        Layout.fillWidth: true
        placeholderText: I18n.t("Tìm hội thoại", "Search chats")
        onTextChanged: {
            root.query = searchField.text;
            if (searchField.text === "") {
                queryDebounce.stop();
                root.rebuildRows();
            } else {
                queryDebounce.restart();
            }
        }
    }

    ZText {
        objectName: "labelMembersCount"
        Layout.fillWidth: true
        font.pixelSize: Theme.fontCaption
        color: ThemeManager.secondaryTextColor
        text: I18n.t("Đã chọn %1 hội thoại", "%1 chats selected").arg(root.pickedCount)
    }

    ListView {
        id: memberList
        objectName: "labelMembersList"
        T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(340)
        clip: true
        reuseItems: true
        spacing: 2
        model: memberModel
        delegate: Rectangle {
            id: memberRow
            required property string convId
            required property string convName
            required property string convAvatar
            required property bool convIsGroup
            readonly property bool chosen: TextUtils.flagIn(root.picked, memberRow.convId)
            width: memberList.width
            height: Theme.dp(44)
            radius: Theme.dp(6)
            color: memberMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor

            function flip(): void {
                const next = TextUtils.toggledKey(root.picked, memberRow.convId);
                root.picked = next;
                root.pickedCount = TextUtils.keyCount(next);
            }

            MouseArea {
                id: memberMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: memberRow.flip()
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(6)
                anchors.rightMargin: Theme.dp(6)
                spacing: Theme.dp(10)

                ZCheckBox {
                    round: true
                    checked: memberRow.chosen
                    onToggled: memberRow.flip()
                }

                ZAvatar {
                    size: 32
                    avatarUrl: memberRow.convAvatar
                    name: memberRow.convName
                    isGroup: memberRow.convIsGroup
                    showStatusDot: false
                }

                ZText {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: memberRow.convName !== "" ? memberRow.convName
                          : (memberRow.convIsGroup ? I18n.t("Nhóm chưa đặt tên", "Unnamed group") : I18n.t("Người dùng Zalo", "Zalo user"))
                }
            }
        }

        ZEmptyState {
            anchors.centerIn: parent
            width: memberList.contentItem.width - Theme.dp(24)
            visible: memberList.count === 0
            iconName: "search"
            title: I18n.t("Không tìm thấy hội thoại", "No matching chats")
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(8)

        Item { Layout.fillWidth: true }

        ZButton {
            variant: "secondary"
            text: I18n.t("Hủy", "Cancel")
            onClicked: ZaloClient.ui.closeLabelMembers()
        }

        ZButton {
            objectName: "labelMembersSave"
            variant: "primary"
            text: I18n.t("Lưu", "Save")
            onClicked: root.save()
        }
    }
}
