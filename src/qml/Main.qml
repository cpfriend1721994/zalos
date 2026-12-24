pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

T.ApplicationWindow {
    id: mainWindow
    visible: !ZaloClient.launchHidden
    width: 1040
    height: 680
    minimumWidth: Theme.dp(360)
    minimumHeight: Theme.dp(420)
    title: "Zalos"
    color: ThemeManager.backgroundColor
    font.family: Theme.fontFamily

    readonly property bool isCompactMode: width < Theme.dp(720)
    readonly property bool isChatFocused: isCompactMode && ZaloClient.currentNavigationTab === "messages"
                                          && ZaloClient.currentConversationId !== ""
    property bool shortcutsHelpOpen: false
    readonly property bool anyModalOpen: mainWindow.shortcutsHelpOpen
                                      || ZaloClient.ui.showUserProfileModal
                                      || ZaloClient.ui.showMyDocsProfileModal
                                      || ZaloClient.polls.dialogId > 0
                                      || ZaloClient.ui.showSettingsModal
                                      || ZaloClient.ui.showAddFriendModal
                                      || ZaloClient.ui.showCreateGroupModal
                                      || ZaloClient.ui.groupCallPickerId !== ""
                                      || ZaloClient.ui.labelMembersId > 0
                                      || ZaloClient.ui.showForwardModal
                                      || ZaloClient.ui.showCreatePollModal
                                      || ZaloClient.groupAdmin.manageOpen
                                      || ZaloClient.groupAdmin.joinOpen
                                      || ZaloClient.labels.manageOpen
                                      || ZaloClient.ui.showBusinessToolsModal
                                      || ZaloClient.ui.showBankAccountsModal
                                      || ZaloClient.showSyncPrompt
                                      || ZaloClient.screenshot.previewOpen
    onAnyModalOpenChanged: if (mainWindow.anyModalOpen) UiWindow.dismissMenusRequested()
    Connections {
        target: ImageViewerState
        function onOpenChanged(): void {
            if (ImageViewerState.open) UiWindow.dismissMenusRequested();
        }
    }
    readonly property CallOverlay callOverlay: callOverlayLoader.item as CallOverlay
    readonly property real callBarInset: callOverlay && !callOverlay.minimized ? callOverlay.controlBarHeight : 0
    function paneHasFocus(pane: Item): bool {
        let item = mainWindow.activeFocusItem;
        while (item) {
            if (item === pane) return true;
            item = item.parent;
        }
        return false;
    }
    function cyclePane(): void {
        const chat = chatAreaLoader.item as ChatArea;
        if (!chat) return;
        if (mainWindow.paneHasFocus(chatAreaLoader)) sidebar.focusConversationList();
        else chat.focusComposer();
    }
    function closeTopModal(): void {
        if (ZaloClient.screenshot.previewOpen) ZaloClient.screenshot.closePreview();
        else if (ZaloClient.showSyncPrompt) ZaloClient.dismissSyncPrompt(false);
        else if (mainWindow.shortcutsHelpOpen) mainWindow.shortcutsHelpOpen = false;
        else if (ZaloClient.ui.showUserProfileModal) {
            if (!(profileOverlay.item && (profileOverlay.item as UserProfileModal).cancelEditing())) ZaloClient.closeUserProfile();
        }
        else if (ZaloClient.ui.showMyDocsProfileModal) ZaloClient.ui.showMyDocsProfileModal = false;
        else if (ZaloClient.polls.dialogId > 0) {
            if (pollOverlay.item) (pollOverlay.item as PollVoteDialog).requestClose();
            else ZaloClient.polls.closeDialog();
        }
        else if (ZaloClient.ui.showBankAccountsModal) ZaloClient.ui.closeBankAccounts();
        else if (ZaloClient.ui.showBusinessToolsModal) ZaloClient.ui.closeBusinessTools();
        else if (ZaloClient.labels.manageOpen) ZaloClient.labels.manageOpen = false;
        else if (ZaloClient.groupAdmin.joinOpen) ZaloClient.groupAdmin.closeJoin();
        else if (ZaloClient.groupAdmin.manageOpen) ZaloClient.groupAdmin.closeManage();
        else if (ZaloClient.ui.groupCallPickerId !== "") ZaloClient.ui.closeGroupCallPicker();
        else if (ZaloClient.ui.showCreatePollModal) ZaloClient.ui.closeCreatePollModal();
        else if (ZaloClient.ui.showForwardModal) ZaloClient.ui.closeForwardModal();
        else if (ZaloClient.ui.showCreateGroupModal) ZaloClient.ui.closeCreateGroup();
        else if (ZaloClient.ui.showAddFriendModal) ZaloClient.ui.closeAddFriend();
        else if (ZaloClient.ui.showSettingsModal) ZaloClient.ui.closeSettings();
    }
    readonly property bool wheelZoomSuppressed: ImageViewerState.open || ZaloClient.appLock.locked || ZaloClient.screenshot.previewOpen
    function showScaleNotice(pct: int): void {
        noticeText.text = I18n.t("Tỉ lệ giao diện: %1%", "Interface scale: %1%").arg(pct);
        noticeBox.visible = true;
        noticeTimer.interval = 1400;
        noticeTimer.restart();
    }
    function applyZoomStep(delta: int): void {
        if (mainWindow.wheelZoomSuppressed) return;
        const pct = delta === 0 ? ZaloClient.settings.resetInterfaceScale() : ZaloClient.settings.stepInterfaceScale(delta);
        mainWindow.showScaleNotice(pct);
    }
    readonly property bool inActiveCall: !!(ZaloClient.calls.phase !== "" && ZaloClient.calls.phase !== "ended")
    property bool forceQuit: false
    property int preHideVisibility: Window.AutomaticVisibility
    property int preScreenshotVisibility: Window.AutomaticVisibility
    property int lastShownVisibility: Window.Windowed
    property var startupGeometry: null

    flags: ZaloClient.settings.customWindowFrameActive ? (Qt.Window | Qt.FramelessWindowHint) : Qt.Window

    header: WindowTitleBar {
        window: mainWindow
        visible: ZaloClient.settings.customWindowFrameActive && mainWindow.visibility !== Window.FullScreen
        height: visible ? implicitHeight : 0
    }

    WindowResizeFrame {
        parent: T.Overlay.overlay
        window: mainWindow
        visible: ZaloClient.settings.customWindowFrameActive
    }

    Binding {
        target: UiWindow
        property: "anyModalOpen"
        value: mainWindow.anyModalOpen
    }
    Binding {
        target: UiWindow
        property: "isChatFocused"
        value: mainWindow.isChatFocused
    }

    Component.onCompleted: {
        UiWindow.window = mainWindow
        ZaloClient.screenshot.registerWindow(mainWindow)
        I18n.setLanguage(ZaloClient.appLanguage)
        mainWindow.startupGeometry = ZaloClient.settings.windowGeometry()
        if (VariantRoles.roleNumber(mainWindow.startupGeometry, "width") >= mainWindow.minimumWidth)
            mainWindow.width = Math.round(VariantRoles.roleNumber(mainWindow.startupGeometry, "width"))
        if (VariantRoles.roleNumber(mainWindow.startupGeometry, "height") >= mainWindow.minimumHeight)
            mainWindow.height = Math.round(VariantRoles.roleNumber(mainWindow.startupGeometry, "height"))
        if (VariantRoles.roleBool(mainWindow.startupGeometry, "hasPosition")) {
            mainWindow.x = Math.round(VariantRoles.roleNumber(mainWindow.startupGeometry, "x"))
            mainWindow.y = Math.round(VariantRoles.roleNumber(mainWindow.startupGeometry, "y"))
        }
        if (VariantRoles.roleBool(mainWindow.startupGeometry, "maximized"))
            mainWindow.visibility = Window.Maximized
        mainWindow.startupGeometry = null
        ZaloClient.notifyWindowVisibility(mainWindow.visible && mainWindow.visibility !== Window.Hidden)
        mainWindow.ensureLoginWindowHeight()
    }

    function ensureLoginWindowHeight(): void {
        if (!loginLoader.active || !loginLoader.item) return;
        if (mainWindow.visibility !== Window.Windowed && mainWindow.visibility !== Window.AutomaticVisibility) return;
        var needed = (loginLoader.item as LoginView).requiredContentHeight || 0;
        var avail = Screen.desktopAvailableHeight > 0 ? Screen.desktopAvailableHeight - 40 : needed;
        var target = Math.min(needed, avail);
        if (target > mainWindow.height) {
            mainWindow.height = target;
        }
    }

    function recordGeometry(): void {
        if (mainWindow.visibility === Window.Maximized) {
            ZaloClient.settings.saveWindowGeometry(mainWindow.x, mainWindow.y, mainWindow.width, mainWindow.height, true)
        } else if (mainWindow.visibility === Window.Windowed || mainWindow.visibility === Window.AutomaticVisibility) {
            ZaloClient.settings.saveWindowGeometry(mainWindow.x, mainWindow.y, mainWindow.width, mainWindow.height, false)
        }
    }

    onXChanged: geomSaveTimer.restart()
    onYChanged: geomSaveTimer.restart()
    onWidthChanged: geomSaveTimer.restart()
    onHeightChanged: geomSaveTimer.restart()
    onVisibilityChanged: {
        recordGeometry()
        const shown = mainWindow.visibility
        if (shown === Window.Windowed || shown === Window.Maximized || shown === Window.FullScreen)
            lastShownVisibility = shown
        ZaloClient.notifyWindowVisibility(mainWindow.visible && mainWindow.visibility !== Window.Hidden)
    }
    onVisibleChanged: {
        ZaloClient.notifyWindowVisibility(mainWindow.visible && mainWindow.visibility !== Window.Hidden)
    }

    Timer {
        id: geomSaveTimer
        interval: 400
        repeat: false
        onTriggered: mainWindow.recordGeometry()
    }

    Connections {
        target: ZaloClient
        function onAppLanguageChanged(): void {
            if (I18n.currentLanguage !== ZaloClient.appLanguage) I18n.setLanguage(ZaloClient.appLanguage);
        }
        function onRequestHideForScreenshot(): void {
            if (mainWindow.visibility === Window.FullScreen
                    || mainWindow.visibility === Window.Maximized
                    || mainWindow.visibility === Window.Windowed) {
                mainWindow.preScreenshotVisibility = mainWindow.visibility;
            } else {
                mainWindow.preScreenshotVisibility = mainWindow.lastShownVisibility;
            }
            mainWindow.hide();
        }
        function onHideWindowRequested(): void {
            mainWindow.minimizeOrHideForCall();
        }
        function onRequestRestoreAfterScreenshot(): void {
            var target = mainWindow.preScreenshotVisibility;
            mainWindow.preScreenshotVisibility = Window.AutomaticVisibility;
            if (target === Window.AutomaticVisibility) {
                if (!mainWindow.visible
                        || mainWindow.visibility === Window.Hidden
                        || mainWindow.visibility === Window.Minimized) {
                    target = mainWindow.lastShownVisibility;
                }
            }
            if (target === Window.FullScreen) {
                if (!mainWindow.visible || mainWindow.visibility !== Window.FullScreen)
                    mainWindow.showFullScreen();
            } else if (target === Window.Maximized) {
                if (!mainWindow.visible || mainWindow.visibility !== Window.Maximized)
                    mainWindow.showMaximized();
            } else if (target !== Window.AutomaticVisibility) {
                if (!mainWindow.visible || mainWindow.visibility !== Window.Windowed)
                    mainWindow.showNormal();
            }
            mainWindow.raise();
            mainWindow.requestActivate();
        }
    }
    Connections {
        target: I18n
        function onLanguageChanged(lang: string): void {
            if (ZaloClient.appLanguage !== lang) ZaloClient.setAppLanguage(lang);
        }
    }

    function hideToTray(): void {
        mainWindow.recordGeometry();
        if (mainWindow.visibility === Window.Maximized || mainWindow.visibility === Window.FullScreen) {
            mainWindow.preHideVisibility = mainWindow.visibility;
        } else {
            mainWindow.preHideVisibility = Window.AutomaticVisibility;
        }
        mainWindow.hide();
    }

    function minimizeOrHideForCall(): void {
        if (ZaloClient.trayAvailable) {
            mainWindow.hideToTray();
        } else {
            mainWindow.recordGeometry();
            if (callOverlay) callOverlay.minimized = true;
            mainWindow.showMinimized();
        }
    }

    function toggleVisibility(): void {
        if (mainWindow.visible && mainWindow.visibility !== Window.Minimized) {
            mainWindow.hideToTray();
        } else {
            mainWindow.showAndActivate();
        }
    }

    onClosing: function(close: CloseEvent) {
        if (mainWindow.forceQuit) return;
        mainWindow.recordGeometry();
        if (mainWindow.inActiveCall) {
            close.accepted = false;
            mainWindow.minimizeOrHideForCall();
        } else if (ZaloClient.settings.closeToTray && ZaloClient.trayAvailable) {
            close.accepted = false;
            mainWindow.hideToTray();
        }
    }

    function showAndActivate(): void {
        if (mainWindow.preHideVisibility === Window.FullScreen) {
            mainWindow.showFullScreen();
        } else if (mainWindow.preHideVisibility === Window.Maximized) {
            mainWindow.showMaximized();
        } else if (mainWindow.visibility === Window.Minimized) {
            if (mainWindow.lastShownVisibility === Window.FullScreen)
                mainWindow.showFullScreen();
            else if (mainWindow.lastShownVisibility === Window.Maximized)
                mainWindow.showMaximized();
            else
                mainWindow.showNormal();
        } else {
            mainWindow.show();
        }
        mainWindow.preHideVisibility = Window.AutomaticVisibility;
        mainWindow.raise();
        mainWindow.requestActivate();
    }

    Loader {
        objectName: "startupSplashLoader"
        anchors.fill: parent
        z: 999
        active: ZaloClient.isRestoringSession && !ZaloClient.isLoggedIn && !ZaloClient.isOfflineMode
        sourceComponent: Rectangle {
            id: startupSplash
            color: ThemeManager.backgroundColor

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 16

                Image {
                    Layout.alignment: Qt.AlignHCenter
                    source: "qrc:/Zalos/assets/icons/zalos.svg"
                    sourceSize.width: Math.ceil(80 * Screen.devicePixelRatio)
                    sourceSize.height: Math.ceil(80 * Screen.devicePixelRatio)
                    width: 80
                    height: 80
                    smooth: true

                    SequentialAnimation on scale {
                        running: startupSplash.visible && mainWindow.visible && mainWindow.visibility !== Window.Minimized
                        loops: Animation.Infinite
                        PropertyAnimation { to: 1.05; duration: 800; easing.type: Easing.InOutQuad }
                        PropertyAnimation { to: 1.0; duration: 800; easing.type: Easing.InOutQuad }
                    }
                }

                ZText {
                    Layout.alignment: Qt.AlignHCenter
                    text: "Zalos"
                    font.pixelSize: Theme.fontDisplay
                    font.weight: Font.DemiBold
                    color: Theme.zaloBlue
                }

                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 8

                    Row {
                        spacing: 4
                        Repeater {
                            model: 3
                            Rectangle {
                                id: splashDot
                                required property int index
                                width: 6
                                height: 6
                                radius: 3
                                color: Theme.zaloBlue
                                SequentialAnimation on y {
                                    running: startupSplash.visible && mainWindow.visible && mainWindow.visibility !== Window.Minimized
                                    loops: Animation.Infinite
                                    PauseAnimation { duration: splashDot.index * 140 }
                                    PropertyAnimation { to: -5; duration: 280; easing.type: Easing.OutQuad }
                                    PropertyAnimation { to: 0; duration: 280; easing.type: Easing.InQuad }
                                    PauseAnimation { duration: (2 - splashDot.index) * 140 }
                                }
                            }
                        }
                    }

                    ZText {
                        text: ZaloClient.loginStatusMessage !== "" ? ZaloClient.loginStatusMessage
                                                                     : I18n.t("Đang kết nối tới máy chủ...", "Connecting to server...")
                        color: ThemeManager.secondaryTextColor
                    }
                }

                ZLinkText {
                    Layout.alignment: Qt.AlignHCenter
                    visible: ZaloClient.hasLoginError
                    text: I18n.t("Đăng nhập bằng tài khoản khác", "Sign in with another account")
                    font.pixelSize: Theme.fontBody
                    color: Theme.zaloBlue
                    onClicked: ZaloClient.logout()
                }
            }
        }
    }

    Loader {
        id: loginLoader
        active: !ZaloClient.isLoggedIn && !ZaloClient.isRestoringSession && !ZaloClient.isOfflineMode
        anchors.fill: parent
        source: active ? Qt.resolvedUrl("auth/LoginView.qml") : ""
        onLoaded: mainWindow.ensureLoginWindowHeight()
    }

    RowLayout {
        visible: ZaloClient.isLoggedIn || ZaloClient.isOfflineMode
        anchors.fill: parent
        spacing: 0

        NavigationRail {
            id: navigationRail
            objectName: "navigationRail"
            portraitWindow: mainWindow.height > mainWindow.width
            onShortcutsRequested: mainWindow.shortcutsHelpOpen = true
            onLogoutRequested: {
                clearMediaOnLogoutCheck.checked = false;
                logoutConfirmDialog.open();
            }
            visible: !mainWindow.isChatFocused
            Layout.preferredWidth: mainWindow.isCompactMode ? Theme.dp(52) : Theme.railWidth
            z: 10
            Layout.minimumWidth: mainWindow.isCompactMode ? Theme.dp(52) : Theme.railWidth
            Layout.maximumWidth: mainWindow.isCompactMode ? Theme.dp(52) : Theme.railWidth
            Layout.fillHeight: true
        }

        RowLayout {
            visible: ZaloClient.currentNavigationTab === "messages"
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Sidebar {
                id: sidebar
                visible: !mainWindow.isCompactMode || ZaloClient.currentConversationId === ""
                onFocusChatRequested: if (chatAreaLoader.item) (chatAreaLoader.item as ChatArea).focusComposer()
                Layout.preferredWidth: mainWindow.isCompactMode
                                       ? -1
                                       : Math.max(Theme.dp(260), Math.min(Theme.sidebarWidth, Math.round(mainWindow.width * 0.34)))
                Layout.fillWidth: mainWindow.isCompactMode
                Layout.minimumWidth: mainWindow.isCompactMode ? Theme.dp(200) : Theme.dp(260)
                Layout.maximumWidth: mainWindow.isCompactMode ? -1 : Theme.dp(390)
                Layout.fillHeight: true
            }

            Loader {
                active: !mainWindow.isCompactMode && ZaloClient.currentConversationId === ""
                visible: active
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: Theme.dp(260)
                source: active ? Qt.resolvedUrl("auth/WelcomeArea.qml") : ""
            }

            Loader {
                id: chatAreaLoader
                active: ZaloClient.currentConversationId !== ""
                visible: active
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: Theme.dp(260)
                source: active ? Qt.resolvedUrl("chat/ChatArea.qml") : ""
            }
            Connections {
                target: chatAreaLoader.item as ChatArea
                ignoreUnknownSignals: true
                function onFocusSidebarRequested(): void { sidebar.focusConversationList(); }
            }
        }

        Loader {
            active: ZaloClient.currentNavigationTab === "contacts"
            visible: active
            Layout.fillWidth: true
            Layout.fillHeight: true
            source: active ? Qt.resolvedUrl("sidebar/ContactsView.qml") : ""
        }

        Loader {
            active: ZaloClient.currentNavigationTab === "kiki"
            visible: active
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 0
            source: active ? Qt.resolvedUrl("modals/KikiView.qml") : ""
        }
    }

    readonly property bool shortcutsLive: (ZaloClient.isLoggedIn || ZaloClient.isOfflineMode)
                                       && !ZaloClient.appLock.locked
                                       && !mainWindow.anyModalOpen

    Shortcut {
        sequence: "Esc"
        enabled: mainWindow.anyModalOpen && !ZaloClient.appLock.locked && !ImageViewerState.open
        onActivated: mainWindow.closeTopModal()
    }

    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("privacy.antiPeeking")
        enabled: mainWindow.shortcutsLive
        onActivated: ZaloClient.settings.antiPeeking = !ZaloClient.settings.antiPeeking
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("chat.next")
        enabled: mainWindow.shortcutsLive
        onActivated: ZaloClient.selectAdjacentConversation(1)
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("chat.previous")
        enabled: mainWindow.shortcutsLive
        onActivated: ZaloClient.selectAdjacentConversation(-1)
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("chat.nextPane")
        enabled: mainWindow.shortcutsLive && chatAreaLoader.active
        onActivated: mainWindow.cyclePane()
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("chat.previousPane")
        enabled: mainWindow.shortcutsLive && chatAreaLoader.active
        onActivated: mainWindow.cyclePane()
    }
    Repeater {
        model: 5
        delegate: Item {
            id: pinnedShortcut
            required property int index
            Shortcut {
                sequences: ZaloClient.shortcuts.keySequences("chat.pinned" + (pinnedShortcut.index + 1))
                enabled: mainWindow.shortcutsLive
                onActivated: ZaloClient.openPinnedConversation(pinnedShortcut.index + 1)
            }
        }
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("composer.voice")
        enabled: mainWindow.shortcutsLive && ZaloClient.currentConversationId !== ""
        onActivated: {
            if (ZaloClient.voiceRecorder.recording) ZaloClient.voiceRecorder.stop();
            else ZaloClient.voiceRecorder.start();
        }
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("app.lock")
        enabled: ZaloClient.appLock.hasPasscode && !ZaloClient.appLock.locked
        onActivated: ZaloClient.appLock.lock()
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("app.hide")
        onActivated: {
            if (ZaloClient.trayAvailable) mainWindow.hideToTray();
            else mainWindow.showMinimized();
        }
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("app.screenshot")
        enabled: mainWindow.shortcutsLive
        onActivated: ZaloClient.requestScreenshot(false)
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("app.screenshotWindow")
        enabled: mainWindow.shortcutsLive
        onActivated: ZaloClient.screenshot.captureZalosWindow()
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("app.shortcuts")
        enabled: !ZaloClient.appLock.locked && (mainWindow.shortcutsLive || mainWindow.shortcutsHelpOpen)
        onActivated: mainWindow.shortcutsHelpOpen = !mainWindow.shortcutsHelpOpen
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("app.quit")
        onActivated: {
            mainWindow.forceQuit = true;
            Qt.quit();
        }
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("app.zoomIn")
        enabled: !mainWindow.wheelZoomSuppressed
        onActivated: mainWindow.applyZoomStep(1)
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("app.zoomOut")
        enabled: !mainWindow.wheelZoomSuppressed
        onActivated: mainWindow.applyZoomStep(-1)
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("app.zoomReset")
        enabled: !mainWindow.wheelZoomSuppressed
        onActivated: mainWindow.applyZoomStep(0)
    }

    Connections {
        target: ZaloClient
        function onNotice(message: string): void {
            noticeText.text = message;
            noticeBox.visible = true;
            noticeTimer.interval = 4000;
            noticeTimer.restart();
        }
        function onInterfaceZoomRequested(delta: int): void {
            mainWindow.applyZoomStep(delta);
        }
        function onFriendRequestArrived(uid: string, name: string, avatar: string, message: string): void {
            friendToast.senderName = name;
            friendToast.requestMessage = message;
            friendToast.visible = true;
            friendToastTimer.restart();
        }
    }

    Rectangle {
        id: friendToast
        objectName: "friendRequestToast"
        property string senderName: ""
        property string requestMessage: ""
        visible: false
        z: 2502
        anchors.right: mainWindow.contentItem.right
        anchors.rightMargin: Theme.dp(16)
        anchors.top: mainWindow.contentItem.top
        anchors.topMargin: Theme.dp(16)
        width: Math.min(mainWindow.contentItem.width - Theme.dp(32), Theme.dp(360))
        height: friendToastRow.implicitHeight + Theme.dp(18)
        radius: Theme.radiusMedium
        color: ThemeManager.surfaceColor
        border.color: Theme.zaloBlue
        border.width: 1

        RowLayout {
            id: friendToastRow
            anchors.fill: parent
            anchors.leftMargin: Theme.dp(12)
            anchors.rightMargin: Theme.dp(10)
            spacing: Theme.dp(10)

            ZIcon {
                name: "user_add"
                size: 20
                color: Theme.zaloBlueTonalText
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(2)
                ZText {
                    Layout.fillWidth: true
                    text: friendToast.senderName !== ""
                          ? I18n.t("%1 đã gửi lời mời kết bạn", "%1 sent you a friend request").arg(friendToast.senderName)
                          : I18n.t("Có lời mời kết bạn mới", "New friend request")
                    font.pixelSize: Theme.fontSmall
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                ZText {
                    visible: friendToast.requestMessage !== ""
                    Layout.fillWidth: true
                    text: friendToast.requestMessage
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                    elide: Text.ElideRight
                }
            }
            ZButton {
                objectName: "friendToastViewButton"
                variant: "tonal"
                text: I18n.t("Xem", "View")
                onClicked: {
                    friendToast.visible = false;
                    friendToastTimer.stop();
                    ZaloClient.openFriendRequests();
                }
            }
            ZIconButton {
                iconName: "close"
                width: Theme.dp(24)
                height: Theme.dp(24)
                iconSize: 14
                tooltip: I18n.t("Đóng", "Close")
                onClicked: {
                    friendToast.visible = false;
                    friendToastTimer.stop();
                }
            }
        }
        Timer {
            id: friendToastTimer
            interval: 6000
            onTriggered: friendToast.visible = false
        }
    }

    ZSurface {
        id: undoDeleteBar
        objectName: "undoDeleteBar"
        visible: ZaloClient.pendingDeleteConversation !== ""
        z: 2501
        anchors.horizontalCenter: mainWindow.contentItem.horizontalCenter
        anchors.bottom: mainWindow.contentItem.bottom
        anchors.bottomMargin: Theme.dp(24) + mainWindow.callBarInset + (noticeBox.visible ? noticeBox.height + Theme.dp(8) : 0)
        width: Math.min(mainWindow.contentItem.width - Theme.dp(32), undoRow.implicitWidth + Theme.dp(24))
        height: Theme.dp(44)
        radius: Theme.dp(8)

        RowLayout {
            id: undoRow
            anchors.fill: parent
            anchors.leftMargin: Theme.dp(16)
            anchors.rightMargin: Theme.dp(8)
            spacing: Theme.dp(12)
            ZText {
                Layout.fillWidth: true
                text: ZaloClient.pendingDeleteCount > 1
                      ? I18n.t("Đã xóa %1 hội thoại", "%1 conversations deleted").arg(ZaloClient.pendingDeleteCount)
                      : I18n.t("Đã xóa hội thoại", "Conversation deleted")
                elide: Text.ElideRight
            }
            ZButton {
                objectName: "undoDeleteButton"
                variant: "tonal"
                text: I18n.t("Hoàn tác", "Undo")
                onClicked: ZaloClient.undoDeleteConversation()
            }
        }
    }

    ZSurface {
        id: undoRecallBar
        objectName: "undoRecallBar"
        visible: ZaloClient.pendingRecallMessage !== ""
        property int secondsLeft: 3
        Timer {
            interval: 1000
            repeat: true
            running: undoRecallBar.visible && undoRecallBar.secondsLeft > 1
            onTriggered: undoRecallBar.secondsLeft = undoRecallBar.secondsLeft - 1
        }
        Connections {
            target: ZaloClient
            function onPendingRecallChanged(): void { undoRecallBar.secondsLeft = 3; }
        }
        z: 2501
        anchors.horizontalCenter: mainWindow.contentItem.horizontalCenter
        anchors.bottom: mainWindow.contentItem.bottom
        anchors.bottomMargin: Theme.dp(24) + mainWindow.callBarInset
                              + (undoDeleteBar.visible ? undoDeleteBar.height + Theme.dp(8) : 0)
                              + (noticeBox.visible ? noticeBox.height + Theme.dp(8) : 0)
        width: Math.min(mainWindow.contentItem.width - Theme.dp(32), undoRecallRow.implicitWidth + Theme.dp(24))
        height: Theme.dp(44)
        radius: Theme.dp(8)

        RowLayout {
            id: undoRecallRow
            anchors.fill: parent
            anchors.leftMargin: Theme.dp(16)
            anchors.rightMargin: Theme.dp(8)
            spacing: Theme.dp(12)
            ZText {
                Layout.fillWidth: true
                text: I18n.t("Tin nhắn sẽ được thu hồi sau %1 giây", "Message will be recalled in %1 s").arg(undoRecallBar.secondsLeft)
                elide: Text.ElideRight
            }
            ZButton {
                objectName: "undoRecallButton"
                variant: "tonal"
                text: I18n.t("Hoàn tác", "Undo")
                onClicked: ZaloClient.undoRecallMessage()
            }
        }
    }

    ZSurface {
        id: noticeBox
        objectName: "noticeBox"
        visible: false
        z: 2500
        anchors.horizontalCenter: mainWindow.contentItem.horizontalCenter
        anchors.bottom: mainWindow.contentItem.bottom
        anchors.bottomMargin: Theme.dp(24) + mainWindow.callBarInset
        width: Math.min(mainWindow.contentItem.width - Theme.dp(32), noticeText.implicitWidth + Theme.dp(32))
        height: noticeText.implicitHeight + Theme.dp(20)
        radius: Theme.dp(8)

        ZText {
            id: noticeText
            objectName: "noticeText"
            anchors.centerIn: parent
            width: Math.min(implicitWidth, noticeBox.width - Theme.dp(32))
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: Theme.fontSmall
        }
        Timer {
            id: noticeTimer
            interval: 4000
            onTriggered: noticeBox.visible = false
        }
    }

    component LazyOverlay: Loader {
        anchors.fill: parent
        z: 900
    }
    LazyOverlay { active: ZaloClient.ui.showSettingsModal; source: active ? Qt.resolvedUrl("settings/SettingsModal.qml") : "" }
    LazyOverlay { id: profileOverlay; z: 920; active: ZaloClient.ui.showUserProfileModal; source: active ? Qt.resolvedUrl("modals/UserProfileModal.qml") : "" }
    LazyOverlay { id: myDocsProfileOverlay; z: 920; active: ZaloClient.ui.showMyDocsProfileModal; source: active ? Qt.resolvedUrl("modals/MyDocsProfileModal.qml") : "" }
    LazyOverlay { active: ZaloClient.ui.showAddFriendModal; source: active ? Qt.resolvedUrl("modals/AddFriendModal.qml") : "" }
    LazyOverlay { active: ZaloClient.ui.showCreateGroupModal; source: active ? Qt.resolvedUrl("modals/CreateGroupModal.qml") : "" }
    LazyOverlay { z: 905; active: ZaloClient.ui.labelMembersId > 0; source: active ? Qt.resolvedUrl("modals/LabelMembersModal.qml") : "" }
    LazyOverlay { active: ZaloClient.ui.showForwardModal; source: active ? Qt.resolvedUrl("modals/ForwardMessageModal.qml") : "" }
    LazyOverlay { active: ZaloClient.ui.showCreatePollModal; source: active ? Qt.resolvedUrl("modals/CreatePollModal.qml") : "" }
    LazyOverlay { active: ZaloClient.ui.groupCallPickerId !== ""; source: active ? Qt.resolvedUrl("modals/GroupCallPickerModal.qml") : "" }
    LazyOverlay { id: pollOverlay; z: 905; active: ZaloClient.polls.dialogId > 0; source: active ? Qt.resolvedUrl("modals/PollVoteDialog.qml") : "" }
    LazyOverlay { active: ZaloClient.groupAdmin.manageOpen; source: active ? Qt.resolvedUrl("modals/GroupManageModal.qml") : "" }
    LazyOverlay { active: ZaloClient.groupAdmin.joinOpen; source: active ? Qt.resolvedUrl("modals/GroupJoinModal.qml") : "" }
    LazyOverlay { active: ZaloClient.labels.manageOpen; source: active ? Qt.resolvedUrl("modals/LabelManageModal.qml") : "" }
    LazyOverlay { active: ZaloClient.ui.showBusinessToolsModal; source: active ? Qt.resolvedUrl("modals/BusinessToolsModal.qml") : "" }
    LazyOverlay { active: ZaloClient.ui.showBankAccountsModal; source: active ? Qt.resolvedUrl("modals/BankAccountsModal.qml") : "" }
    LazyOverlay {
        id: shortcutsHelpLoader
        z: 930
        active: mainWindow.shortcutsHelpOpen
        source: active ? Qt.resolvedUrl("settings/ShortcutsDialog.qml") : ""
    }
    Connections {
        target: UiWindow
        function onShortcutsRequested(): void { mainWindow.shortcutsHelpOpen = true; }
    }
    Connections {
        target: shortcutsHelpLoader.item
        ignoreUnknownSignals: true
        function onCloseRequested(): void { mainWindow.shortcutsHelpOpen = false; }
    }

    Loader {
        id: appLinkPopupLoader
        active: false
        source: Qt.resolvedUrl("modals/AppLinkPopup.qml")
    }
    Connections {
        target: appLinkPopupLoader.item
        ignoreUnknownSignals: true
        function onClosed(): void { appLinkPopupLoader.active = false; }
    }
    Loader {
        id: hiddenPinPopupLoader
        active: false
        source: Qt.resolvedUrl("chat/HiddenPinPopup.qml")
    }
    Connections {
        target: hiddenPinPopupLoader.item
        ignoreUnknownSignals: true
        function onClosed(): void { hiddenPinPopupLoader.active = false; }
    }
    Connections {
        target: ZaloClient
        function onAppOnlyLinkRequested(url: string, title: string, thumb: string): void {
            appLinkPopupLoader.active = true;
            (appLinkPopupLoader.item as AppLinkPopup).show(url, title, thumb);
        }
        function onHiddenFlowRequested(flow: string, convId: string, convName: string, bypass: bool): void {
            hiddenPinPopupLoader.active = true;
            (hiddenPinPopupLoader.item as HiddenPinPopup).start(flow, convId, convName, bypass);
        }
    }

    LazyOverlay {
        z: 1500
        active: ImageViewerState.open
        source: active ? Qt.resolvedUrl("chat/ImageViewer.qml") : ""
        onActiveChanged: if (!active) ZaloClient.requestMemoryTrim()
    }

    LazyOverlay {
        z: 1550
        active: ZaloClient.screenshot.previewOpen
        source: active ? Qt.resolvedUrl("modals/ScreenshotPreviewModal.qml") : ""
        onActiveChanged: if (!active) ZaloClient.requestMemoryTrim()
    }

    LazyOverlay {
        id: callOverlayLoader
        z: 2000
        active: !!(ZaloClient.calls.phase !== "")
        source: active ? Qt.resolvedUrl("call/CallOverlay.qml") : ""
    }

    LazyOverlay {
        z: 950
        active: ZaloClient.showSyncPrompt && !ZaloClient.appLock.locked
        source: active ? Qt.resolvedUrl("modals/SyncPromptDialog.qml") : ""
    }

    Connections {
        target: ZaloClient.appLock
        function onLockedChanged(): void {
            if (!ZaloClient.appLock.locked) return;
            if (appLinkPopupLoader.item) (appLinkPopupLoader.item as AppLinkPopup).close();
            if (hiddenPinPopupLoader.item) (hiddenPinPopupLoader.item as HiddenPinPopup).close();
            ZaloClient.screenshot.closePreview();
        }
    }

    LazyOverlay {
        z: 3000
        active: ZaloClient.appLock.locked
        source: active ? Qt.resolvedUrl("auth/LockScreen.qml") : ""
    }

    ZConfirmDialog {
        id: logoutConfirmDialog
        objectName: "logoutConfirmDialog"
        maxWidth: 380
        danger: true
        title: I18n.t("Đăng xuất khỏi Zalos?", "Sign out of Zalos?")
        message: I18n.t("Zalos sẽ xóa lịch sử tin nhắn tạm trên máy. Bạn có thể giữ lại các ảnh, video và tệp đã tự lưu để không bị mất khi đăng nhập lại.",
                        "Zalos will clear temporary message history on this device. You can keep auto-saved photos, videos and files so nothing is lost when you sign back in.")
        okText: I18n.t("Đăng xuất", "Log out")
        ZCheckBox {
            id: clearMediaOnLogoutCheck
            objectName: "clearMediaOnLogoutCheck"
            Layout.fillWidth: true
            checked: false
            text: I18n.t("Xóa ảnh, video và tệp đã tự lưu trên máy", "Delete auto-saved photos, videos and files on this computer")
            onToggled: function(v: bool) { clearMediaOnLogoutCheck.checked = v; }
        }
        onAccepted: ZaloClient.logout(clearMediaOnLogoutCheck.checked)
    }

    Connections {
        target: ZaloClient.ui
        function onLogoutConfirmRequested(): void {
            ZaloClient.ui.closeSettings();
            clearMediaOnLogoutCheck.checked = false;
            logoutConfirmDialog.open();
        }
    }
}
