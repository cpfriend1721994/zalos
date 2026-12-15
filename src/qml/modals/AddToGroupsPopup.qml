pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

ZPopup {
    id: root
    property string appliedQuery: ""
    objectName: "addToGroupsPopup"
    parent: T.Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(T.Overlay.overlay.width - 32, 380)
    height: Math.min(T.Overlay.overlay.height - 40, 520)
    modal: true
    padding: 16
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    property string userId: ""
    property string displayName: ""
    property list<var> groups: []
    property int groupCount: 0
    property var picked: ({})
    property int pickedCount: 0
    function matchingGroups(query: string): var {
        const q = TextUtils.lower(TextUtils.trimmed(query));
        if (q === "") return root.groups;
        return TextUtils.rowsWithNameContaining(root.groups, q);
    }
    function openFor(uid: string, name: string): void {
        root.userId = uid;
        root.displayName = name;
        root.open();
    }
    onAboutToShow: {
        groups = ZaloClient.groupsForInvite(root.userId);
        groupCount = groups.length;
        picked = ({});
        pickedCount = 0;
        groupSearch.text = "";
    }
    background: Rectangle {
        color: ThemeManager.surfaceColor
        radius: 12
        border.color: ThemeManager.borderColor
    }
    contentItem: ColumnLayout {
        spacing: 10
        ZText {
            Layout.fillWidth: true
            text: I18n.t("Thêm %1 vào nhóm", "Add %1 to groups").arg(root.displayName)
            elide: Text.ElideRight
            font.pixelSize: Theme.fontSubtitle
            font.weight: Font.DemiBold
        }
        ZTextField {
            id: groupSearch
            objectName: "groupPickerSearch"
            onTextChanged: {
                if (groupSearch.text === "") {
                    queryDebounce.stop();
                    root.appliedQuery = "";
                } else {
                    queryDebounce.restart();
                }
            }
            Layout.fillWidth: true
            placeholderText: I18n.t("Tìm nhóm", "Search groups")
            rightPadding: groupSearchClear.visible ? groupSearchClear.width + 8 : 10
            Keys.onEscapePressed: function(event: KeyEvent): void {
                if (groupSearch.length > 0) {
                    groupSearch.text = "";
                    event.accepted = true;
                } else {
                    event.accepted = false;
                }
            }
            ZIconButton {
                id: groupSearchClear
                objectName: "groupPickerSearchClear"
                anchors.right: groupSearch.right
                anchors.rightMargin: Theme.dp(4)
                anchors.verticalCenter: groupSearch.verticalCenter
                width: Theme.dp(28)
                height: Theme.dp(28)
                visible: groupSearch.length > 0
                iconName: "close"
                iconSize: 12
                tooltip: I18n.t("Xóa tìm kiếm", "Clear search")
                onClicked: {
                    groupSearch.text = "";
                    groupSearch.forceActiveFocus();
                }
            }
        }
        ListView {
            id: groupList
            T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            reuseItems: true
            spacing: 2
            model: root.matchingGroups(root.appliedQuery)
            delegate: Rectangle {
                id: groupRow
                GroupRowView {
                    id: groupView
                    source: groupRow.modelData
                }
                required property var modelData
                readonly property string groupId: groupView.groupId
                readonly property string groupName: groupView.name
                readonly property string groupAvatar: groupView.avatar
                readonly property bool groupIsMember: groupView.isMember
                readonly property bool chosen: TextUtils.flagIn(root.picked, groupRow.groupId)
                width: groupList.width
                height: Theme.dp(44)
                radius: Theme.dp(6)
                color: groupRowMouse.containsMouse && !groupRow.groupIsMember ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                opacity: groupRow.groupIsMember ? 0.6 : 1.0
                function flip(): void {
                    if (groupRow.groupIsMember) return;
                    const current = root.picked;
                    const groupKey = groupRow.groupId;
                    const next = TextUtils.toggledKey(current, groupKey);
                    root.picked = next;
                    root.pickedCount = TextUtils.keyCount(next);
                }
                MouseArea {
                    id: groupRowMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: groupRow.groupIsMember ? Qt.ArrowCursor : Qt.PointingHandCursor
                    onClicked: groupRow.flip()
                }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 6
                    anchors.rightMargin: 6
                    spacing: 10
                    ZCheckBox {
                        round: true
                        enabled: !groupRow.groupIsMember
                        checked: groupRow.groupIsMember || groupRow.chosen
                        onToggled: groupRow.flip()
                    }
                    ZAvatar {
                        size: 32
                        avatarUrl: groupRow.groupAvatar
                        name: groupRow.groupName
                        isGroup: true
                        memberCount: groupView.memberCount
                        memberAvatars: ZaloClient.groupComposite(groupRow.groupId, groupView.memberCount)
                        showStatusDot: false
                    }
                    ZText {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: groupRow.groupName
                    }
                    ZText {
                        visible: groupRow.groupIsMember
                        text: I18n.t("Đã tham gia", "Member")
                        font.pixelSize: Theme.fontCaption
                        color: ThemeManager.secondaryTextColor
                    }
                }
            }
            ZEmptyState {
                anchors.centerIn: parent
                width: groupList.contentItem.width - Theme.dp(24)
                visible: groupList.count === 0
                iconName: root.groupCount === 0 ? "add_to_group" : "search"
                title: root.groupCount === 0 ? I18n.t("Chưa có nhóm nào", "No groups yet")
                                                        : I18n.t("Không tìm thấy nhóm", "No matching groups")
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Item { Layout.fillWidth: true }
            ZButton {
                variant: "secondary"
                text: I18n.t("Hủy", "Cancel")
                onClicked: root.close()
            }
            ZButton {
                enabled: root.pickedCount > 0
                text: root.pickedCount > 0 ? I18n.t("Thêm (%1)", "Add (%1)").arg(root.pickedCount)
                                                  : I18n.t("Thêm", "Add")
                onClicked: {
                    ZaloClient.groupAdmin.inviteToGroups(root.userId, TextUtils.keysOf(root.picked));
                    root.close();
                }
            }
        }
    }

    Timer {
        id: queryDebounce
        interval: 150
        onTriggered: root.appliedQuery = groupSearch.text
    }
}
