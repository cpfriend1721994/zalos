pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import QtQuick.Window
import Zalos

Rectangle {
    id: root
    objectName: "welcomeArea"
    readonly property bool windowShowing: UiWindow.showing
    color: ThemeManager.chatBackgroundColor

    property int currentSlide: 0
    readonly property int totalSlides: 6

    readonly property bool showChevrons: width >= 480
    readonly property int sideMargin: showChevrons ? 80 : 16

    function shortcutText(command: string): string {
        return ZaloClient.shortcuts.primaryText(command);
    }

    function keyText(command: string): string {
        const keys = root.shortcutText(command);
        return keys.length > 0 ? keys : "—";
    }

    function keyParts(command: string): var {
        const keys = root.shortcutText(command);
        return keys.length > 0 ? keys.split("+") : [];
    }

    function discoverRows(): var {
        const slots = [];
        const widths = [];
        for (let i = 0; i < 3; ++i) {
            if (root.slideButtonText(i).length === 0) continue;
            slots.push(i);
            widths.push([measure0, measure1, measure2][i].implicitWidth);
        }
        const count = slots.length;
        const spacing = Theme.dp(8);
        let cols = Math.max(1, count);
        for (; cols > 1; --cols) {
            const colMax = [];
            for (let c = 0; c < cols; ++c) colMax.push(0);
            for (let i = 0; i < count; ++i) {
                const c = i % cols;
                if (widths[i] > colMax[c]) colMax[c] = widths[i];
            }
            let total = (cols - 1) * spacing;
            for (let c = 0; c < cols; ++c) total += colMax[c];
            if (total <= mainCol.width) break;
        }
        const rows = [];
        for (let start = 0; start < count; start += cols) rows.push(slots.slice(start, start + cols));
        return rows;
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
        running: root.visible && root.windowShowing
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

                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: I18n.tr("welcome_title")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontHero
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }

                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    Layout.maximumWidth: 520
                    Layout.alignment: Qt.AlignHCenter
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: I18n.tr("welcome_desc")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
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
                        visible: root.currentSlide === 0
                        anchors.fill: parent

                        Rectangle {
                            anchors.centerIn: parent
                            anchors.horizontalCenterOffset: -Theme.dp(28)
                            width: Theme.dp(170)
                            height: Theme.dp(120)
                            radius: Theme.dp(12)
                            clip: true
                            color: (ThemeManager.infoBackgroundColor)
                            border.color: Theme.zaloBlue
                            border.width: 2

                            Rectangle {
                                anchors.bottom: parent.bottom
                                anchors.bottomMargin: Theme.dp(8)
                                anchors.left: parent.left
                                anchors.leftMargin: Theme.dp(12)
                                width: Theme.dp(70)
                                height: Theme.dp(50)
                                radius: Theme.dp(8)
                                color: (ThemeManager.accentTonalColor)
                                rotation: 45
                            }
                            Rectangle {
                                anchors.bottom: parent.bottom
                                anchors.bottomMargin: Theme.dp(8)
                                anchors.right: parent.right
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
                                anchors.top: parent.top
                                anchors.topMargin: Theme.dp(16)
                                anchors.left: parent.left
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
                            anchors.right: parent.right
                            anchors.rightMargin: Theme.dp(12)
                            anchors.verticalCenter: parent.verticalCenter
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

                                Text {
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                    text: I18n.t("Cuộc gọi HD", "HD Calls")
                                    wrapMode: Text.WordWrap
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontCaption
                                    font.weight: Font.DemiBold
                                    color: ThemeManager.textColor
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

                                    Text {
                                        id: copyLabel
                                        anchors.centerIn: parent
                                        text: I18n.t("Gọi ngay", "Call now")
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontTiny
                                        font.weight: Font.DemiBold
                                        color: Theme.textOnColor
                                    }
                                }
                            }
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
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
                        visible: root.currentSlide === 1
                        anchors.fill: parent

                        Rectangle {
                            anchors.top: parent.top
                            anchors.topMargin: Theme.dp(10)
                            anchors.right: parent.right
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
                            anchors.top: parent.top
                            anchors.topMargin: Theme.dp(20)
                            anchors.right: parent.right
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
                            width: Theme.dp(110)
                            height: Theme.dp(75)
                            radius: Theme.dp(8)
                            color: Theme.warningColor

                            Rectangle {
                                anchors.top: parent.top
                                anchors.left: parent.left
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
                                Text { Layout.alignment: Qt.AlignHCenter; text: "1 GB"; font.family: Theme.fontFamily; font.weight: Font.DemiBold; font.pixelSize: Theme.fontTitleLarge; color: "#D97706" }
                            }
                        }
                    }

                    Item {
                        visible: root.currentSlide === 3
                        anchors.fill: parent

                        Rectangle {
                            anchors.centerIn: parent
                            width: Theme.dp(160)
                            height: Theme.dp(120)
                            radius: Theme.dp(16)
                            color: (ThemeManager.infoBackgroundColor)
                            border.color: Theme.zaloBlue
                            border.width: 1.5

                            ColumnLayout {
                                anchors.centerIn: parent
                                width: parent.width - 16
                                spacing: Theme.dp(8)
                                ZIcon { Layout.alignment: Qt.AlignHCenter; name: "chat"; size: 36; color: Theme.zaloBlue }
                                Text {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignHCenter
                                    elide: Text.ElideRight
                                    text: I18n.t("⚡ Gửi tức thì", "⚡ Instant send")
                                    font.family: Theme.fontFamily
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

                                        Text {
                                            textFormat: Text.PlainText
                                            id: keyCapText
                                            anchors.fill: parent
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                            text: keyCap.modelData
                                            font.family: Theme.fontFamily
                                            font.weight: Font.DemiBold
                                            font.pixelSize: Theme.fontTitle
                                            color: Theme.zaloBlue
                                        }
                                    }
                                }
                            }
                        }
                    }

                }
            }

            Text {
                textFormat: Text.PlainText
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
                        default: return "";
                    }
                }
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontTitle
                font.weight: Font.DemiBold
                color: Theme.zaloBlue
            }

            Text {
                textFormat: Text.PlainText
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
                        default: return "";
                    }
                }
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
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
                    model: root.discoverRows()
                    delegate: RowLayout {
                        id: discoverRow
                        required property var modelData
                        Layout.alignment: Qt.AlignHCenter
                        spacing: Theme.dp(8)

                        Repeater {
                            model: discoverRow.modelData
                            delegate: ZButton {
                                required property int modelData
                                objectName: "welcomeSlideButton" + modelData
                                variant: "tonal"
                                iconName: root.slideButtonIcon(modelData)
                                text: root.slideButtonText(modelData)
                                onClicked: root.runSlideButton(modelData)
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
        anchors.left: parent.left
        anchors.leftMargin: Theme.dp(20)
        anchors.verticalCenter: parent.verticalCenter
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
        anchors.right: parent.right
        anchors.rightMargin: Theme.dp(20)
        anchors.verticalCenter: parent.verticalCenter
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
