pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Item {
    id: detail

    required property string section
    required property list<var> reminders
    required property list<var> members
    required property int totalMemberCount
    required property string myRole
    required property list<var> sharedMedia
    required property list<var> sharedFiles
    required property list<var> sharedLinks

    property bool searchOpen: false
    property string searchQuery: ""
    property bool linkPreviews: false

    signal backRequested()
    signal addReminderRequested()
    signal deleteReminderRequested(string id)
    signal openViewerRequested(string msgId)
    signal memberMenuRequested(Item anchor, string id, string name, string role)

    readonly property ConversationSharedModel sharedStore: ConversationSharedModel {
        id: sharedStore
        english: I18n.currentLanguage === "en"
    }

    readonly property ConversationSharedFilterModel filteredModel: ConversationSharedFilterModel {
        id: filteredModel
        source: detail.sharedStore
        category: detail.section
        searchQuery: detail.searchQuery
    }

    onRemindersChanged: detail.sharedStore.setCategoryItems("reminders", detail.reminders)
    onMembersChanged: detail.sharedStore.setCategoryItems("members", detail.members)
    onSharedMediaChanged: detail.sharedStore.setCategoryItems("media", detail.sharedMedia)
    onSharedFilesChanged: detail.sharedStore.setCategoryItems("files", detail.sharedFiles)
    onSharedLinksChanged: detail.sharedStore.setCategoryItems("links", detail.sharedLinks)
    Component.onCompleted: {
        detail.sharedStore.setCategoryItems("reminders", detail.reminders);
        detail.sharedStore.setCategoryItems("members", detail.members);
        detail.sharedStore.setCategoryItems("media", detail.sharedMedia);
        detail.sharedStore.setCategoryItems("files", detail.sharedFiles);
        detail.sharedStore.setCategoryItems("links", detail.sharedLinks);
    }

    readonly property int displayCount: detail.section === "members"
        ? Math.max(detail.totalMemberCount, detail.members.length)
        : detail.filteredModel.sourceCount

    readonly property string sectionTitle: {
        switch (detail.section) {
        case "reminders": return I18n.t("Nhắc hẹn", "Reminders");
        case "members": return I18n.t("Thành viên", "Members");
        case "media": return I18n.t("Ảnh/Video", "Photos/Videos");
        case "files": return I18n.t("File", "Files");
        case "links": return I18n.t("Link", "Links");
        default: return "";
        }
    }

    readonly property string searchHint: {
        switch (detail.section) {
        case "reminders": return I18n.t("Tìm nhắc hẹn…", "Search reminders…");
        case "members": return I18n.t("Tìm thành viên…", "Search members…");
        case "media": return I18n.t("Tìm ảnh/video…", "Search photos/videos…");
        case "files": return I18n.t("Tìm file…", "Search files…");
        case "links": return I18n.t("Tìm link…", "Search links…");
        default: return I18n.t("Tìm kiếm…", "Search…");
        }
    }

    readonly property string emptyIcon: {
        switch (detail.section) {
        case "reminders": return "reminder";
        case "members": return "group";
        case "media": return "image";
        case "files": return "file";
        case "links": return "link";
        default: return "search";
        }
    }

    readonly property string emptyTitle: {
        switch (detail.section) {
        case "reminders": return I18n.t("Chưa có nhắc hẹn nào", "No reminders yet");
        case "members": return I18n.t("Chưa có thành viên nào", "No members yet");
        case "media": return I18n.t("Chưa có ảnh hoặc video nào", "No photos or videos yet");
        case "files": return I18n.t("Chưa có tệp nào", "No files yet");
        case "links": return I18n.t("Chưa có liên kết nào", "No links yet");
        default: return I18n.t("Chưa có mục nào", "Nothing here yet");
        }
    }

    readonly property string emptySubtitle: {
        switch (detail.section) {
        case "reminders": return I18n.t("Chọn Nhắc tôi trên một tin nhắn để đặt lịch nhắc.",
                                        "Choose Remind me on a message to set a reminder.");
        case "media": return I18n.t("Ảnh và video đã gửi trong cuộc trò chuyện sẽ hiện ở đây.",
                                    "Photos and videos shared in this chat appear here.");
        case "files": return I18n.t("Tệp đã gửi trong cuộc trò chuyện sẽ hiện ở đây.",
                                    "Files shared in this chat appear here.");
        case "links": return I18n.t("Liên kết đã gửi trong cuộc trò chuyện sẽ hiện ở đây.",
                                    "Links shared in this chat appear here.");
        default: return "";
        }
    }

    component MonthHeader: ZText {
        id: monthHeader
        required property string section
        objectName: "infoMonthHeader"
        height: monthHeader.section !== "" ? Theme.dp(28) : 0
        leftPadding: Theme.dp(4)
        verticalAlignment: Text.AlignVCenter
        text: monthHeader.section
        font.pixelSize: Theme.fontCaption
        font.weight: Font.DemiBold
        color: ThemeManager.secondaryTextColor
    }

    onSectionChanged: {
        detail.searchOpen = false;
        detail.searchQuery = "";
        detailSearchField.text = "";
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            id: detailHeader
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(48)
            color: ThemeManager.surfaceColor

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(8)
                anchors.rightMargin: Theme.dp(8)
                spacing: Theme.dp(6)

                ZIconButton {
                    objectName: "infoDetailBack"
                    iconName: "arrow_left"
                    iconSize: 18
                    tooltip: I18n.t("Quay lại thông tin hội thoại", "Back to conversation info")
                    onClicked: detail.backRequested()
                }

                ZIcon {
                    visible: !detail.searchOpen
                    name: detail.emptyIcon
                    size: 16
                    color: Theme.zaloBlue
                }

                ZText {
                    visible: !detail.searchOpen
                    Layout.fillWidth: true
                    text: detail.sectionTitle + " (" + detail.displayCount + ")"
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                ZSearchField {
                    id: detailSearchField
                    objectName: "infoDetailSearchField"
                    visible: detail.searchOpen
                    Layout.fillWidth: true
                    showIcon: false
                    placeholderText: detail.searchHint
                    onSearchRequested: function(query: string): void { detail.searchQuery = query; }
                    Keys.onEscapePressed: {
                        detail.searchOpen = false;
                        detail.searchQuery = "";
                        detailSearchField.text = "";
                    }
                }

                ZIconButton {
                    objectName: "infoDetailAddReminder"
                    visible: detail.section === "reminders" && !detail.searchOpen
                    iconName: "plus"
                    iconSize: 18
                    tooltip: I18n.t("Thêm nhắc hẹn", "Add reminder")
                    onClicked: detail.addReminderRequested()
                }

                ZIconButton {
                    objectName: "infoDetailLinkPreviews"
                    visible: detail.section === "links" && !detail.searchOpen && detail.sharedStore.hasLinkPreviews
                    iconName: "image"
                    iconSize: 18
                    highlighted: detail.linkPreviews
                    iconColor: detail.linkPreviews ? Theme.zaloBlue : ThemeManager.textColor
                    tooltip: detail.linkPreviews ? I18n.t("Ẩn xem trước link", "Hide link previews")
                                                 : I18n.t("Xem trước tất cả link", "Show link previews")
                    onClicked: detail.linkPreviews = !detail.linkPreviews
                }

                ZIconButton {
                    objectName: "infoDetailSearch"
                    iconName: detail.searchOpen ? "close" : "search"
                    iconSize: 18
                    tooltip: detail.searchOpen ? I18n.t("Đóng tìm kiếm", "Close search") : I18n.t("Tìm kiếm", "Search")
                    onClicked: {
                        detail.searchOpen = !detail.searchOpen;
                        if (detail.searchOpen) {
                            detailSearchField.forceActiveFocus();
                        } else {
                            detail.searchQuery = "";
                            detailSearchField.text = "";
                        }
                    }
                }
            }
        }

        Item {
            id: detailBody
            Layout.fillWidth: true
            Layout.fillHeight: true

            ZEmptyState {
                anchors.centerIn: detailBody
                width: Math.min(detailBody.width - Theme.dp(32), Theme.dp(260))
                visible: detail.filteredModel.count === 0
                iconName: detail.searchQuery !== "" ? "search" : detail.emptyIcon
                title: detail.searchQuery !== ""
                       ? I18n.t("Không tìm thấy kết quả", "No matching results")
                       : detail.emptyTitle
                subtitle: detail.searchQuery !== ""
                          ? I18n.t("Thử từ khóa khác để tìm kiếm.", "Try a different search keyword.")
                          : detail.emptySubtitle
            }

            ListView {
                id: remindersList
                visible: detail.section === "reminders" && detail.filteredModel.count > 0
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(12)
                spacing: Theme.dp(2)
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                reuseItems: true
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                model: detail.section === "reminders" ? detail.filteredModel : null
                delegate: Rectangle {
                    id: remItem
                    required property string title
                    required property real startTime
                    required property string id
                    width: remindersList.width - Theme.dp(12)
                    height: Math.max(Theme.dp(44), remCol.implicitHeight + Theme.dp(10))
                    radius: Theme.dp(6)
                    color: remHover.hovered ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    HoverHandler { id: remHover }
                    MouseArea {
                        anchors.fill: remItem
                        cursorShape: Qt.PointingHandCursor
                        onClicked: ZaloClient.reminderBoard.openDetail(remItem.id)
                    }
                    RowLayout {
                        id: remCol
                        anchors.fill: parent
                        anchors.leftMargin: Theme.dp(4)
                        anchors.rightMargin: Theme.dp(4)
                        spacing: Theme.dp(8)
                        ZIcon { name: "reminder"; size: 16; color: ThemeManager.iconColor }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Text {
                                id: remDetailTitle
                                Layout.fillWidth: true
                                text: ZaloClient.linkifyText(remItem.title)
                                textFormat: Text.StyledText
                                linkColor: Theme.linkColor
                                onLinkActivated: function(link: string): void { ZaloClient.openLink(link); }
                                HoverHandler { cursorShape: remDetailTitle.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor }
                                wrapMode: Text.WordWrap
                                maximumLineCount: 3
                                elide: Text.ElideRight
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontBody
                                color: ThemeManager.textColor
                            }
                            ZText {
                                Layout.fillWidth: true
                                visible: text !== ""
                                text: TextUtils.dueLabel(remItem.startTime, I18n.currentLanguage === "en")
                                font.pixelSize: Theme.fontCaption
                                color: ThemeManager.secondaryTextColor
                            }
                        }
                        Rectangle {
                            Layout.preferredWidth: Theme.dp(26)
                            Layout.preferredHeight: Theme.dp(26)
                            radius: width / 2
                            opacity: remHover.hovered || InputActivity.touchActive ? 1 : 0
                            color: remDelMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                            ZIcon { anchors.centerIn: parent; name: "trash"; size: 14; color: Theme.badgeRed }
                            MouseArea {
                                id: remDelMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: detail.deleteReminderRequested(remItem.id)
                            }
                        }
                    }
                }
            }

            ListView {
                id: membersList
                visible: detail.section === "members" && detail.filteredModel.count > 0
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(12)
                spacing: Theme.dp(2)
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                reuseItems: true
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                model: detail.section === "members" ? detail.filteredModel : null
                delegate: Rectangle {
                    id: memberItem
                    required property string id
                    required property string name
                    required property string avatar
                    required property string role
                    required property bool isMe
                    readonly property string memberId: memberItem.id
                    readonly property string memberName: memberItem.name
                    readonly property string memberAvatar: memberItem.avatar
                    readonly property string memberRole: memberItem.role !== "" ? memberItem.role : "member"
                    readonly property bool memberIsMe: memberItem.isMe
                    readonly property bool canManage: !memberItem.memberIsMe
                        && (detail.myRole === "owner" || (detail.myRole === "admin" && memberItem.memberRole === "member"))
                    width: membersList.width - Theme.dp(12)
                    height: Math.max(Theme.dp(44), memberRow.implicitHeight + Theme.dp(8))
                    radius: Theme.dp(6)
                    color: memberHover.hovered ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    HoverHandler { id: memberHover }

                    RowLayout {
                        id: memberRow
                        anchors.fill: parent
                        anchors.leftMargin: Theme.dp(4)
                        anchors.rightMargin: Theme.dp(4)
                        spacing: Theme.dp(8)
                        ZAvatar {
                            size: 32
                            avatarUrl: memberItem.memberAvatar
                            name: memberItem.memberName
                            showStatusDot: false
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            ZText {
                                Layout.fillWidth: true
                                text: (memberItem.memberName !== "" ? memberItem.memberName : I18n.t("Đang tải tên…", "Loading name…"))
                                      + (memberItem.memberIsMe ? I18n.t(" (Bạn)", " (You)") : "")
                                elide: Text.ElideRight
                                color: memberItem.memberName !== "" ? ThemeManager.textColor : ThemeManager.secondaryTextColor
                            }
                            ZText {
                                visible: memberItem.memberRole !== "member"
                                text: memberItem.memberRole === "owner" ? I18n.t("Trưởng nhóm", "Owner") : I18n.t("Phó nhóm", "Deputy")
                                font.pixelSize: Theme.fontCaption
                                color: Theme.zaloBlue
                            }
                        }
                        Rectangle {
                            id: detailMoreBtn
                            visible: memberItem.canManage && memberHover.hovered
                            Layout.preferredWidth: Theme.dp(26)
                            Layout.preferredHeight: Theme.dp(26)
                            radius: width / 2
                            color: detailMoreMouse.containsMouse ? ThemeManager.selectedColor : ThemeManager.hoverClearColor
                            ZIcon { anchors.centerIn: parent; name: "more_horiz"; size: 16; color: ThemeManager.secondaryTextColor }
                            MouseArea {
                                id: detailMoreMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: detail.memberMenuRequested(detailMoreBtn, memberItem.memberId, memberItem.memberName, memberItem.memberRole)
                            }
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        z: -1
                        cursorShape: Qt.PointingHandCursor
                        onClicked: if (!memberItem.memberIsMe) ZaloClient.viewProfile(memberItem.memberId)
                    }
                }
            }

            GridView {
                id: mediaGrid
                visible: detail.section === "media" && detail.filteredModel.count > 0
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(16)
                anchors.rightMargin: Theme.dp(16) - mediaGrid.gap
                readonly property int cols: 4
                readonly property int gap: Theme.dp(4)
                cellWidth: Math.floor(width / cols)
                cellHeight: cellWidth
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                reuseItems: true
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                model: detail.section === "media" ? detail.filteredModel : null
                delegate: Item {
                    id: mediaCell
                    required property string msgId
                    required property string thumb
                    required property bool isVideo
                    width: mediaGrid.cellWidth - mediaGrid.gap
                    height: mediaGrid.cellHeight - mediaGrid.gap
                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.dp(4)
                        color: Theme.mediaPlaceholder
                        ZIcon {
                            anchors.centerIn: parent
                            visible: mediaThumb.status !== Image.Ready && !mediaCell.isVideo
                            name: "image"
                            size: 20
                            color: ThemeManager.secondaryTextColor
                        }
                    }
                    Image {
                        id: mediaThumb
                        anchors.fill: parent
                        source: mediaCell.thumb !== "" ? MediaSource.toSource(mediaCell.thumb) : ""
                        asynchronous: true
                        fillMode: Image.PreserveAspectCrop
                        sourceSize.width: 180
                        clip: true
                    }
                    ZIcon {
                        visible: mediaCell.isVideo
                        anchors.centerIn: parent
                        name: "play"
                        size: 20
                        color: "#FFFFFF"
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: detail.openViewerRequested(mediaCell.msgId)
                    }
                }
            }

            ListView {
                id: filesList
                visible: detail.section === "files" && detail.filteredModel.count > 0
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(12)
                spacing: Theme.dp(2)
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                reuseItems: true
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                model: detail.section === "files" ? detail.filteredModel : null
                section.property: "monthText"
                section.delegate: MonthHeader {}
                delegate: Rectangle {
                    id: fileItem
                    required property string title
                    required property string url
                    required property string ext
                    required property string fileSizeText
                    required property string timeText
                    readonly property string metaText: fileItem.fileSizeText !== "" && fileItem.timeText !== ""
                                                       ? fileItem.fileSizeText + " · " + fileItem.timeText
                                                       : fileItem.fileSizeText + fileItem.timeText
                    width: filesList.width - Theme.dp(12)
                    height: Theme.dp(48)
                    radius: Theme.dp(6)
                    color: fileMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.dp(4)
                        anchors.rightMargin: Theme.dp(4)
                        spacing: Theme.dp(8)
                        Rectangle {
                            id: fileTypeTile
                            objectName: "infoFileTypeTile"
                            Layout.preferredWidth: Theme.dp(32)
                            Layout.preferredHeight: Theme.dp(32)
                            radius: Theme.dp(4)
                            color: Theme.fileTypeColor(fileItem.ext)
                            ZText {
                                anchors.centerIn: parent
                                width: fileTypeTile.width - Theme.dp(4)
                                horizontalAlignment: Text.AlignHCenter
                                text: TextUtils.substring(TextUtils.upper(fileItem.ext !== "" ? fileItem.ext : "file"), 0, 4)
                                color: "#FFFFFF"
                                font.pixelSize: Theme.fontTiny
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            ZText {
                                Layout.fillWidth: true
                                text: fileItem.title
                                elide: Text.ElideMiddle
                                font.pixelSize: Theme.fontBody
                            }
                            ZText {
                                Layout.fillWidth: true
                                visible: fileItem.metaText !== ""
                                text: fileItem.metaText
                                elide: Text.ElideRight
                                font.pixelSize: Theme.fontCaption
                                color: ThemeManager.secondaryTextColor
                            }
                        }
                    }
                    MouseArea {
                        id: fileMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: ZaloClient.files.open(fileItem.url, fileItem.title)
                    }
                }
            }

            ListView {
                id: linksList
                visible: detail.section === "links" && detail.filteredModel.count > 0
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(12)
                spacing: Theme.dp(2)
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                reuseItems: true
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                model: detail.section === "links" ? detail.filteredModel : null
                section.property: "monthText"
                section.delegate: MonthHeader {}
                delegate: Rectangle {
                    id: linkItem
                    required property string title
                    required property string url
                    required property string thumb
                    readonly property bool showPreview: detail.linkPreviews && linkItem.thumb !== "" && linkPreviewImg.status !== Image.Error
                    width: linksList.width - Theme.dp(12)
                    height: (linkItem.showPreview ? linkPreviewBox.height + Theme.dp(6) : 0)
                            + Math.max(Theme.dp(44), linkCol.implicitHeight + Theme.dp(10))
                    radius: Theme.dp(6)
                    color: linkMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    Rectangle {
                        id: linkPreviewBox
                        objectName: "infoLinkPreview"
                        visible: linkItem.showPreview
                        anchors.top: linkItem.top
                        anchors.left: linkItem.left
                        anchors.right: linkItem.right
                        anchors.topMargin: Theme.dp(4)
                        anchors.leftMargin: Theme.dp(4)
                        anchors.rightMargin: Theme.dp(4)
                        height: Math.round(width * 9 / 16)
                        radius: Theme.dp(6)
                        color: Theme.mediaPlaceholder
                        clip: true
                        Image {
                            id: linkPreviewImg
                            anchors.fill: parent
                            source: detail.linkPreviews && linkItem.thumb !== "" ? MediaSource.toSource(linkItem.thumb) : ""
                            asynchronous: true
                            fillMode: Image.PreserveAspectCrop
                            sourceSize.width: 480
                        }
                    }
                    RowLayout {
                        anchors.left: linkItem.left
                        anchors.right: linkItem.right
                        anchors.bottom: linkItem.bottom
                        height: Math.max(Theme.dp(44), linkCol.implicitHeight + Theme.dp(10))
                        anchors.leftMargin: Theme.dp(4)
                        anchors.rightMargin: Theme.dp(4)
                        spacing: Theme.dp(8)
                        ZIcon { name: "link"; size: 16; color: ThemeManager.iconColor }
                        ColumnLayout {
                            id: linkCol
                            Layout.fillWidth: true
                            spacing: 1
                            ZText {
                                Layout.fillWidth: true
                                text: linkItem.title
                                elide: Text.ElideRight
                                font.pixelSize: Theme.fontBody
                                color: Theme.linkColor
                            }
                            ZText {
                                Layout.fillWidth: true
                                visible: linkItem.url !== "" && linkItem.url !== linkItem.title
                                text: linkItem.url
                                elide: Text.ElideRight
                                font.pixelSize: Theme.fontCaption
                                color: ThemeManager.secondaryTextColor
                            }
                        }
                    }
                    MouseArea {
                        id: linkMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: ZaloClient.openLink(linkItem.url)
                    }
                }
            }
        }
    }
}
