pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    objectName: "welcomeArea"
    color: ThemeManager.chatBackgroundColor

    property int currentSlide: 0
    readonly property int totalSlides: 14

    readonly property bool showChevrons: width >= 480
    readonly property int sideMargin: showChevrons ? 80 : 16

    component ChevronButton: ZIconButton {
        visible: root.showChevrons
        width: Theme.dp(44)
        height: Theme.dp(44)
        iconSize: 24
        iconColor: ThemeManager.secondaryTextColor
        hoverColor: ThemeManager.hoverColor
        pressedScale: 1.0
        activeFocusOnTab: false
        tooltipDelay: 0
    }

    component SlideButton: ZButton {
        id: slideButton
        required property int slot
        objectName: "welcomeSlideButton" + slideButton.slot
        visible: slideButton.text !== ""
        variant: "tonal"
        iconName: UiActions.welcomeButtonIcon(root.currentSlide, slideButton.slot)
        text: UiActions.welcomeButtonText(root.currentSlide, slideButton.slot, ZaloClient.settings.antiPeeking,
                                          I18n.currentLanguage === "en")
        onClicked: UiActions.runWelcomeButton(root.currentSlide, slideButton.slot)
    }

    ShortcutLayout {
        id: shortcutLayout
    }
    readonly property list<string> emptyKeyParts: []

    function shortcutText(command: string): string {
        return ZaloClient.shortcuts.primaryText(command);
    }

    function keyText(command: string): string {
        const keys = root.shortcutText(command);
        return keys !== "" ? keys : "—";
    }

    function keyParts(command: string): list<string> {
        const keys = root.shortcutText(command);
        if (keys === "") return root.emptyKeyParts;
        return shortcutLayout.chipsFor(keys);
    }

    function slideLabel(index: int): string {
        switch (index) {
        case 0: return I18n.t("Cuộc gọi HD", "HD Calls");
        case 3: return I18n.t("⚡ Gửi tức thì", "⚡ Instant send");
        case 8: return I18n.t("Hẹn giờ", "Schedule");
        case 11: return I18n.t("Nhắc hẹn", "Reminders");
        case 12: return I18n.t("Tự xóa", "Disappearing");
        default: return "";
        }
    }
    function slideCommand(index: int): string {
        switch (index) {
        case 5: return "chat.search";
        case 7: return "composer.replyPrevious";
        case 9: return "app.screenshot";
        case 10: return "chat.pinned1";
        default: return "";
        }
    }
    function nextSlide(): void {
        currentSlide = (currentSlide + 1) % totalSlides;
    }

    function prevSlide(): void {
        currentSlide = (currentSlide - 1 + totalSlides) % totalSlides;
    }

    Timer {
        interval: 6000
        running: root.visible && UiWindow.showing
        repeat: true
        onTriggered: root.nextSlide()
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentWidth: width
        contentHeight: Math.max(height, mainCol.implicitHeight + 40)
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        interactive: contentHeight > height

        ZScroll.vertical: ZScrollBar {
            policy: ZScroll.AsNeeded
        }

        ColumnLayout {
            id: mainCol
            width: Math.max(0, Math.min(flick.width - 2 * root.sideMargin, 680))
            x: Math.floor((flick.width - width) / 2)
            y: Math.max(20, Math.floor((flick.contentHeight - implicitHeight) / 2))
            spacing: 28

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8

                ZText {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: I18n.t("Chào mừng bạn đến với Zalos", "Welcome to Zalos")
                    font.pixelSize: Theme.fontHero
                    font.weight: Font.DemiBold
                }

                ZText {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 520
                    Layout.alignment: Qt.AlignHCenter
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: I18n.t("Khám phá những tiện ích hỗ trợ làm việc và trò chuyện cùng người thân, bạn bè được tối ưu hóa cho máy tính của bạn.", "Discover productivity and messaging features optimized for your desktop with family, friends, and colleagues.")
                    color: ThemeManager.secondaryTextColor
                }
            }

            Item {
                id: illustrationFrame
                readonly property real scaleFactor: Math.min(1, mainCol.width / illustration.width)
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: illustration.width * scaleFactor
                Layout.preferredHeight: illustration.height * scaleFactor

                Item {
                    id: illustration
                    objectName: "welcomeIllustration"
                    width: Theme.dp(320)
                    height: Theme.dp(180)
                    scale: illustrationFrame.scaleFactor
                    transformOrigin: Item.TopLeft

                    WelcomeArtItem {
                        anchors.fill: parent
                        slide: root.currentSlide
                        label: root.slideLabel(root.currentSlide)
                        actionLabel: root.currentSlide === 0 ? I18n.t("Gọi ngay", "Call now") : ""
                        keys: root.keyParts(root.slideCommand(root.currentSlide))
                        moreKeys: root.keyParts(root.currentSlide === 7 ? "composer.replyNext" : "")
                    }
                }
            }

            ZText {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: {
                    switch (root.currentSlide) {
                        case 0: return I18n.t("Gọi thoại và video trực tiếp", "Direct voice and video calls");
                        case 1: return I18n.t("Đồng bộ cùng điện thoại", "In sync with your phone");
                        case 2: return I18n.t("Gửi file nhanh chóng", "Send files fast");
                        case 3: return I18n.t("Nhắn tin nhiều hơn, soạn thảo ít hơn", "Message more, type less");
                        case 4: return I18n.t("Riêng tư theo cách của bạn", "Privacy your way");
                        case 5: return I18n.t("Thao tác nhanh bằng bàn phím", "Faster with the keyboard");
                        case 6: return I18n.t("Tìm đúng tin nhắn trong vài giây", "Find the right message in seconds");
                        case 7: return I18n.t("Trả lời tin nhắn chỉ bằng phím", "Reply to messages with keys only");
                        case 8: return I18n.t("Hẹn giờ gửi tin nhắn", "Schedule a message");
                        case 9: return I18n.t("Chụp màn hình ngay trong Zalos", "Capture the screen right in Zalos");
                        case 10: return I18n.t("Mở nhanh hội thoại đã ghim", "Open pinned chats instantly");
                        case 11: return I18n.t("Nhắc việc ngay trong hội thoại", "Set reminders inside a chat");
                        case 12: return I18n.t("Tin nhắn tự biến mất", "Messages that disappear on their own");
                        case 13: return I18n.t("Cuộn nhanh bằng nút giữa chuột", "Autoscroll with the middle button");
                        default: return "";
                    }
                }
                font.pixelSize: Theme.fontTitle
                font.weight: Font.DemiBold
                color: Theme.zaloBlue
            }

            ZText {
                Layout.fillWidth: true
                Layout.maximumWidth: 420
                Layout.alignment: Qt.AlignHCenter
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: {
                    switch (root.currentSlide) {
                        case 0: return I18n.t("Gọi thoại, gọi video 1-1 và chia sẻ màn hình ngay trên máy tính; gọi video nhóm có lưới thành viên và chia sẻ màn hình",
                                              "Voice calls, 1-on-1 video calls and screen sharing right from your desktop; group video calls with a member grid and screen sharing");
                        case 1: return I18n.t("Tin nhắn mới, trạng thái đã đọc, ghim và thẻ phân loại luôn khớp với điện thoại. Tin nhắn cũ có thể chuyển sang máy tính trong Cài đặt › Dữ liệu",
                                              "New messages, read status, pins and labels stay in step with your phone. Older history can be moved over in Settings › Data");
                        case 2: return I18n.t("Chia sẻ tập tin, tài liệu dung lượng lên đến 1 GB — kéo thả vào khung chat để đính kèm nhanh",
                                              "Share files and documents up to 1 GB — drag them into the chat to attach quickly");
                        case 3: return I18n.t("Lưu các tin nhắn thường dùng, rồi gõ / trong ô nhập để gửi lại chỉ trong một chạm",
                                              "Save the messages you send often, then type / in the composer to send one in a tap");
                        case 4: return I18n.t("Bấm %1 để chống nhìn trộm, đặt mã khóa cho Zalos và ẩn trò chuyện bằng mã PIN",
                                              "Press %1 for anti-peeking, lock Zalos with a passcode and hide chats behind a PIN")
                                       .arg(root.keyText("privacy.antiPeeking"));
                        case 5: return I18n.t("%1 để tìm kiếm, %2 để sang hội thoại tiếp theo, %3 để xem mọi phím tắt",
                                              "%1 to search, %2 for the next chat, %3 for every shortcut")
                                       .arg(root.keyText("chat.search")).arg(root.keyText("chat.next")).arg(root.keyText("app.shortcuts"));
                        case 6: return I18n.t("%1 mở tìm kiếm. Gõ from: để lọc theo người gửi, in: theo hội thoại, has:image để chỉ xem ảnh, after: và before: để lọc theo ngày (dạng năm-tháng-ngày)",
                                              "%1 opens search. Type from: for a sender, in: for a chat, has:image to see only photos, after: and before: for dates (year-month-day)")
                                       .arg(root.keyText("chat.search"));
                        case 7: return I18n.t("%1 và %2 chuyển giữa các tin nhắn để chọn tin cần trả lời, rồi soạn trả lời ngay trong ô nhập",
                                              "%1 and %2 move between messages to pick the one to reply to, then type your reply in the composer")
                                       .arg(root.keyText("composer.replyPrevious")).arg(root.keyText("composer.replyNext"));
                        case 8: return I18n.t("Mở menu soạn tin, chọn Hẹn giờ gửi tin nhắn để tin được gửi đúng giờ đã đặt. Xem và hủy tin đã hẹn ngay trong hội thoại",
                                              "Open the composer menu and choose Schedule message to send it at the time you set. See and cancel scheduled messages right in the chat");
                        case 9: return I18n.t("%1 chụp vùng màn hình, %2 chụp cửa sổ Zalos. Làm mờ hoặc cắt ảnh trước khi lưu hoặc gửi",
                                              "%1 captures a region of the screen, %2 captures the Zalos window. Blur or crop the picture before you save or send it")
                                       .arg(root.keyText("app.screenshot")).arg(root.keyText("app.screenshotWindow"));
                        case 10: return I18n.t("%1 đến %2 mở ngay hội thoại ghim thứ 1 đến thứ 5 mà không cần tìm trong danh sách",
                                              "%1 to %2 open pinned chats 1 to 5 straight away, without searching the list")
                                       .arg(root.keyText("chat.pinned1")).arg(root.keyText("chat.pinned5"));
                        case 11: return I18n.t("Mở thông tin hội thoại, chọn Nhắc hẹn để tạo nhắc việc có giờ và lặp lại; xem lại hoặc xóa khi cần",
                                              "Open the chat info, choose Reminders to add a timed reminder with optional repeats; review or delete it when needed");
                        case 12: return I18n.t("Trong thông tin hội thoại, bật Tin nhắn tự xóa để tin nhắn tự biến mất sau khoảng thời gian bạn chọn",
                                              "In the chat info, turn on Disappearing messages so messages vanish after the time you choose");
                        case 13: return I18n.t("Nhấn giữa chuột trong khung tin nhắn để bắt đầu cuộn; kéo lên hoặc xuống để cuộn nhanh hơn, thả nút để dừng hoặc nhấn Esc",
                                              "Press the middle button in the message list to start autoscrolling; drag up or down to scroll faster, release to stop or press Esc");
                        default: return "";
                    }
                }
                color: ThemeManager.secondaryTextColor
            }

            PageDotsItem {
                objectName: "welcomeDots"
                Layout.alignment: Qt.AlignHCenter
                count: root.totalSlides
                current: root.currentSlide
                onChosen: function(index: int): void { root.currentSlide = index; }
            }

            CenteredFlowItem {
                objectName: "welcomeDiscover"
                Layout.fillWidth: true
                Layout.minimumHeight: firstSlideButton.implicitHeight
                spacing: Theme.dp(8)

                SlideButton { id: firstSlideButton; slot: 0 }
                SlideButton { slot: 1 }
                SlideButton { slot: 2 }
            }
        }
    }

    ChevronButton {
        anchors.left: root.left
        anchors.leftMargin: Theme.dp(20)
        anchors.verticalCenter: root.verticalCenter
        iconName: "chevron_left"
        tooltip: I18n.t("Trước", "Previous")
        onClicked: root.prevSlide()
    }

    ChevronButton {
        anchors.right: root.right
        anchors.rightMargin: Theme.dp(20)
        anchors.verticalCenter: root.verticalCenter
        iconName: "chevron_right"
        tooltip: I18n.t("Tiếp", "Next")
        onClicked: root.nextSlide()
    }
}
