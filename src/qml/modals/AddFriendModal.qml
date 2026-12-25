pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: root
    objectName: "addFriendModal"
    visible: ZaloClient.ui.showAddFriendModal
    anchors.fill: parent
    z: 200

    readonly property FriendSearch finder: ZaloClient.people.addFriend

    ListModel {
        id: modeModel
        ListElement { key: "auto"; vi: "Tự động"; en: "Auto" }
        ListElement { key: "phone"; vi: "Số điện thoại"; en: "Phone" }
        ListElement { key: "username"; vi: "Tên người dùng"; en: "Username" }
    }

    function resetState(): void {
        searchInput.text = "";
        greetingInput.text = "";
        root.finder.reset();
    }

    function closeModal(): void {
        root.resetState();
        ZaloClient.ui.closeAddFriend();
    }

    function defaultGreeting(): string {
        return I18n.t("Xin chào, mình là ", "Hi, I'm ") + ZaloClient.currentUserName;
    }

    Component.onCompleted: visibleChanged()
    onVisibleChanged: {
        if (visible) {
            root.resetState();
            searchInput.forceActiveFocus();
        }
    }

    Connections {
        target: root.finder
        function onFound(): void {
            greetingInput.text = root.defaultGreeting();
        }
    }

    ZModalScrim {
        onDismissed: root.closeModal()
    }

    ZModalCard {
        id: card
        width: Math.min(root.width - Theme.dp(32), Theme.dp(480))
        height: Math.min(root.height - Theme.dp(32), card.contentImplicitHeight + Theme.dp(40))
        showHeader: false
        contentMargins: Theme.dp(20)
        contentSpacing: Theme.dp(14)

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(10)

            Rectangle {
                Layout.preferredWidth: Theme.dp(36)
                Layout.preferredHeight: Theme.dp(36)
                radius: width / 2
                color: Theme.zaloBlueLight

                ZIcon {
                    anchors.centerIn: parent
                    name: "user_add"
                    size: 18
                    color: Theme.zaloBlueTonalText
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(2)

                ZText {
                    Layout.fillWidth: true
                    text: I18n.t("Tìm & thêm bạn", "Find & add people")
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                ZText {
                    Layout.fillWidth: true
                    text: I18n.t("Tìm theo tên trong danh bạ và nhóm chung. Để tìm người lạ trên Zalo, nhập số điện thoại hoặc @username.",
                                 "Search by name in your contacts and shared groups. To find anyone on Zalo, enter a phone number or @username.")
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                    wrapMode: Text.WordWrap
                }
            }

            ZIconButton {
                Layout.alignment: Qt.AlignTop
                width: Theme.dp(28)
                height: Theme.dp(28)
                iconName: "close"
                iconSize: 16
                iconColor: ThemeManager.secondaryTextColor
                tooltip: I18n.t("Đóng", "Close")
                onClicked: root.closeModal()
            }
        }

        ZDivider {}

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
                spacing: Theme.dp(12)

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.dp(6)

                    Repeater {
                        model: modeModel
                        delegate: Rectangle {
                            id: modePill
                            required property string key
                            required property string vi
                            required property string en
                            readonly property bool on: root.finder.mode === modePill.key
                            Layout.fillWidth: true
                            Layout.preferredHeight: Theme.dp(32)
                            radius: Theme.radiusRound
                            color: modePill.on ? Theme.zaloBlueLight
                                               : (modeMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.cardBackgroundColor)
                            border.color: modePill.on ? Theme.zaloBlue : ThemeManager.borderColor
                            border.width: 1

                            ZText {
                                anchors.centerIn: parent
                                text: I18n.t(modePill.vi, modePill.en)
                                font.pixelSize: Theme.fontSmall
                                font.weight: modePill.on ? Font.DemiBold : Font.Normal
                                color: modePill.on ? Theme.zaloBlueTonalText : ThemeManager.textColor
                            }

                            MouseArea {
                                id: modeMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.finder.mode = modePill.key;
                                    searchInput.forceActiveFocus();
                                }
                            }
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.dp(8)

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

                RowLayout {
                    visible: root.finder.busy
                    Layout.fillWidth: true
                    spacing: Theme.dp(8)

                    ZBusyIndicator {
                        Layout.preferredWidth: Theme.dp(22)
                        Layout.preferredHeight: Theme.dp(22)
                        running: root.finder.busy && UiWindow.showing
                    }

                    ZText {
                        Layout.fillWidth: true
                        text: I18n.t("Đang tìm người dùng trên Zalo…", "Looking up user on Zalo…")
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                        wrapMode: Text.WordWrap
                    }
                }

                Rectangle {
                    id: searchErrorCard
                    visible: root.finder.error !== "" && !root.finder.busy
                    Layout.fillWidth: true
                    implicitHeight: errorText.implicitHeight + Theme.dp(16)
                    radius: Theme.radiusSmall
                    color: ThemeManager.errorBackgroundColor
                    border.color: Theme.badgeRed
                    border.width: 1

                    ZText {
                        id: errorText
                        anchors.left: searchErrorCard.left
                        anchors.right: searchErrorCard.right
                        anchors.verticalCenter: searchErrorCard.verticalCenter
                        anchors.margins: Theme.dp(10)
                        text: root.finder.error
                        color: Theme.badgeRed
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.WordWrap
                    }
                }

                ColumnLayout {
                    visible: root.finder.matches.count > 0
                    Layout.fillWidth: true
                    spacing: Theme.dp(6)

                    ZText {
                        Layout.fillWidth: true
                        text: I18n.t("Trong danh bạ & nhóm chung (%1)", "In contacts & shared groups (%1)").arg(root.finder.matches.count)
                        font.pixelSize: Theme.fontSmall
                        font.weight: Font.DemiBold
                        color: ThemeManager.secondaryTextColor
                    }

                    Repeater {
                        model: root.finder.matches
                        delegate: Rectangle {
                            id: localRow
                            objectName: "addFriendLocalRow"
                            required property string uid
                            required property string name
                            required property string avatar
                            required property bool isFriend
                            required property string subtitle

                            Layout.fillWidth: true
                            implicitHeight: localRowLayout.implicitHeight + Theme.dp(14)
                            radius: Theme.radiusMedium
                            color: localHover.containsMouse ? ThemeManager.hoverColor : ThemeManager.cardBackgroundColor
                            border.color: ThemeManager.borderColor
                            border.width: 1

                            MouseArea {
                                id: localHover
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: ZaloClient.viewProfile(localRow.uid)
                            }

                            RowLayout {
                                id: localRowLayout
                                anchors.left: localRow.left
                                anchors.right: localRow.right
                                anchors.verticalCenter: localRow.verticalCenter
                                anchors.margins: Theme.dp(10)
                                spacing: Theme.dp(10)

                                ZAvatar {
                                    size: 38
                                    avatarUrl: localRow.avatar
                                    name: localRow.name
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: Theme.dp(2)

                                    ZText {
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                        text: localRow.name
                                        font.weight: Font.DemiBold
                                    }

                                    ZText {
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                        text: localRow.subtitle
                                        font.pixelSize: Theme.fontCaption
                                        color: ThemeManager.secondaryTextColor
                                    }
                                }

                                ZButton {
                                    variant: "tonal"
                                    implicitHeight: Theme.dp(28)
                                    text: I18n.t("Nhắn tin", "Chat")
                                    onClicked: {
                                        ZaloClient.openConversationWithContact(localRow.uid, localRow.name, localRow.avatar);
                                        root.closeModal();
                                    }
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
                    implicitHeight: resultLayout.implicitHeight + Theme.dp(24)
                    radius: Theme.radiusMedium
                    color: ThemeManager.cardBackgroundColor
                    border.color: Theme.zaloBlue
                    border.width: 1

                    ColumnLayout {
                        id: resultLayout
                        anchors.left: resultCard.left
                        anchors.right: resultCard.right
                        anchors.verticalCenter: resultCard.verticalCenter
                        anchors.margins: Theme.dp(12)
                        spacing: Theme.dp(12)

                        Item {
                            Layout.fillWidth: true
                            implicitHeight: foundProfileRow.implicitHeight

                            RowLayout {
                                id: foundProfileRow
                                anchors.fill: parent
                                spacing: Theme.dp(12)

                                ZAvatar {
                                    size: 48
                                    avatarUrl: root.finder.user.avatar
                                    name: root.finder.user.name
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: Theme.dp(2)

                                    ZText {
                                        Layout.fillWidth: true
                                        text: root.finder.user.name
                                        font.pixelSize: Theme.fontSubtitle
                                        font.weight: Font.DemiBold
                                        color: foundProfileMouse.containsMouse ? Theme.zaloBlue : ThemeManager.textColor
                                        elide: Text.ElideRight
                                    }

                                    ZText {
                                        Layout.fillWidth: true
                                        text: root.finder.user.isFriend
                                              ? I18n.t("Đã là bạn bè", "Already friends")
                                              : (root.finder.user.subtitle !== ""
                                                 ? root.finder.user.subtitle
                                                 : I18n.t("Người dùng Zalo", "Zalo user"))
                                        font.pixelSize: Theme.fontCaption
                                        color: root.finder.user.isFriend ? Theme.onlineGreen : ThemeManager.secondaryTextColor
                                        elide: Text.ElideRight
                                    }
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
                            font.pixelSize: Theme.fontSmall
                            color: root.finder.requestOk ? Theme.onlineGreen : Theme.badgeRed
                            wrapMode: Text.WordWrap
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: Theme.dp(8)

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
}
