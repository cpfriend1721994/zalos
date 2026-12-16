pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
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

    ShortcutLayout {
        id: shortcutLayout
    }
    readonly property list<string> emptyKeyParts: []
    readonly property int discoverCount: (root.slideButtonText(0) !== "" ? 1 : 0)
                                       + (root.slideButtonText(1) !== "" ? 1 : 0)
                                       + (root.slideButtonText(2) !== "" ? 1 : 0)
    readonly property int discoverCols: root.computeDiscoverCols()
    readonly property int discoverRowCount: root.discoverCount > 0
                                          ? Math.ceil(root.discoverCount / Math.max(1, root.discoverCols))
                                          : 0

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

    function computeDiscoverCols(): int {
        const count = root.discoverCount;
        if (count <= 1) return count;
        const spacing = Theme.dp(8);
        const maxW = mainCol.width;
        const w0 = measure0.implicitWidth;
        const w1 = measure1.implicitWidth;
        const w2 = measure2.implicitWidth;
        if (count === 2) return (w0 + spacing + w1 <= maxW) ? 2 : 1;
        if (w0 + w1 + w2 + 2 * spacing <= maxW) return 3;
        if (Math.max(w0, w2) + w1 + spacing <= maxW) return 2;
        return 1;
    }
    function slideButtonText(slot: int): string {
        switch (root.currentSlide) {
        case 0: return slot === 0 ? I18n.t("Nhạc chuông cuộc gọi", "Call ringtones") : "";
        case 1: return slot === 0 ? I18n.t("Đồng bộ từ điện thoại", "Sync from your phone")
                     : (slot === 1 ? I18n.t("Dữ liệu & bộ nhớ", "Data & storage") : "");
        case 2: return slot === 0 ? I18n.t("Mở kho tệp", "Open my files")
                     : (slot === 1 ? I18n.t("Dung lượng tệp đã tải", "Downloaded file space") : "");
        case 3: return slot === 0 ? I18n.t("Cài đặt trò chuyện", "Chat settings") : "";
        case 4: return slot === 0 ? (ZaloClient.antiPeeking ? I18n.t("Tắt chống nhìn trộm", "Turn off anti-peeking")
                                                           : I18n.t("Bật chống nhìn trộm", "Turn on anti-peeking"))
                     : (slot === 1 ? I18n.t("Khóa Zalos", "Lock Zalos") : (slot === 2 ? I18n.t("Quyền riêng tư", "Privacy settings") : ""));
        case 5: return slot === 0 ? I18n.t("Xem phím tắt", "Keyboard shortcuts") : "";
        default: return "";
        }
    }
    function slideButtonIcon(slot: int): string {
        switch (root.currentSlide) {
        case 0: return "bell";
        case 1: return slot === 0 ? "refresh" : "folder";
        case 2: return slot === 0 ? "cloud" : "download";
        case 3: return "chat";
        case 4: return slot === 0 ? "eye" : (slot === 1 ? "lock" : "shield");
        case 5: return "keyboard";
        default: return "";
        }
    }
    function runSlideButton(slot: int): void {
        switch (root.currentSlide) {
        case 0: ZaloClient.openSettings("notifications"); return;
        case 1: ZaloClient.openSettings(slot === 0 ? "sync" : "storage"); return;
        case 2: if (slot === 0) ZaloClient.openMyCloud(); else ZaloClient.openSettings("storage"); return;
        case 3: ZaloClient.openSettings("chat"); return;
        case 4:
            if (slot === 0) ZaloClient.setAntiPeeking(!ZaloClient.antiPeeking);
            else if (slot === 1) ZaloClient.appLock.lock();
            else ZaloClient.openSettings("privacy");
            return;
        case 5: UiWindow.shortcutsRequested(); return;
        default: return;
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

        T.ScrollBar.vertical: ZScrollBar {
            policy: T.ScrollBar.AsNeeded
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

                    Item {
                        id: slide0Layer
                        visible: root.currentSlide === 0
                        anchors.fill: parent

                        Rectangle {
                            anchors.centerIn: parent
                            anchors.horizontalCenterOffset: -Theme.dp(28)
                            id: slide0Video
                            width: Theme.dp(170)
                            height: Theme.dp(120)
                            radius: Theme.dp(12)
                            clip: true
                            color: (ThemeManager.infoBackgroundColor)
                            border.color: Theme.zaloBlue
                            border.width: 2

                            Rectangle {
                                anchors.bottom: slide0Video.bottom
                                anchors.bottomMargin: Theme.dp(8)
                                anchors.left: slide0Video.left
                                anchors.leftMargin: Theme.dp(12)
                                width: Theme.dp(70)
                                height: Theme.dp(50)
                                radius: Theme.dp(8)
                                color: (ThemeManager.accentTonalColor)
                                rotation: 45
                            }
                            Rectangle {
                                anchors.bottom: slide0Video.bottom
                                anchors.bottomMargin: Theme.dp(8)
                                anchors.right: slide0Video.right
                                anchors.rightMargin: Theme.dp(16)
                                width: Theme.dp(90)
                                height: Theme.dp(60)
                                radius: Theme.dp(8)
                                color: (ThemeManager.accentTonalColor)
                                rotation: 45
                            }

                            Rectangle {
                                width: Theme.dp(20)
                                height: Theme.dp(20)
                                radius: Theme.dp(10)
                                color: Theme.warningColor
                                anchors.top: slide0Video.top
                                anchors.topMargin: Theme.dp(16)
                                anchors.left: slide0Video.left
                                anchors.leftMargin: Theme.dp(20)
                            }
                        }

                        Rectangle {
                            anchors.centerIn: parent
                            anchors.horizontalCenterOffset: -Theme.dp(28)
                            width: Theme.dp(194)
                            height: Theme.dp(144)
                            color: "transparent"
                            border.color: Theme.zaloBlue
                            border.width: 2
                            radius: Theme.dp(16)
                        }

                        Rectangle {
                            anchors.right: slide0Layer.right
                            anchors.rightMargin: Theme.dp(12)
                            anchors.verticalCenter: slide0Layer.verticalCenter
                            anchors.verticalCenterOffset: -Theme.dp(10)
                            width: Theme.dp(110)
                            height: Theme.dp(130)
                            radius: Theme.dp(10)
                            color: ThemeManager.surfaceColor
                            border.color: ThemeManager.borderColor
                            border.width: 1

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: Theme.dp(10)
                                spacing: Theme.dp(6)

                                ZText {
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                    text: I18n.t("Cuộc gọi HD", "HD Calls")
                                    wrapMode: Text.WordWrap
                                    font.pixelSize: Theme.fontCaption
                                    font.weight: Font.DemiBold
                                }

                                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: Theme.dp(3); radius: 1.5; color: ThemeManager.accentTonalColor }
                                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: Theme.dp(3); radius: 1.5; color: ThemeManager.accentTonalColor }
                                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: Theme.dp(3); radius: 1.5; color: ThemeManager.accentTonalColor }
                                Rectangle { Layout.preferredWidth: Theme.dp(45); Layout.preferredHeight: Theme.dp(3); radius: 1.5; color: ThemeManager.accentTonalColor }

                                Item { Layout.fillHeight: true }

                                Rectangle {
                                    Layout.alignment: Qt.AlignRight
                                    Layout.preferredWidth: copyLabel.implicitWidth + Theme.dp(16)
                                    Layout.preferredHeight: Theme.dp(24)
                                    radius: Theme.dp(6)
                                    color: Theme.zaloBlue

                                    ZText {
                                        id: copyLabel
                                        anchors.centerIn: parent
                                        text: I18n.t("Gọi ngay", "Call now")
                                        font.pixelSize: Theme.fontTiny
                                        font.weight: Font.DemiBold
                                        color: Theme.textOnColor
                                    }
                                }
                            }
                        }

                        Rectangle {
                            anchors.left: slide0Layer.left
                            anchors.verticalCenter: slide0Layer.verticalCenter
                            width: Theme.dp(44)
                            height: Theme.dp(44)
                            radius: width / 2
                            color: (ThemeManager.infoBackgroundColor)
                            border.color: Theme.zaloBlue
                            border.width: 2

                            ZIcon {
                                anchors.centerIn: parent
                                name: "video"
                                size: 22
                                color: Theme.zaloBlue
                            }
                        }
                    }

                    Item {
                        id: slide1Layer
                        visible: root.currentSlide === 1
                        anchors.fill: parent

                        Rectangle {
                            anchors.top: slide1Layer.top
                            anchors.topMargin: Theme.dp(10)
                            anchors.right: slide1Layer.right
                            anchors.rightMargin: Theme.dp(40)
                            width: Theme.dp(60)
                            height: Theme.dp(40)
                            radius: Theme.dp(8)
                            color: ThemeManager.accentColor

                            ZIcon {
                                anchors.centerIn: parent
                                name: "image"
                                size: 20
                                color: Theme.textOnColor
                            }
                        }

                        Rectangle {
                            anchors.top: slide1Layer.top
                            anchors.topMargin: Theme.dp(20)
                            anchors.right: slide1Layer.right
                            anchors.rightMargin: Theme.dp(10)
                            width: Theme.dp(70)
                            height: Theme.dp(34)
                            radius: Theme.dp(8)
                            color: Theme.warningColor
                        }

                        Rectangle {
                            anchors.centerIn: parent
                            anchors.horizontalCenterOffset: -Theme.dp(30)
                            width: Theme.dp(140)
                            height: Theme.dp(90)
                            radius: Theme.dp(45)
                            color: Theme.zaloBlue

                            ZIcon {
                                anchors.centerIn: parent
                                name: "chevron_down"
                                size: 28
                                color: Theme.textOnColor
                            }
                        }

                        Rectangle {
                            anchors.centerIn: parent
                            anchors.horizontalCenterOffset: Theme.dp(30)
                            anchors.verticalCenterOffset: Theme.dp(20)
                            id: slide1Preview
                            width: Theme.dp(110)
                            height: Theme.dp(75)
                            radius: Theme.dp(8)
                            color: Theme.warningColor

                            Rectangle {
                                anchors.top: slide1Preview.top
                                anchors.left: slide1Preview.left
                                width: Theme.dp(40)
                                height: Theme.dp(12)
                                radius: Theme.dp(4)
                                color: Theme.warningColor
                            }

                            Rectangle {
                                anchors.centerIn: parent
                                width: Theme.dp(90)
                                height: Theme.dp(50)
                                radius: Theme.dp(6)
                                color: ThemeManager.surfaceColor
                            }
                        }
                    }

                    Item {
                        visible: root.currentSlide === 2
                        anchors.fill: parent

                        Rectangle {
                            anchors.centerIn: parent
                            width: Theme.dp(150)
                            height: Theme.dp(120)
                            radius: Theme.dp(16)
                            color: (ThemeManager.warningBackgroundColor)
                            border.color: Theme.warningColor
                            border.width: 1.5

                            ColumnLayout {
                                anchors.centerIn: parent
                                spacing: Theme.dp(8)
                                ZIcon { Layout.alignment: Qt.AlignHCenter; name: "clip"; size: 36; color: Theme.warningColor }
                                ZText { Layout.alignment: Qt.AlignHCenter; text: "1 GB"; font.weight: Font.DemiBold; font.pixelSize: Theme.fontTitleLarge; color: "#D97706" }
                            }
                        }
                    }

                    Item {
                        visible: root.currentSlide === 3
                        anchors.fill: parent

                        Rectangle {
                            anchors.centerIn: parent
                            id: slide3Card
                            width: Theme.dp(160)
                            height: Theme.dp(120)
                            radius: Theme.dp(16)
                            color: (ThemeManager.infoBackgroundColor)
                            border.color: Theme.zaloBlue
                            border.width: 1.5

                            ColumnLayout {
                                anchors.centerIn: parent
                                width: slide3Card.width - 16
                                spacing: Theme.dp(8)
                                ZIcon { Layout.alignment: Qt.AlignHCenter; name: "chat"; size: 36; color: Theme.zaloBlue }
                                ZText {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignHCenter
                                    elide: Text.ElideRight
                                    text: I18n.t("⚡ Gửi tức thì", "⚡ Instant send")
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fontBodyLarge
                                    color: Theme.zaloBlue
                                }
                            }
                        }
                    }

                    Item {
                        visible: root.currentSlide === 4
                        anchors.fill: parent

                        Rectangle {
                            anchors.centerIn: parent
                            width: Theme.dp(180)
                            height: Theme.dp(120)
                            radius: Theme.dp(16)
                            color: (ThemeManager.infoBackgroundColor)
                            border.color: Theme.zaloBlue
                            border.width: 1.5

                            RowLayout {
                                anchors.centerIn: parent
                                spacing: Theme.dp(18)
                                ZIcon { name: "eye_off"; size: 34; color: Theme.zaloBlue }
                                ZIcon { name: "lock"; size: 34; color: Theme.zaloBlue }
                                ZIcon { name: "shield"; size: 34; color: Theme.zaloBlue }
                            }
                        }
                    }

                    Item {
                        visible: root.currentSlide === 5
                        anchors.fill: parent

                        Rectangle {
                            anchors.centerIn: parent
                            width: Theme.dp(200)
                            height: Theme.dp(120)
                            radius: Theme.dp(16)
                            color: (ThemeManager.infoBackgroundColor)
                            border.color: Theme.zaloBlue
                            border.width: 1.5

                            Row {
                                anchors.centerIn: parent
                                spacing: Theme.dp(6)

                                Repeater {
                                    model: root.keyParts("chat.search")
                                    delegate: Rectangle {
                                        id: keyCap
                                        required property string modelData
                                        width: Math.max(Theme.dp(44), keyCapText.implicitWidth + Theme.dp(22))
                                        height: Theme.dp(44)
                                        radius: Theme.dp(8)
                                        color: ThemeManager.surfaceColor
                                        border.color: Theme.zaloBlue
                                        border.width: 1.5

                                        ZText {
                                            id: keyCapText
                                            anchors.fill: parent
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                            text: keyCap.modelData
                                            font.weight: Font.DemiBold
                                            font.pixelSize: Theme.fontTitle
                                            color: Theme.zaloBlue
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Item {
                        visible: root.currentSlide === 6
                        anchors.fill: parent

                        ListModel {
                            id: wlSearchChips
                            ListElement { label: "from:" }
                            ListElement { label: "in:" }
                            ListElement { label: "has:image" }
                            ListElement { label: "after:" }
                        }

                        Rectangle {
                            anchors.centerIn: parent
                            id: slide4Search
                            width: Theme.dp(260)
                            height: Theme.dp(92)
                            radius: Theme.dp(14)
                            color: ThemeManager.surfaceColor
                            border.color: Theme.zaloBlue
                            border.width: 1.5

                            ZIcon {
                                anchors.left: slide4Search.left
                                anchors.leftMargin: Theme.dp(14)
                                anchors.top: slide4Search.top
                                anchors.topMargin: Theme.dp(14)
                                name: "search"
                                size: 18
                                color: Theme.zaloBlue
                            }

                            Flow {
                                anchors.left: slide4Search.left
                                anchors.right: slide4Search.right
                                anchors.bottom: slide4Search.bottom
                                anchors.margins: Theme.dp(14)
                                spacing: Theme.dp(6)

                                Repeater {
                                    model: wlSearchChips
                                    delegate: Rectangle {
                                        id: wlSearchChip
                                        required property string label
                                        width: wlSearchChipText.implicitWidth + Theme.dp(14)
                                        height: Theme.dp(24)
                                        radius: Theme.dp(12)
                                        color: ThemeManager.accentTonalColor

                                        ZText {
                                            id: wlSearchChipText
                                            anchors.centerIn: parent
                                            text: wlSearchChip.label
                                            font.pixelSize: Theme.fontCaption
                                            font.weight: Font.DemiBold
                                            color: Theme.zaloBlue
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Item {
                        id: slide7Reply
                        visible: root.currentSlide === 7
                        anchors.fill: parent

                        Column {
                            anchors.centerIn: parent
                            anchors.verticalCenterOffset: -Theme.dp(14)
                            spacing: Theme.dp(6)

                            Repeater {
                                model: 3
                                delegate: Rectangle {
                                    id: wlReplyBubble
                                    required property int index
                                    width: Theme.dp(200)
                                    height: Theme.dp(30)
                                    radius: Theme.dp(10)
                                    color: wlReplyBubble.index === 1 ? ThemeManager.accentTonalColor : ThemeManager.surfaceColor
                                    border.color: wlReplyBubble.index === 1 ? Theme.zaloBlue : ThemeManager.borderColor
                                    border.width: wlReplyBubble.index === 1 ? 2 : 1
                                }
                            }
                        }

                        Row {
                            id: wlReplyRow
                            anchors.horizontalCenter: slide7Reply.horizontalCenter
                            anchors.bottom: slide7Reply.bottom
                            anchors.bottomMargin: Theme.dp(10)
                            spacing: Theme.dp(6)

                            Repeater {
                                model: root.keyParts("composer.replyPrevious")
                                delegate: Rectangle {
                                    id: wlReplyPrevCap
                                    required property string modelData
                                    width: Math.max(Theme.dp(40), wlReplyPrevText.implicitWidth + Theme.dp(18))
                                    height: Theme.dp(36)
                                    radius: Theme.dp(8)
                                    color: ThemeManager.surfaceColor
                                    border.color: Theme.zaloBlue
                                    border.width: 1.5

                                    ZText {
                                        id: wlReplyPrevText
                                        anchors.fill: parent
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                        text: wlReplyPrevCap.modelData
                                        font.weight: Font.DemiBold
                                        color: Theme.zaloBlue
                                    }
                                }
                            }

                            ZText {
                                anchors.verticalCenter: wlReplyRow.verticalCenter
                                text: "/"
                                color: ThemeManager.secondaryTextColor
                            }

                            Repeater {
                                model: root.keyParts("composer.replyNext")
                                delegate: Rectangle {
                                    id: wlReplyNextCap
                                    required property string modelData
                                    width: Math.max(Theme.dp(40), wlReplyNextText.implicitWidth + Theme.dp(18))
                                    height: Theme.dp(36)
                                    radius: Theme.dp(8)
                                    color: ThemeManager.surfaceColor
                                    border.color: Theme.zaloBlue
                                    border.width: 1.5

                                    ZText {
                                        id: wlReplyNextText
                                        anchors.fill: parent
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                        text: wlReplyNextCap.modelData
                                        font.weight: Font.DemiBold
                                        color: Theme.zaloBlue
                                    }
                                }
                            }
                        }
                    }

                    Item {
                        visible: root.currentSlide === 8
                        anchors.fill: parent

                        Rectangle {
                            anchors.centerIn: parent
                            width: Theme.dp(250)
                            height: Theme.dp(110)
                            radius: Theme.dp(14)
                            color: ThemeManager.surfaceColor
                            border.color: ThemeManager.borderColor
                            border.width: 1
                            id: wlScheduleCard

                            ZIcon {
                                id: wlScheduleClock
                                anchors.left: wlScheduleCard.left
                                anchors.leftMargin: Theme.dp(16)
                                anchors.verticalCenter: wlScheduleCard.verticalCenter
                                name: "clock"
                                size: 34
                                color: Theme.zaloBlue
                            }

                            Column {
                                anchors.left: wlScheduleClock.right
                                anchors.leftMargin: Theme.dp(14)
                                anchors.right: wlScheduleCard.right
                                anchors.rightMargin: Theme.dp(16)
                                anchors.verticalCenter: wlScheduleCard.verticalCenter
                                spacing: Theme.dp(8)

                                Rectangle { width: Theme.dp(150); height: Theme.dp(8); radius: 4; color: ThemeManager.accentTonalColor }
                                Rectangle { width: Theme.dp(110); height: Theme.dp(8); radius: 4; color: ThemeManager.accentTonalColor }
                                Rectangle {
                                    width: scheduleLabel.implicitWidth + Theme.dp(16)
                                    height: Theme.dp(24)
                                    radius: Theme.dp(6)
                                    color: Theme.zaloBlue

                                    ZText {
                                        id: scheduleLabel
                                        anchors.centerIn: parent
                                        text: I18n.t("Hẹn giờ", "Schedule")
                                        font.pixelSize: Theme.fontTiny
                                        font.weight: Font.DemiBold
                                        color: Theme.textOnColor
                                    }
                                }
                            }
                        }
                    }

                    Item {
                        id: slide9Shot
                        visible: root.currentSlide === 9
                        anchors.fill: parent

                        Rectangle {
                            id: wlShotFrame
                            anchors.centerIn: parent
                            anchors.verticalCenterOffset: -Theme.dp(14)
                            width: Theme.dp(230)
                            height: Theme.dp(108)
                            radius: Theme.dp(10)
                            color: ThemeManager.infoBackgroundColor
                            border.color: ThemeManager.borderColor
                            border.width: 1

                            Rectangle {
                                anchors.centerIn: parent
                                width: Theme.dp(140)
                                height: Theme.dp(72)
                                color: "transparent"
                                border.color: Theme.zaloBlue
                                border.width: 2
                            }
                        }

                        Row {
                            anchors.horizontalCenter: slide9Shot.horizontalCenter
                            anchors.bottom: slide9Shot.bottom
                            anchors.bottomMargin: Theme.dp(10)
                            spacing: Theme.dp(6)

                            Repeater {
                                model: root.keyParts("app.screenshot")
                                delegate: Rectangle {
                                    id: wlShotCap
                                    required property string modelData
                                    width: Math.max(Theme.dp(40), wlShotText.implicitWidth + Theme.dp(18))
                                    height: Theme.dp(36)
                                    radius: Theme.dp(8)
                                    color: ThemeManager.surfaceColor
                                    border.color: Theme.zaloBlue
                                    border.width: 1.5

                                    ZText {
                                        id: wlShotText
                                        anchors.fill: parent
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                        text: wlShotCap.modelData
                                        font.weight: Font.DemiBold
                                        color: Theme.zaloBlue
                                    }
                                }
                            }
                        }
                    }

                    Item {
                        id: slide10Pin
                        visible: root.currentSlide === 10
                        anchors.fill: parent

                        Column {
                            anchors.centerIn: parent
                            anchors.verticalCenterOffset: -Theme.dp(14)
                            spacing: Theme.dp(6)

                            Repeater {
                                model: 3
                                delegate: Rectangle {
                                    id: wlPinRow
                                    required property int index
                                    width: Theme.dp(220)
                                    height: Theme.dp(30)
                                    radius: Theme.dp(10)
                                    color: ThemeManager.surfaceColor
                                    border.color: wlPinRow.index === 0 ? Theme.zaloBlue : ThemeManager.borderColor
                                    border.width: wlPinRow.index === 0 ? 2 : 1

                                    ZIcon {
                                        anchors.left: wlPinRow.left
                                        anchors.leftMargin: Theme.dp(10)
                                        anchors.verticalCenter: wlPinRow.verticalCenter
                                        name: "pin"
                                        size: 16
                                        color: wlPinRow.index === 0 ? Theme.zaloBlue : ThemeManager.secondaryTextColor
                                    }
                                }
                            }
                        }

                        Row {
                            anchors.horizontalCenter: slide10Pin.horizontalCenter
                            anchors.bottom: slide10Pin.bottom
                            anchors.bottomMargin: Theme.dp(10)
                            spacing: Theme.dp(6)

                            Repeater {
                                model: root.keyParts("chat.pinned1")
                                delegate: Rectangle {
                                    id: wlPinCap
                                    required property string modelData
                                    width: Math.max(Theme.dp(40), wlPinText.implicitWidth + Theme.dp(18))
                                    height: Theme.dp(36)
                                    radius: Theme.dp(8)
                                    color: ThemeManager.surfaceColor
                                    border.color: Theme.zaloBlue
                                    border.width: 1.5

                                    ZText {
                                        id: wlPinText
                                        anchors.fill: parent
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                        text: wlPinCap.modelData
                                        font.weight: Font.DemiBold
                                        color: Theme.zaloBlue
                                    }
                                }
                            }
                        }
                    }

                    Item {
                        visible: root.currentSlide === 11
                        anchors.fill: parent

                        Rectangle {
                            anchors.centerIn: parent
                            width: Theme.dp(250)
                            height: Theme.dp(110)
                            radius: Theme.dp(14)
                            color: ThemeManager.surfaceColor
                            border.color: Theme.zaloBlue
                            border.width: 1.5
                            id: slide11Card

                            ZIcon {
                                id: wlReminderBell
                                anchors.left: slide11Card.left
                                anchors.leftMargin: Theme.dp(16)
                                anchors.top: slide11Card.top
                                anchors.topMargin: Theme.dp(16)
                                name: "bell"
                                size: 30
                                color: Theme.zaloBlue
                            }

                            ZText {
                                anchors.left: wlReminderBell.right
                                anchors.leftMargin: Theme.dp(12)
                                anchors.right: slide11Card.right
                                anchors.rightMargin: Theme.dp(16)
                                anchors.verticalCenter: wlReminderBell.verticalCenter
                                text: I18n.t("Nhắc hẹn", "Reminders")
                                font.weight: Font.DemiBold
                                font.pixelSize: Theme.fontTitle
                                color: Theme.zaloBlue
                            }

                            Column {
                                anchors.left: slide11Card.left
                                anchors.leftMargin: Theme.dp(16)
                                anchors.right: slide11Card.right
                                anchors.rightMargin: Theme.dp(16)
                                anchors.bottom: slide11Card.bottom
                                anchors.bottomMargin: Theme.dp(16)
                                spacing: Theme.dp(8)

                                Rectangle { width: Theme.dp(200); height: Theme.dp(8); radius: 4; color: ThemeManager.accentTonalColor }
                                Rectangle { width: Theme.dp(140); height: Theme.dp(8); radius: 4; color: ThemeManager.accentTonalColor }
                            }
                        }
                    }

                    Item {
                        id: slide12Layer
                        visible: root.currentSlide === 12
                        anchors.fill: parent

                        Column {
                            anchors.centerIn: parent
                            spacing: Theme.dp(8)

                            Repeater {
                                model: 3
                                delegate: Rectangle {
                                    id: wlFadeBubble
                                    required property int index
                                    width: Theme.dp(220)
                                    height: Theme.dp(26)
                                    radius: Theme.dp(10)
                                    color: ThemeManager.accentTonalColor
                                    opacity: 1 - wlFadeBubble.index * 0.3
                                }
                            }
                        }

                        Rectangle {
                            anchors.right: slide12Layer.right
                            anchors.rightMargin: Theme.dp(28)
                            anchors.bottom: slide12Layer.bottom
                            anchors.bottomMargin: Theme.dp(20)
                            width: wlTtlRow.implicitWidth + Theme.dp(20)
                            height: Theme.dp(32)
                            radius: Theme.dp(16)
                            color: Theme.zaloBlue

                            Row {
                                id: wlTtlRow
                                anchors.centerIn: parent
                                spacing: Theme.dp(6)

                                ZIcon {
                                    anchors.verticalCenter: wlTtlRow.verticalCenter
                                    name: "clock"
                                    size: 16
                                    color: Theme.textOnColor
                                }

                                ZText {
                                    anchors.verticalCenter: wlTtlRow.verticalCenter
                                    text: I18n.t("Tự xóa", "Disappearing")
                                    font.pixelSize: Theme.fontTiny
                                    font.weight: Font.DemiBold
                                    color: Theme.textOnColor
                                }
                            }
                        }
                    }

                    Item {
                        visible: root.currentSlide === 13
                        anchors.fill: parent

                        Rectangle {
                            id: wlAnchor
                            anchors.centerIn: parent
                            width: Theme.dp(44)
                            height: Theme.dp(44)
                            radius: width / 2
                            color: ThemeManager.infoBackgroundColor
                            border.color: Theme.zaloBlue
                            border.width: 2

                            Rectangle {
                                anchors.centerIn: parent
                                width: Theme.dp(8)
                                height: Theme.dp(8)
                                radius: width / 2
                                color: Theme.zaloBlue
                            }
                        }

                        ZIcon {
                            anchors.horizontalCenter: wlAnchor.horizontalCenter
                            anchors.bottom: wlAnchor.top
                            anchors.bottomMargin: Theme.dp(10)
                            name: "chevron_down"
                            size: 22
                            rotation: 180
                            color: ThemeManager.secondaryTextColor
                        }

                        ZIcon {
                            anchors.horizontalCenter: wlAnchor.horizontalCenter
                            anchors.top: wlAnchor.bottom
                            anchors.topMargin: Theme.dp(10)
                            name: "chevron_down"
                            size: 22
                            color: ThemeManager.secondaryTextColor
                        }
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
                        case 1: return I18n.t("Tin nhắn mới, trạng thái đã đọc, ghim và thẻ phân loại luôn khớp với điện thoại. Tin nhắn cũ có thể chuyển sang máy tính trong Cài đặt › Đồng bộ & sao lưu",
                                              "New messages, read status, pins and labels stay in step with your phone. Older history can be moved over in Settings › Sync & backup");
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

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 8

                Repeater {
                    model: root.totalSlides
                    Rectangle {
                        id: slideDot
                        required property int index
                        Layout.preferredWidth: 7
                        Layout.preferredHeight: 7
                        radius: 3.5
                        color: index === root.currentSlide ? Theme.zaloBlue : (ThemeManager.dividerColor)

                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -4
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.currentSlide = slideDot.index
                        }
                    }
                }
            }

            ColumnLayout {
                objectName: "welcomeDiscover"
                Layout.alignment: Qt.AlignHCenter
                Layout.maximumWidth: mainCol.width
                spacing: Theme.dp(8)

                Repeater {
                    model: root.discoverRowCount
                    delegate: RowLayout {
                        id: discoverRow
                        required property int index
                        readonly property int cols: Math.max(1, root.discoverCols)
                        readonly property int startSlot: discoverRow.index * discoverRow.cols
                        readonly property int itemCount: Math.max(0, Math.min(discoverRow.cols, root.discoverCount - discoverRow.startSlot))
                        Layout.alignment: Qt.AlignHCenter
                        spacing: Theme.dp(8)

                        Repeater {
                            model: discoverRow.itemCount
                            delegate: ZButton {
                                id: discoverBtn
                                required property int index
                                readonly property int slot: discoverRow.startSlot + discoverBtn.index
                                objectName: "welcomeSlideButton" + discoverBtn.slot
                                variant: "tonal"
                                iconName: root.slideButtonIcon(discoverBtn.slot)
                                text: root.slideButtonText(discoverBtn.slot)
                                onClicked: root.runSlideButton(discoverBtn.slot)
                            }
                        }
                    }
                }
            }

            Item {
                visible: false
                ZButton { id: measure0; text: root.slideButtonText(0); iconName: root.slideButtonIcon(0) }
                ZButton { id: measure1; text: root.slideButtonText(1); iconName: root.slideButtonIcon(1) }
                ZButton { id: measure2; text: root.slideButtonText(2); iconName: root.slideButtonIcon(2) }
            }
        }
    }

    Item {
        visible: root.showChevrons
        anchors.left: root.left
        anchors.leftMargin: Theme.dp(20)
        anchors.verticalCenter: root.verticalCenter
        width: Theme.dp(44)
        height: Theme.dp(44)

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: prevMouse.containsMouse ? (ThemeManager.hoverColor) : ThemeManager.hoverClearColor

            ZIcon {
                anchors.centerIn: parent
                name: "chevron_left"
                size: 24
                color: ThemeManager.secondaryTextColor
            }
        }

        MouseArea {
            id: prevMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.prevSlide()
            ZTip {
                shown: prevMouse.containsMouse
                text: I18n.t("Trước", "Previous")
            }
        }
    }

    Item {
        visible: root.showChevrons
        anchors.right: root.right
        anchors.rightMargin: Theme.dp(20)
        anchors.verticalCenter: root.verticalCenter
        width: Theme.dp(44)
        height: Theme.dp(44)

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: nextMouse.containsMouse ? (ThemeManager.hoverColor) : ThemeManager.hoverClearColor

            ZIcon {
                anchors.centerIn: parent
                name: "chevron_right"
                size: 24
                color: ThemeManager.secondaryTextColor
            }
        }

        MouseArea {
            id: nextMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.nextSlide()
            ZTip {
                shown: nextMouse.containsMouse
                text: I18n.t("Tiếp", "Next")
            }
        }
    }
}
