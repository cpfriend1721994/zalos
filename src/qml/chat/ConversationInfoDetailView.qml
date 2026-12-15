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
    readonly property list<var> emptyItems: []

    signal backRequested()
    signal addReminderRequested()
    signal deleteReminderRequested(string id)
    signal openViewerRequested(string msgId)
    signal memberMenuRequested(Item anchor, string id, string name, string role)

    readonly property list<var> sourceItems: {
        switch (detail.section) {
        case "reminders": return detail.reminders;
        case "members": return detail.members;
        case "media": return detail.sharedMedia;
        case "files": return detail.sharedFiles;
        case "links": return detail.sharedLinks;
        default: return detail.emptyItems;
        }
    }

    readonly property list<var> filteredItems: TextUtils.filterInfoItems(detail.sourceItems, detail.section, detail.searchQuery)

    readonly property int displayCount: detail.section === "members"
        ? Math.max(detail.totalMemberCount, detail.members.length)
        : detail.sourceItems.length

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

    Timer {
        id: searchDebounce
        interval: 150
        onTriggered: detail.searchQuery = detailSearchField.text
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
            Layout.preferredHeight: Theme.dp(52)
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

                ZText {
                    visible: !detail.searchOpen
                    Layout.fillWidth: true
                    text: detail.sectionTitle + " (" + detail.displayCount + ")"
                    font.pixelSize: Theme.fontSubtitle
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                ZTextField {
                    id: detailSearchField
                    objectName: "infoDetailSearchField"
                    visible: detail.searchOpen
                    Layout.fillWidth: true
                    placeholderText: detail.searchHint
                    onTextChanged: {
                        if (detailSearchField.text === "") {
                            searchDebounce.stop();
                            detail.searchQuery = "";
                        } else {
                            searchDebounce.restart();
                        }
                    }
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

            Rectangle {
                anchors.left: detailHeader.left
                anchors.right: detailHeader.right
                anchors.bottom: detailHeader.bottom
                height: 1
                color: ThemeManager.borderColor
            }
        }

        Item {
            id: detailBody
            Layout.fillWidth: true
            Layout.fillHeight: true

            ZEmptyState {
                anchors.centerIn: detailBody
                width: Math.min(detailBody.width - Theme.dp(32), Theme.dp(260))
                visible: detail.filteredItems.length === 0
                iconName: detail.searchQuery !== "" ? "search" : detail.emptyIcon
                title: detail.searchQuery !== ""
                       ? I18n.t("Không tìm thấy kết quả", "No matching results")
                       : I18n.t("Chưa có mục nào", "Nothing here yet")
                subtitle: detail.searchQuery !== ""
                          ? I18n.t("Thử từ khóa khác để tìm kiếm.", "Try a different search keyword.")
                          : ""
            }

            ListView {
                id: remindersList
                visible: detail.section === "reminders" && detail.filteredItems.length > 0
                anchors.fill: parent
                anchors.margins: Theme.dp(10)
                spacing: Theme.dp(4)
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                reuseItems: true
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                model: VariantRowModel { rows: detail.section === "reminders" ? detail.filteredItems : detail.emptyItems }
                delegate: Rectangle {
                    id: remItem
                    required property string title
                    required property real startTime
                    required property string id
                    width: remindersList.width
                    height: Math.max(Theme.dp(44), remCol.implicitHeight + Theme.dp(10))
                    radius: Theme.dp(6)
                    color: remHover.hovered ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    HoverHandler { id: remHover }
                    RowLayout {
                        id: remCol
                        anchors.fill: parent
                        anchors.leftMargin: Theme.dp(10)
                        anchors.rightMargin: Theme.dp(6)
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
                visible: detail.section === "members" && detail.filteredItems.length > 0
                anchors.fill: parent
                anchors.margins: Theme.dp(10)
                spacing: Theme.dp(2)
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                reuseItems: true
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                model: detail.section === "members" ? detail.filteredItems : detail.emptyItems
                delegate: Rectangle {
                    id: memberItem
                    required property var modelData
                    MemberView {
                        id: memberView
                        source: memberItem.modelData
                    }
                    readonly property string memberId: memberView.memberId
                    readonly property string memberName: memberView.memberName
                    readonly property string memberAvatar: memberView.memberAvatar
                    readonly property string memberRole: memberView.memberRole || "member"
                    readonly property bool memberIsMe: memberView.memberIsMe
                    readonly property bool canManage: !memberItem.memberIsMe
                        && (detail.myRole === "owner" || (detail.myRole === "admin" && memberItem.memberRole === "member"))
                    width: membersList.width
                    height: Math.max(Theme.dp(46), memberRow.implicitHeight + Theme.dp(8))
                    radius: Theme.dp(6)
                    color: memberHover.hovered ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    HoverHandler { id: memberHover }

                    RowLayout {
                        id: memberRow
                        anchors.fill: parent
                        anchors.leftMargin: Theme.dp(6)
                        anchors.rightMargin: Theme.dp(6)
                        spacing: Theme.dp(10)
                        ZAvatar {
                            size: 34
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
                visible: detail.section === "media" && detail.filteredItems.length > 0
                anchors.fill: parent
                anchors.margins: Theme.dp(12)
                readonly property int cols: 4
                readonly property int gap: Theme.dp(4)
                cellWidth: Math.floor((width + gap) / cols)
                cellHeight: cellWidth
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                reuseItems: true
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                model: detail.section === "media" ? detail.filteredItems : detail.emptyItems
                delegate: Item {
                    id: mediaCell
                    required property var modelData
                    SharedMediaView {
                        id: mediaView
                        source: mediaCell.modelData
                    }
                    width: mediaGrid.cellWidth - mediaGrid.gap
                    height: mediaGrid.cellHeight - mediaGrid.gap
                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.dp(4)
                        color: Theme.mediaPlaceholder
                        ZIcon {
                            anchors.centerIn: parent
                            visible: mediaThumb.status !== Image.Ready && !mediaView.isVideo
                            name: "image"
                            size: 20
                            color: ThemeManager.secondaryTextColor
                        }
                    }
                    Image {
                        id: mediaThumb
                        anchors.fill: parent
                        source: mediaView.thumb !== "" ? MediaSource.toSource(mediaView.thumb) : ""
                        asynchronous: true
                        fillMode: Image.PreserveAspectCrop
                        sourceSize.width: 180
                        clip: true
                    }
                    ZIcon {
                        visible: mediaView.isVideo
                        anchors.centerIn: parent
                        name: "play"
                        size: 20
                        color: "#FFFFFF"
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: detail.openViewerRequested(mediaView.msgId)
                    }
                }
            }

            ListView {
                id: filesList
                visible: detail.section === "files" && detail.filteredItems.length > 0
                anchors.fill: parent
                anchors.margins: Theme.dp(10)
                spacing: Theme.dp(4)
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                reuseItems: true
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                model: detail.section === "files" ? detail.filteredItems : detail.emptyItems
                delegate: Rectangle {
                    id: fileItem
                    required property var modelData
                    SharedLinkView {
                        id: fileView
                        source: fileItem.modelData
                    }
                    width: filesList.width
                    height: Theme.dp(44)
                    radius: Theme.dp(6)
                    color: fileMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.dp(10)
                        anchors.rightMargin: Theme.dp(10)
                        spacing: Theme.dp(10)
                        ZIcon { name: "file"; size: 16; color: Theme.zaloBlue }
                        ZText {
                            Layout.fillWidth: true
                            text: fileView.title
                            elide: Text.ElideMiddle
                            font.pixelSize: Theme.fontBody
                        }
                    }
                    MouseArea {
                        id: fileMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: ZaloClient.openFileMessage(fileView.url, fileView.title)
                    }
                }
            }

            ListView {
                id: linksList
                visible: detail.section === "links" && detail.filteredItems.length > 0
                anchors.fill: parent
                anchors.margins: Theme.dp(10)
                spacing: Theme.dp(4)
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                reuseItems: true
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                model: detail.section === "links" ? detail.filteredItems : detail.emptyItems
                delegate: Rectangle {
                    id: linkItem
                    required property var modelData
                    SharedLinkView {
                        id: linkView
                        source: linkItem.modelData
                    }
                    width: linksList.width
                    height: Math.max(Theme.dp(46), linkCol.implicitHeight + Theme.dp(10))
                    radius: Theme.dp(6)
                    color: linkMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.dp(10)
                        anchors.rightMargin: Theme.dp(10)
                        spacing: Theme.dp(10)
                        ZIcon { name: "link"; size: 16; color: Theme.zaloBlue }
                        ColumnLayout {
                            id: linkCol
                            Layout.fillWidth: true
                            spacing: 1
                            ZText {
                                Layout.fillWidth: true
                                text: linkView.title
                                elide: Text.ElideRight
                                font.pixelSize: Theme.fontBody
                                color: Theme.linkColor
                            }
                            ZText {
                                Layout.fillWidth: true
                                visible: linkView.url !== "" && linkView.url !== linkView.title
                                text: linkView.url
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
                        onClicked: ZaloClient.openLink(linkView.url)
                    }
                }
            }
        }
    }
}
