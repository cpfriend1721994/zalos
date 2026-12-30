pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: detailView

    required property ConversationInfoView info
    required property int totalMemberCount
    readonly property string section: detailView.info.detailSection

    property bool searchOpen: false
    property string searchQuery: ""
    property bool linkPreviews: false

    signal backRequested()
    signal addReminderRequested()
    signal deleteReminderRequested(string id)
    signal openViewerRequested(string msgId)
    signal memberMenuRequested(Item anchor, string id, string name, string role)

    Binding {
        target: detailView.info.detailModel
        property: "english"
        value: I18n.currentLanguage === "en"
    }

    readonly property ConversationSharedFilterModel filteredModel: ConversationSharedFilterModel {
        id: filteredModel
        source: detailView.info.detailModel
        category: detailView.section
        searchQuery: detailView.searchQuery
    }

    readonly property int displayCount: detailView.section === "members"
        ? Math.max(detailView.totalMemberCount, detailView.info.membersCount)
        : detailView.filteredModel.sourceCount

    readonly property string sectionTitle: {
        switch (detailView.section) {
        case "reminders": return I18n.t("Nhắc hẹn", "Reminders");
        case "members": return I18n.t("Thành viên", "Members");
        case "media": return I18n.t("Ảnh/Video", "Photos/Videos");
        case "files": return I18n.t("File", "Files");
        case "links": return I18n.t("Link", "Links");
        default: return "";
        }
    }

    readonly property string searchHint: {
        switch (detailView.section) {
        case "reminders": return I18n.t("Tìm nhắc hẹn…", "Search reminders…");
        case "members": return I18n.t("Tìm thành viên…", "Search members…");
        case "media": return I18n.t("Tìm ảnh/video…", "Search photos/videos…");
        case "files": return I18n.t("Tìm file…", "Search files…");
        case "links": return I18n.t("Tìm link…", "Search links…");
        default: return I18n.t("Tìm kiếm…", "Search…");
        }
    }

    readonly property string emptyIcon: {
        switch (detailView.section) {
        case "reminders": return "reminder";
        case "members": return "group";
        case "media": return "image";
        case "files": return "file";
        case "links": return "link";
        default: return "search";
        }
    }

    readonly property string emptyTitle: {
        switch (detailView.section) {
        case "reminders": return I18n.t("Chưa có nhắc hẹn nào", "No reminders yet");
        case "members": return I18n.t("Chưa có thành viên nào", "No members yet");
        case "media": return I18n.t("Chưa có ảnh hoặc video nào", "No photos or videos yet");
        case "files": return I18n.t("Chưa có tệp nào", "No files yet");
        case "links": return I18n.t("Chưa có liên kết nào", "No links yet");
        default: return I18n.t("Chưa có mục nào", "Nothing here yet");
        }
    }

    readonly property string emptySubtitle: {
        switch (detailView.section) {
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
        detailView.searchOpen = false;
        detailView.searchQuery = "";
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
                    onClicked: detailView.backRequested()
                }

                ZIcon {
                    visible: !detailView.searchOpen
                    name: detailView.emptyIcon
                    size: 16
                    color: Theme.zaloBlue
                }

                ZText {
                    visible: !detailView.searchOpen
                    Layout.fillWidth: true
                    text: detailView.sectionTitle + " (" + detailView.displayCount + ")"
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                ZSearchField {
                    id: detailSearchField
                    objectName: "infoDetailSearchField"
                    visible: detailView.searchOpen
                    Layout.fillWidth: true
                    showIcon: false
                    placeholderText: detailView.searchHint
                    onSearchRequested: function(query: string): void { detailView.searchQuery = query; }
                    Keys.onEscapePressed: {
                        detailView.searchOpen = false;
                        detailView.searchQuery = "";
                        detailSearchField.text = "";
                    }
                }

                ZIconButton {
                    objectName: "infoDetailAddReminder"
                    visible: detailView.section === "reminders" && !detailView.searchOpen
                    iconName: "plus"
                    iconSize: 18
                    tooltip: I18n.t("Thêm nhắc hẹn", "Add reminder")
                    onClicked: detailView.addReminderRequested()
                }

                ZIconButton {
                    objectName: "infoDetailLinkPreviews"
                    visible: detailView.section === "links" && !detailView.searchOpen && detailView.info.detailModel.hasLinkPreviews
                    iconName: "image"
                    iconSize: 18
                    highlighted: detailView.linkPreviews
                    iconColor: detailView.linkPreviews ? Theme.zaloBlue : ThemeManager.textColor
                    tooltip: detailView.linkPreviews ? I18n.t("Ẩn xem trước link", "Hide link previews")
                                                 : I18n.t("Xem trước tất cả link", "Show link previews")
                    onClicked: detailView.linkPreviews = !detailView.linkPreviews
                }

                ZIconButton {
                    objectName: "infoDetailSearch"
                    iconName: detailView.searchOpen ? "close" : "search"
                    iconSize: 18
                    tooltip: detailView.searchOpen ? I18n.t("Đóng tìm kiếm", "Close search") : I18n.t("Tìm kiếm", "Search")
                    onClicked: {
                        detailView.searchOpen = !detailView.searchOpen;
                        if (detailView.searchOpen) {
                            detailSearchField.forceActiveFocus();
                        } else {
                            detailView.searchQuery = "";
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
                visible: detailView.filteredModel.count === 0
                iconName: detailView.searchQuery !== "" ? "search" : detailView.emptyIcon
                title: detailView.searchQuery !== ""
                       ? I18n.t("Không tìm thấy kết quả", "No matching results")
                       : detailView.emptyTitle
                subtitle: detailView.searchQuery !== ""
                          ? I18n.t("Thử từ khóa khác để tìm kiếm.", "Try a different search keyword.")
                          : detailView.emptySubtitle
            }

            Loader {
                id: sectionLoader
                anchors.fill: detailBody
                anchors.leftMargin: detailView.section === "media" ? Theme.dp(16) : Theme.dp(12)
                anchors.rightMargin: detailView.section === "media" ? Theme.dp(16) - Theme.dp(4) : 0
                visible: detailView.filteredModel.count > 0
                sourceComponent: {
                    switch (detailView.section) {
                    case "reminders": return remindersSection;
                    case "members": return membersSection;
                    case "media": return mediaSection;
                    case "files": return filesSection;
                    case "links": return linksSection;
                    default: return null;
                    }
                }
            }
        }
    }

    component SectionList: ListView {
        spacing: Theme.dp(2)
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        reuseItems: true
        ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
    }

    Component {
        id: remindersSection
        SectionList {
            id: remindersList
            model: detailView.filteredModel
            delegate: InfoReminderRow {
                id: remItem
                required property string title
                required property real startTime
                required property string id
                width: remindersList.width - Theme.dp(12)
                height: remItem.implicitHeight
                reminderId: remItem.id
                reminderTitle: remItem.title
                reminderTime: remItem.startTime
                titleLines: 3
                minimumHeight: 44
                contentPadding: 10
                onRemoveRequested: detailView.deleteReminderRequested(remItem.id)
            }
        }
    }

    Component {
        id: membersSection
        SectionList {
            id: membersList
            model: detailView.filteredModel
            delegate: InfoMemberRow {
                id: memberItem
                required property string id
                required property string name
                required property string avatar
                required property string role
                required property bool isMe
                memberId: memberItem.id
                memberName: memberItem.name
                memberAvatar: memberItem.avatar
                memberRole: memberItem.role !== "" ? memberItem.role : "member"
                memberIsMe: memberItem.isMe
                myRole: detailView.info.myRole
                width: membersList.width - Theme.dp(12)
                onMenuRequested: function(anchor: Item): void {
                    detailView.memberMenuRequested(anchor, memberItem.memberId, memberItem.memberName, memberItem.memberRole);
                }
            }
        }
    }

    Component {
        id: mediaSection
        GridView {
            id: mediaGrid
            readonly property int cols: 4
            readonly property int gap: Theme.dp(4)
            cellWidth: Math.floor(width / cols)
            cellHeight: cellWidth
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            reuseItems: true
            ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
            model: detailView.filteredModel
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
                    onClicked: detailView.openViewerRequested(mediaCell.msgId)
                }
            }
        }
    }

    Component {
        id: filesSection
        SectionList {
            id: filesList
            model: detailView.filteredModel
            section.property: "monthText"
            section.delegate: MonthHeader {}
            delegate: TileRowItem {
                id: fileItem
                required property string title
                required property string url
                required property string ext
                required property string fileSizeText
                required timeText
                objectName: "infoFileRow"
                width: filesList.width - Theme.dp(12)
                height: Theme.dp(48)
                compact: true
                itemType: "file"
                fileExt: fileItem.ext
                headline: fileItem.title
                detail: fileItem.fileSizeText !== "" && fileItem.timeText !== ""
                        ? fileItem.fileSizeText + " · " + fileItem.timeText
                        : fileItem.fileSizeText + fileItem.timeText
                onClicked: ZaloClient.files.open(fileItem.url, fileItem.title)
            }
        }
    }

    Component {
        id: linksSection
        SectionList {
            id: linksList
            readonly property bool previews: detailView.linkPreviews
            model: detailView.filteredModel
            section.property: "monthText"
            section.delegate: MonthHeader {}
            delegate: TileRowItem {
                id: linkItem
                required property string title
                required property string url
                required property string thumb
                readonly property bool wantsPreview: linksList.previews && linkItem.thumb !== ""
                property bool previewFailed: false
                readonly property bool showPreview: linkItem.wantsPreview && !linkItem.previewFailed
                objectName: "infoLinkRow"
                width: linksList.width - Theme.dp(12)
                height: (linkItem.showPreview ? previewLoader.height + Theme.dp(6) : 0) + Theme.dp(44)
                compact: true
                itemType: "link"
                icon: "link"
                headline: linkItem.title
                detail: linkItem.url !== linkItem.title ? linkItem.url : ""
                onClicked: ZaloClient.links.openLink(linkItem.url)

                Loader {
                    id: previewLoader
                    active: linkItem.wantsPreview
                    visible: linkItem.showPreview
                    x: Theme.dp(4)
                    y: Theme.dp(4)
                    width: linkItem.width - Theme.dp(8)
                    height: Math.round(previewLoader.width * 9 / 16)
                    sourceComponent: Rectangle {
                        id: previewBox
                        objectName: "infoLinkPreview"
                        radius: Theme.dp(6)
                        color: Theme.mediaPlaceholder
                        clip: true
                        Image {
                            id: previewImage
                            anchors.fill: previewBox
                            source: MediaSource.toSource(linkItem.thumb)
                            asynchronous: true
                            fillMode: Image.PreserveAspectCrop
                            sourceSize.width: 480
                            onStatusChanged: linkItem.previewFailed = previewImage.status === Image.Error
                        }
                    }
                }
            }
        }
    }
}
