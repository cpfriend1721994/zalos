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

    component MonthHeader: ZHint {
        id: monthHeader
        required property string section
        objectName: "infoMonthHeader"
        height: monthHeader.section !== "" ? Theme.dp28 : 0
        leftPadding: Theme.dp4
        verticalAlignment: Text.AlignVCenter
        text: monthHeader.section
        font.weight: Font.DemiBold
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
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp48
            color: ThemeManager.surfaceColor

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.dp8
                anchors.rightMargin: Theme.dp8
                spacing: Theme.dp6

                ZIconButton {
                    objectName: "infoDetailBack"
                    iconName: "arrow_left"
                    iconSize: 18
                    tooltip: I18n.t("Quay lại thông tin hội thoại", "Back to conversation info")
                    onClicked: detailView.backRequested()
                }

                ZIcon {
                    visible: !detailView.searchOpen
                    name: detailView.info.emptyIcon
                    size: 16
                    color: Theme.linkColor
                }

                ZText {
                    visible: !detailView.searchOpen
                    Layout.fillWidth: true
                    text: detailView.info.sectionTitle + " (" + detailView.displayCount + ")"
                    font.pixelSize: Theme.fontCompact
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                ZSearchField {
                    id: detailSearchField
                    objectName: "infoDetailSearchField"
                    visible: detailView.searchOpen
                    Layout.fillWidth: true
                    placeholderText: detailView.info.searchHint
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
                    iconColor: detailView.linkPreviews ? Theme.linkColor : ThemeManager.secondaryTextColor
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
                width: Math.min(detailBody.width - Theme.dp32, Theme.dp(260))
                visible: detailView.filteredModel.count === 0
                iconName: detailView.searchQuery !== "" ? "search" : detailView.info.emptyIcon
                title: detailView.searchQuery !== ""
                       ? I18n.t("Không tìm thấy kết quả", "No matching results")
                       : detailView.info.emptyTitle
                subtitle: detailView.searchQuery !== ""
                          ? I18n.t("Thử từ khóa khác để tìm kiếm.", "Try a different search keyword.")
                          : detailView.info.emptySubtitle
            }

            Loader {
                anchors.fill: detailBody
                anchors.leftMargin: detailView.section === "media" ? Theme.dp16 : Theme.dp12
                anchors.rightMargin: detailView.section === "media" ? Theme.dp16 - Theme.dp4 : 0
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
        spacing: Theme.dp2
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
                width: remindersList.width - Theme.dp12
                height: remItem.wantedHeight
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
                width: membersList.width - Theme.dp12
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
            readonly property int gap: Theme.dp4
            cellWidth: Math.floor(width / cols)
            cellHeight: cellWidth
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            reuseItems: true
            ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
            model: detailView.filteredModel
            delegate: InfoMediaCell {
                width: mediaGrid.cellWidth - mediaGrid.gap
                height: mediaGrid.cellHeight - mediaGrid.gap
                radius: Theme.dp4
                color: Theme.mediaPlaceholder
                decodeWidth: 180
                onOpened: function(msgId: string): void { detailView.openViewerRequested(msgId); }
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
                width: filesList.width - Theme.dp12
                height: Theme.dp48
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
                width: linksList.width - Theme.dp12
                height: (linkItem.showPreview ? previewLoader.height + Theme.dp6 : 0) + Theme.dp44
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
                    x: Theme.dp4
                    y: Theme.dp4
                    width: linkItem.width - Theme.dp8
                    height: Math.round(previewLoader.width * 9 / 16)
                    sourceComponent: Rectangle {
                        id: previewBox
                        objectName: "infoLinkPreview"
                        radius: Theme.dp6
                        color: Theme.mediaPlaceholder
                        clip: true
                        Image {
                            id: previewImage
                            anchors.fill: previewBox
                            source: TextUtils.mediaSourceUrl(linkItem.thumb)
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
