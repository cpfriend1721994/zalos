pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZModal {
    id: root
    edgeMargin: Theme.dp32
    title: I18n.t("Tìm & thêm bạn", "Find & add people")
    subtitle: I18n.t("Tìm theo tên trong danh bạ và nhóm chung. Để tìm người lạ trên Zalo, nhập số điện thoại hoặc @username.",
                     "Search by name in your contacts and shared groups. To find anyone on Zalo, enter a phone number or @username.")
    headerBadge: "user_add"
    headerDivider: true
    contentMargins: Theme.dp20
    contentSpacing: Theme.dp14
    onCloseRequested: root.closeModal()
    objectName: "addFriendModal"

    readonly property FriendSearch finder: ZaloClient.people.addFriend

    ListModel {
        id: modeModel
        ListElement { key: "auto"; vi: "Tự động"; en: "Auto" }
        ListElement { key: "phone"; vi: "Số điện thoại"; en: "Phone" }
        ListElement { key: "username"; vi: "Tên người dùng"; en: "Username" }
    }

    function closeModal(): void {
        root.finder.reset();
        ZaloClient.ui.closeAddFriend();
    }

    function defaultGreeting(): string {
        return I18n.t("Xin chào, mình là ", "Hi, I'm ") + ZaloClient.currentUserName;
    }

    Component.onCompleted: {
        root.finder.reset();
        searchInput.forceActiveFocus();
    }

    Connections {
        target: root.finder
        function onFound(): void {
            greetingInput.text = root.defaultGreeting();
        }
    }

    ZScrollView {
        id: bodyScroll
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredHeight: bodyLayout.implicitHeight
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            id: bodyLayout
            width: bodyScroll.availableWidth
            spacing: Theme.dp12

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.dp6

                Repeater {
                    model: modeModel
                    delegate: ZTile {
                        id: modePill
                        required property string key
                        required property string vi
                        required property string en
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.dp32
                        radius: Theme.radiusRound
                        selected: root.finder.mode === modePill.key
                        color: ThemeManager.cardBackgroundColor
                        hoverColor: ThemeManager.hoverColor
                        selectedColor: Theme.zaloBlueLight
                        selectedBorderColor: Theme.zaloBlue
                        selectedTextColor: Theme.zaloBlueTonalText
                        borderWidth: 1
                        fontPx: Theme.fontCaption
                        boldWhenSelected: true
                        text: I18n.t(modePill.vi, modePill.en)
                        onClicked: {
                            root.finder.mode = modePill.key;
                            searchInput.forceActiveFocus();
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.dp8

                ZTextField {
                    id: searchInput
                    objectName: "addFriendSearchInput"
                    Layout.fillWidth: true
                    enabled: !root.finder.busy
                    inputMethodHints: root.finder.mode === "phone" ? Qt.ImhDialableCharactersOnly : Qt.ImhNone
                    placeholderText: root.finder.mode === "phone"
                                     ? I18n.t("Nhập số điện thoại (vd: 0901234567 hoặc 901234567)", "Enter phone number")
                                     : (root.finder.mode === "username"
                                        ? I18n.t("Nhập tên người dùng (@username)", "Enter username (@username)")
                                        : I18n.t("Tên, số điện thoại hoặc @username", "Name, phone number, or @username"))
                    onTextChanged: root.finder.setText(searchInput.text)
                    Keys.onReturnPressed: root.finder.search()
                    Keys.onEnterPressed: root.finder.search()
                }

                ZButton {
                    objectName: "addFriendSearchButton"
                    variant: "primary"
                    enabled: !root.finder.busy
                    text: root.finder.busy ? I18n.t("Đang tìm…", "Searching…") : I18n.t("Tìm kiếm", "Search")
                    onClicked: root.finder.search()
                }
            }

            ZLoadingRow {
                visible: root.finder.busy
                text: I18n.t("Đang tìm người dùng trên Zalo…", "Looking up user on Zalo…")
            }

            Rectangle {
                id: searchErrorCard
                visible: root.finder.error !== "" && !root.finder.busy
                Layout.fillWidth: true
                implicitHeight: errorText.implicitHeight + Theme.dp16
                radius: Theme.radiusSmall
                color: ThemeManager.errorBackgroundColor
                border.color: Theme.badgeRed
                border.width: 1

                ZText {
                    id: errorText
                    anchors.left: searchErrorCard.left
                    anchors.right: searchErrorCard.right
                    anchors.verticalCenter: searchErrorCard.verticalCenter
                    anchors.margins: Theme.dp10
                    text: root.finder.error
                    color: Theme.dangerText
                    font.pixelSize: Theme.fontCaption
                    wrapMode: Text.WordWrap
                }
            }

            ColumnLayout {
                visible: root.finder.matches.count > 0
                Layout.fillWidth: true
                spacing: Theme.dp6

                ZHint {
                    Layout.fillWidth: true
                    text: I18n.t("Trong danh bạ & nhóm chung (%1)", "In contacts & shared groups (%1)").arg(root.finder.matches.count)
                    font.weight: Font.DemiBold
                }

                Repeater {
                    model: root.finder.matches
                    delegate: ZTile {
                        id: localRow
                        objectName: "addFriendLocalRow"
                        required property string uid
                        required property string name
                        required property string avatar
                        required property bool isFriend
                        required property string subtitle

                        Layout.fillWidth: true
                        Layout.preferredHeight: localPerson.contentHeight + Theme.dp14
                        radius: Theme.radiusMedium
                        color: ThemeManager.cardBackgroundColor
                        hoverColor: ThemeManager.hoverColor
                        borderWidth: 1
                        onClicked: ZaloClient.viewProfile(localRow.uid)

                        PersonRowItem {
                            id: localPerson
                            anchors.fill: parent
                            passive: true
                            avatarSize: 38
                            avatarUrl: localRow.avatar
                            personName: localRow.name
                            title: localRow.name
                            titleBold: true
                            detail: localRow.subtitle
                            detailPixelSize: Theme.fontCaption
                            leftInset: Theme.dp10
                            rightInset: Theme.dp10
                            itemSpacing: Theme.dp10
                            trailingWidth: chatButton.width
                        }

                        ZButton {
                            id: chatButton
                            anchors.right: parent.right
                            anchors.rightMargin: Theme.dp10
                            anchors.verticalCenter: parent.verticalCenter
                            variant: "tonal"
                            implicitHeight: Theme.dp28
                            text: I18n.t("Nhắn tin", "Chat")
                            onClicked: {
                                ZaloClient.openConversationWithContact(localRow.uid, localRow.name, localRow.avatar);
                                root.closeModal();
                            }
                        }
                    }
                }

                ZButton {
                    visible: root.finder.mode === "auto" && root.finder.query !== "" && !root.finder.busy
                    Layout.fillWidth: true
                    variant: "secondary"
                    iconName: "search"
                    text: I18n.t("Tìm tên người dùng «%1» trên Zalo", "Search username \"%1\" on Zalo")
                          .arg(ZaloClient.social.normalizeUsernameQuery(root.finder.query))
                    onClicked: root.finder.searchUsername()
                }
            }

            Rectangle {
                id: resultCard
                visible: root.finder.hasResult
                Layout.fillWidth: true
                implicitHeight: resultLayout.implicitHeight + Theme.dp24
                radius: Theme.radiusMedium
                color: ThemeManager.cardBackgroundColor
                border.color: Theme.zaloBlue
                border.width: 1

                ColumnLayout {
                    id: resultLayout
                    anchors.left: resultCard.left
                    anchors.right: resultCard.right
                    anchors.verticalCenter: resultCard.verticalCenter
                    anchors.margins: Theme.dp12
                    spacing: Theme.dp12

                    Item {
                        Layout.fillWidth: true
                        implicitHeight: foundProfileRow.implicitHeight

                        RowLayout {
                            id: foundProfileRow
                            anchors.fill: parent
                            spacing: Theme.dp12

                            ZAvatar {
                                size: 48
                                avatarUrl: root.finder.user.avatar
                                name: root.finder.user.name
                            }

                            ZTextPair {
                                Layout.fillWidth: true
                                title: root.finder.user.name
                                titlePx: Theme.fontTitle
                                titleColor: foundProfileMouse.containsMouse ? Theme.linkColor : ThemeManager.textColor
                                detail: root.finder.user.isFriend
                                        ? I18n.t("Đã là bạn bè", "Already friends")
                                        : (root.finder.user.subtitle !== ""
                                           ? root.finder.user.subtitle
                                           : I18n.t("Người dùng Zalo", "Zalo user"))
                                detailColor: root.finder.user.isFriend ? Theme.successText : ThemeManager.secondaryTextColor
                            }
                        }

                        MouseArea {
                            id: foundProfileMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                if (root.finder.user.uid !== "")
                                    ZaloClient.viewProfile(root.finder.user.uid);
                            }
                        }
                    }

                    ZTextField {
                        id: greetingInput
                        visible: !root.finder.user.isFriend && !root.finder.foundIsSelf
                        Layout.fillWidth: true
                        placeholderText: I18n.t("Lời chào kết bạn", "Greeting message")
                    }

                    ZText {
                        visible: root.finder.requestMessage !== ""
                        Layout.fillWidth: true
                        text: root.finder.requestMessage
                        font.pixelSize: Theme.fontCaption
                        color: root.finder.requestOk ? Theme.successText : Theme.dangerText
                        wrapMode: Text.WordWrap
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.dp8

                        Item { Layout.fillWidth: true }

                        ZButton {
                            variant: root.finder.user.isFriend || root.finder.foundIsSelf ? "primary" : "secondary"
                            text: I18n.t("Nhắn tin", "Chat")
                            onClicked: {
                                ZaloClient.openConversationWithContact(root.finder.user.uid, root.finder.user.name, root.finder.user.avatar);
                                root.closeModal();
                            }
                        }

                        ZButton {
                            objectName: "addFriendRequestButton"
                            visible: !root.finder.user.isFriend && !root.finder.foundIsSelf
                            variant: "primary"
                            enabled: !root.finder.requestPending && !root.finder.requestOk
                            text: root.finder.requestPending ? I18n.t("Đang gửi…", "Sending…")
                                  : (root.finder.requestOk ? I18n.t("Đã gửi lời mời", "Request sent")
                                                    : I18n.t("Kết bạn", "Add friend"))
                            onClicked: root.finder.sendRequest(greetingInput.text)
                        }
                    }
                }
            }
        }
    }
}
