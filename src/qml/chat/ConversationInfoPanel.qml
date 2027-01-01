pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    readonly property bool compactWindow: (Window.window ? Window.window.width : 1000) < Theme.dp(720)
    clip: true
    color: ThemeManager.surfaceColor

    readonly property int quickActionWidth: Math.max(Theme.dp48, Math.min(Theme.dp(104), Math.floor((width - Theme.dp24 - Theme.dp6 * (quickActions.gridColumns - 1)) / quickActions.gridColumns)))
    readonly property list<var> ttlLabels: [I18n.t("Tắt", "Off"), I18n.t("1 ngày", "1 day"),
        I18n.t("7 ngày", "7 days"), I18n.t("14 ngày", "14 days")]
    readonly property list<var> noMemberAvatars: []

    ConversationInfoPopups {
        id: popups
        anchors.fill: root
        groupDesc: infoView.groupDesc
        onChangePhotoRequested: groupPhotoDialog.open()
        onSaveReminderRequested: function(id: string, title: string, dateText: string, timeText: string, emoji: string, repeatIndex: int): void {
            infoView.saveReminder(id, title, dateText, timeText, emoji, repeatIndex);
        }
    }

    component QuickAction: ColumnLayout {
        id: qa
        required property string name
        required property string icon
        required property string caption
        required property bool usable
        required property bool lit
        required property bool danger
        readonly property int circleSize: Math.min(Theme.dp36, Math.max(Theme.dp28, root.quickActionWidth - Theme.dp6))

        objectName: qa.name
        spacing: Theme.dp6
        Layout.minimumWidth: root.quickActionWidth
        Layout.preferredWidth: root.quickActionWidth
        Layout.maximumWidth: root.quickActionWidth
        Layout.alignment: Qt.AlignTop

        ZIconButton {
            id: qaCircle
            objectName: "quickActionCircle"
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: qa.circleSize
            Layout.preferredHeight: qa.circleSize
            enabled: qa.usable
            opacity: qaCircle.enabled ? 1.0 : 0.5
            iconName: qa.icon
            iconColor: qa.danger ? Theme.dangerText : (qa.lit ? ThemeManager.accentTonalTextColor : ThemeManager.textColor)
            color: qa.lit ? ThemeManager.accentTonalColor
                             : (qaCircle.hovered ? ThemeManager.inputFillHoverColor : ThemeManager.inputFillColor)
            pressedScale: 1.0
            Accessible.name: qa.caption
            onClicked: quickActions.run(qa.name, qa)
        }

        ZHint {
            objectName: "quickActionCaption"
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            font.weight: Font.Medium
            text: qa.caption
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            elide: Text.ElideRight
            verticalAlignment: Text.AlignTop
        }
    }

    component InfoCard: Rectangle {
        id: card
        default property alias content: cardColumn.data
        property alias contentSpacing: cardColumn.spacing

        Layout.fillWidth: true
        Layout.leftMargin: Theme.dp10
        Layout.rightMargin: Theme.dp10
        implicitHeight: cardColumn.implicitHeight + Theme.dp12
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor

        ColumnLayout {
            id: cardColumn
            anchors.left: card.left
            anchors.right: card.right
            anchors.verticalCenter: card.verticalCenter
            anchors.leftMargin: Theme.dp6
            anchors.rightMargin: Theme.dp6
            spacing: Theme.dp4
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        ZScrollView {
            id: bodyScroll
            objectName: "infoScroll"
            ZScroll.vertical.objectName: "infoScrollBar"
            visible: infoView.detailSection === ""
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width

            ColumnLayout {
                width: bodyScroll.width
                spacing: Theme.dp10

                ZIconButton {
                    objectName: "infoBackButton"
                    visible: root.compactWindow
                    Layout.leftMargin: Theme.dp8
                    iconName: "arrow_left"
                    iconSize: 16
                    tooltip: I18n.t("Quay lại cuộc trò chuyện", "Back to the chat")
                    onClicked: ZaloClient.ui.toggleConversationInfo()
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.dp24
                    Layout.leftMargin: Theme.dp16
                    Layout.rightMargin: Theme.dp16
                    spacing: Theme.dp8

                    Item {
                        objectName: "infoAvatarBox"
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: Theme.dp(88)
                        Layout.preferredHeight: Theme.dp(88)

                        ZAvatar {
                            anchors.fill: parent
                            size: 88
                            avatarUrl: ZaloClient.currentConversationAvatar
                            name: ZaloClient.currentConversationName
                            colorKey: ZaloClient.currentConversationId
                            isGroup: ZaloClient.currentConversationIsGroup
                            isVerified: ZaloClient.currentConversationIsOfficial || ZaloClient.currentConversationIsCloud
                            memberCount: ZaloClient.currentConversationMemberCount
                            memberAvatars: ZaloClient.currentConversationIsGroup ? ZaloClient.groupComposite(ZaloClient.currentConversationId, ZaloClient.currentConversationMemberCount) : root.noMemberAvatars
                        }

                        MouseArea {
                            id: mouseAreaTip1
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: (!ZaloClient.currentConversationIsGroup || ZaloClient.currentConversationAvatar !== "")
                                         ? Qt.PointingHandCursor : Qt.ArrowCursor
                            onClicked: infoView.openAvatar()
                            ZLazyTip {
                                host: mouseAreaTip1
                                shown: mouseAreaTip1.containsMouse && (!ZaloClient.currentConversationIsGroup || ZaloClient.currentConversationAvatar !== "")
                                text: ZaloClient.currentConversationAvatar === ""
                                          ? I18n.t("Xem thông tin cá nhân", "View profile")
                                          : (ZaloClient.currentConversationIsGroup
                                                 ? I18n.t("Xem ảnh đại diện nhóm", "View group avatar")
                                                 : I18n.t("Xem ảnh đại diện", "View profile picture"))
                            }
                        }

                        ZFilePicker {
                            id: groupPhotoDialog
                            title: I18n.t("Chọn ảnh nhóm", "Choose the group photo")
                            nameFilters: [I18n.t("Hình ảnh (*.jpg *.jpeg *.png *.webp)", "Images (*.jpg *.jpeg *.png *.webp)")]
                            onAccepted: popups.openInfoEditorWithAvatar(groupPhotoDialog.selectedFile)
                            onRejected: popups.openInfoEditorDialog()
                        }
                    }

                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.fillWidth: true
                        Layout.topMargin: Theme.dp4
                        spacing: Theme.dp8

                        Item {
                            visible: renameButton.visible
                            Layout.preferredWidth: Theme.dp24
                            Layout.preferredHeight: Theme.dp24
                        }

                        ZTitle {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: ZaloClient.currentConversationIsDeleted ? I18n.t("Người dùng Zalo", "Zalo user") : ZaloClient.currentConversationName
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }

                        ZIconButton {
                            id: renameButton
                            visible: infoView.canRename
                            Layout.preferredWidth: Theme.dp24
                            Layout.preferredHeight: Theme.dp24
                            iconName: "edit"
                            iconSize: 14
                            iconColor: ThemeManager.secondaryTextColor
                            tooltip: ZaloClient.currentConversationIsGroup ? I18n.t("Sửa tên và mô tả nhóm", "Edit group name and description")
                                                                           : I18n.t("Đổi biệt danh", "Edit alias")
                            onClicked: popups.openInfoEditor()
                        }
                    }

                    Rectangle {
                        visible: infoView.isCommunity
                        Layout.alignment: Qt.AlignHCenter
                        implicitWidth: communityBadgeRow.implicitWidth + Theme.dp16
                        implicitHeight: communityBadgeRow.implicitHeight + Theme.dp6
                        radius: Theme.dp10
                        color: ThemeManager.inputFillColor
                        border.color: ThemeManager.borderColor
                        border.width: 1

                        RowLayout {
                            id: communityBadgeRow
                            anchors.centerIn: parent
                            spacing: Theme.dp4
                            ZIcon { name: "group"; size: 12; color: Theme.linkColor }
                            ZHint {
                                font.weight: Font.DemiBold
                                text: I18n.t("Cộng đồng", "Community")
                            }
                        }
                    }

                    ZNote {
                        visible: ZaloClient.currentConversationIsGroup && infoView.groupDesc !== ""
                        horizontalAlignment: Text.AlignHCenter
                        maximumLineCount: 3
                        elide: Text.ElideRight
                        text: infoView.groupDesc
                    }
                }

                GridLayout {
                    objectName: "infoQuickActions"
                    Layout.alignment: Qt.AlignHCenter
                    Layout.leftMargin: Theme.dp12
                    Layout.rightMargin: Theme.dp12
                    Layout.topMargin: Theme.dp8
                    Layout.bottomMargin: Theme.dp4
                    columns: quickActions.gridColumns
                    rowSpacing: Theme.dp10
                    columnSpacing: Theme.dp6

                    Repeater {
                        model: InfoActionModel {
                            id: quickActions
                            onReportRequested: function(anchor: Item): void { popups.openReportMenu(anchor); }
                            onLeaveRequested: popups.openLeaveGroup()
                        }
                        delegate: QuickAction {}
                    }
                }

                InfoCard {
                    visible: infoView.hasConversation
                    contentSpacing: Theme.dp6

                    RowLayout {
                        objectName: "autoDeleteSection"
                        visible: infoView.hasConversation && !ZaloClient.currentConversationIsCloud && !ZaloClient.currentConversationIsOfficial
                        Layout.fillWidth: true
                        Layout.leftMargin: Theme.dp4
                        Layout.rightMargin: Theme.dp4
                        Layout.topMargin: Theme.dp2
                        Layout.bottomMargin: Theme.dp2
                        spacing: Theme.dp8

                        ZIcon { name: "timer"; size: 16; color: Theme.linkColor }
                        ZText {
                            Layout.fillWidth: true
                            text: I18n.t("Tin nhắn tự xóa", "Disappearing messages")
                            font.pixelSize: Theme.fontCompact
                            font.weight: Font.DemiBold
                            wrapMode: Text.Wrap
                            Layout.minimumWidth: Theme.dp(90)
                        }
                        ZComboBox {
                            objectName: "ttlCombo"
                            chromeMinimumWidth: Theme.dp(72)
                            model: root.ttlLabels
                            currentIndex: infoView.ttlIndex
                            onActivated: function(idx: int): void { infoView.setTtlIndex(idx); }
                        }
                    }

                    ColumnLayout {
                        visible: infoView.hasConversation
                        Layout.fillWidth: true
                        spacing: Theme.dp4

                        InfoSectionHeader {
                            objectName: "infoSectionReminders"
                            iconName: "reminder"
                            title: I18n.t("Nhắc hẹn", "Reminders")
                            count: ZaloClient.reminderBoard.items.length
                            showAdd: true
                            addTip: I18n.t("Thêm nhắc hẹn", "Add reminder")
                            onClicked: infoView.detailSection = "reminders"
                            onAddRequested: popups.openReminderEditor("", "", "", 0, 0)
                        }

                        Repeater {
                            model: VariantRowModel { rows: TextUtils.sliceList(ZaloClient.reminderBoard.items, 0, 3) }
                            delegate: InfoReminderRow {
                                id: remRow
                                required property string title
                                required property real startTime
                                required property string id
                                Layout.fillWidth: true
                                reminderId: remRow.id
                                reminderTitle: remRow.title
                                reminderTime: remRow.startTime
                                showTip: true
                                onRemoveRequested: popups.confirmRemoveReminder(remRow.id)
                            }
                        }
                    }
                }

                InfoCard {
                    visible: ZaloClient.currentConversationIsGroup && infoView.hasConversation

                    InfoMembersSection {
                        Layout.fillWidth: true
                        memberPreview: infoView.memberPreview
                        membersCount: infoView.membersCount
                        myRole: infoView.myRole
                        menuOpenFor: popups.openMemberMenuFor
                        onDetailRequested: infoView.detailSection = "members"
                        onMemberMenuRequested: function(anchor: Item, id: string, name: string, role: string): void {
                            popups.openMemberMenu(anchor, id, name, role);
                        }
                    }
                }

                InfoCard {
                    visible: infoView.hasConversation

                    InfoSharedPreviews {
                        Layout.fillWidth: true
                        info: infoView
                        onSectionRequested: function(section: string): void { infoView.detailSection = section; }
                        onOpenViewerRequested: function(msgId: string): void { infoView.openViewer(msgId); }
                    }
                }

                Item { Layout.preferredHeight: Theme.dp12 }
            }
        }

        Loader {
            objectName: "infoDetailLoader"
            Layout.fillWidth: true
            Layout.fillHeight: true
            active: infoView.detailSection !== ""
            visible: active
            sourceComponent: ConversationInfoDetailView {
                info: infoView
                totalMemberCount: ZaloClient.currentConversationMemberCount
                onBackRequested: infoView.detailSection = ""
                onAddReminderRequested: popups.openReminderEditor("", "", "", 0, 0)
                onDeleteReminderRequested: function(id: string): void { popups.confirmRemoveReminder(id); }
                onOpenViewerRequested: function(msgId: string): void { infoView.openViewer(msgId); }
                onMemberMenuRequested: function(anchor: Item, id: string, name: string, role: string): void {
                    popups.openMemberMenu(anchor, id, name, role);
                }
            }
        }
    }

    ConversationInfoView {
        id: infoView
        client: ZaloClient
        active: root.visible
        onViewerRequested: function(items: var, index: int): void { ImageViewerState.show(items, index); }
        onViewerUpgraded: function(shownUrl: string, items: var): void { ImageViewerState.replaceShown(shownUrl, items); }
    }
}
