pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

Rectangle {
    id: root
    objectName: "loginViewRoot"
    color: ThemeManager.chatBackgroundColor

    property bool loginNoticeVisible: false

    Component.onCompleted: ZaloClient.clearLoginError()

    Timer {
        id: loginNoticeTimer
        interval: 3000
        repeat: false
        onTriggered: {
            root.loginNoticeVisible = false;
            ZaloClient.clearLoginError();
        }
    }

    Connections {
        target: ZaloClient
        function onHasLoginErrorChanged(): void {
            if (ZaloClient.hasLoginError) {
                root.loginNoticeVisible = true;
                loginNoticeTimer.restart();
            } else if (!ZaloClient.isLoggingIn) {
                root.loginNoticeVisible = false;
                loginNoticeTimer.stop();
            }
        }
        function onLoginStatusMessageChanged(): void {
            if (ZaloClient.hasLoginError && ZaloClient.loginStatusMessage !== "") {
                root.loginNoticeVisible = true;
                loginNoticeTimer.restart();
            }
        }
        function onIsLoggingInChanged(): void {
            if (ZaloClient.isLoggingIn) {
                root.loginNoticeVisible = true;
                loginNoticeTimer.stop();
            } else if (!ZaloClient.hasLoginError) {
                root.loginNoticeVisible = false;
            }
        }
    }

    readonly property int requiredContentHeight: Math.ceil(mainContainer.implicitHeight + 48)
    readonly property real qrSide: Math.min(Theme.dp(320), loginCard.width - Theme.dp(60))

    component LinkText: ZText {
        id: linkText
        signal activated()
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        font.pixelSize: Theme.fontSmall
        font.weight: Font.DemiBold
        font.underline: linkMouse.containsMouse
        color: Theme.zaloBlue

        MouseArea {
            id: linkMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: linkText.activated()
        }
    }

    ZScrollView {
        id: scroll
        anchors.fill: parent
        clip: true
        implicitWidth: root.width
        contentWidth: availableWidth
        T.ScrollBar.horizontal.policy: T.ScrollBar.AlwaysOff

        Item {
            id: scrollContent
            implicitWidth: root.width
            width: scroll.availableWidth
            implicitHeight: Math.max(root.height, mainContainer.implicitHeight + 48)
            height: implicitHeight

            ColumnLayout {
                id: mainContainer
                width: Math.max(0, Math.min(scrollContent.width - 32, 420))
                x: Math.floor((scrollContent.width - width) / 2)
                y: Math.max(24, Math.floor((scrollContent.height - implicitHeight) / 2))
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    RowLayout {
                        spacing: 10

                        Image {
                            objectName: "loginLogo"
                            source: "qrc:/Zalos/assets/icons/zalos.svg"
                            sourceSize.width: Math.ceil(36 * Screen.devicePixelRatio)
                            sourceSize.height: Math.ceil(36 * Screen.devicePixelRatio)
                            Layout.preferredWidth: 36
                            Layout.preferredHeight: 36
                            mipmap: true
                            Accessible.ignored: true
                        }

                        ZText {
                            text: "Zalos"
                            color: Theme.zaloBlue
                            font.weight: Font.DemiBold
                            font.pixelSize: Theme.fontDisplay
                        }
                    }

                    Item { Layout.fillWidth: true }

                    RowLayout {
                        spacing: 12

                        ZText {
                            text: "Tiếng Việt"
                            font.pixelSize: Theme.fontSmall
                            font.weight: (I18n.currentLanguage === "vi") ? Font.DemiBold : Font.Normal
                            color: I18n.currentLanguage === "vi" ? Theme.zaloBlue : ThemeManager.secondaryTextColor

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: { ZaloClient.setAppLanguage("vi"); I18n.setLanguage("vi"); }
                            }
                        }

                        ZText {
                            text: "English"
                            font.pixelSize: Theme.fontSmall
                            font.weight: (I18n.currentLanguage === "en") ? Font.DemiBold : Font.Normal
                            color: I18n.currentLanguage === "en" ? Theme.zaloBlue : ThemeManager.secondaryTextColor

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: { ZaloClient.setAppLanguage("en"); I18n.setLanguage("en"); }
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: cardContent.implicitHeight + 40
                    radius: 16
                    id: loginCard
                    color: ThemeManager.surfaceColor
                    border.color: ThemeManager.borderColor
                    border.width: 1

                    ColumnLayout {
                        id: cardContent
                        anchors.top: loginCard.top
                        anchors.left: loginCard.left
                        anchors.right: loginCard.right
                        anchors.margins: 20
                        spacing: 16

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            ColumnLayout {
                                id: qrColumn
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignTop
                                spacing: 12

                                ZText {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    horizontalAlignment: Text.AlignHCenter
                                    wrapMode: Text.WordWrap
                                    text: I18n.t("Đăng nhập qua mã QR", "Sign in with QR code")
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fontSubtitle
                                }

                                ColumnLayout {
                                    visible: ZaloClient.qrLoginStep === 0
                                    Layout.fillWidth: true
                                    spacing: 10

                                    Rectangle {
                                        Layout.alignment: Qt.AlignHCenter
                                        Layout.preferredWidth: root.qrSide + Theme.dp(20)
                                        id: qrCardFrame
                                        Layout.preferredHeight: qrCardColumn.implicitHeight + Theme.dp(20)
                                        radius: 12
                                        color: "#FFFFFF"
                                        border.color: ThemeManager.borderColor
                                        border.width: 1

                                        ColumnLayout {
                                            id: qrCardColumn
                                            anchors.top: qrCardFrame.top
                                            anchors.left: qrCardFrame.left
                                            anchors.right: qrCardFrame.right
                                            anchors.margins: Theme.dp(10)
                                            spacing: 6

                                            Item {
                                                Layout.alignment: Qt.AlignHCenter
                                                Layout.preferredWidth: root.qrSide
                                                Layout.preferredHeight: root.qrSide

                                                Image {
                                                    id: qrServerImage
                                                    anchors.fill: parent
                                                    visible: ZaloClient.qrImageUrl !== "" && status === Image.Ready
                                                    source: ZaloClient.qrImageUrl
                                                    fillMode: Image.PreserveAspectFit
                                                    asynchronous: true
                                                    sourceSize.width: 640
                                                    sourceSize.height: 640
                                                    smooth: true
                                                    antialiasing: true
                                                }

                                                Image {
                                                    id: qrImage
                                                    anchors.fill: parent
                                                    visible: !qrServerImage.visible
                                                    source: ZaloClient.qrRenderedUrl
                                                    smooth: false
                                                    fillMode: Image.PreserveAspectFit
                                                }

                                                Rectangle {
                                                    id: qrShimmer
                                                    objectName: "qrLoadingShimmer"
                                                    anchors.fill: parent
                                                    anchors.margins: 8
                                                    radius: 10
                                                    color: ThemeManager.inputFillColor
                                                    clip: true
                                                    visible: !qrServerImage.visible && ZaloClient.qrSize <= 0 && ZaloClient.qrSecondsRemaining > 0

                                                    Rectangle {
                                                        id: qrShimmerBand
                                                        width: qrShimmer.width * 0.55
                                                        height: qrShimmer.height
                                                        x: -width
                                                        gradient: Gradient {
                                                            orientation: Gradient.Horizontal
                                                            GradientStop { position: 0.0; color: "#00FFFFFF" }
                                                            GradientStop { position: 0.5; color: "#CCFFFFFF" }
                                                            GradientStop { position: 1.0; color: "#00FFFFFF" }
                                                        }

                                                        NumberAnimation on x {
                                                            from: -qrShimmerBand.width
                                                            to: qrShimmer.width
                                                            duration: 1400
                                                            loops: Animation.Infinite
                                                            running: qrShimmer.visible && root.visible && UiWindow.showing
                                                        }
                                                    }

                                                    ZText {
                                                        anchors.horizontalCenter: qrShimmer.horizontalCenter
                                                        anchors.bottom: qrShimmer.bottom
                                                        anchors.bottomMargin: 12
                                                        width: qrShimmer.width - 24
                                                        horizontalAlignment: Text.AlignHCenter
                                                        wrapMode: Text.WordWrap
                                                        text: I18n.t("Đang tải mã QR…", "Loading QR code…")
                                                        font.pixelSize: Theme.fontSmall
                                                        color: ThemeManager.secondaryTextColor
                                                    }
                                                }

                                                MouseArea {
                                                    id: qrHoverArea
                                                    anchors.fill: parent
                                                    hoverEnabled: true
                                                    acceptedButtons: Qt.NoButton
                                                    ZTip {
                                                        shown: qrHoverArea.containsMouse && ZaloClient.qrSecondsRemaining > 0
                                                        text: I18n.t("Mở Zalo trên điện thoại và quét mã này", "Open Zalo on your phone and scan this code")
                                                    }
                                                }

                                                Rectangle {
                                                    id: qrExpiredOverlay
                                                    anchors.fill: parent
                                                    visible: ZaloClient.qrSecondsRemaining <= 0
                                                    color: "#E5FFFFFF"
                                                    radius: 8

                                                    ColumnLayout {
                                                        anchors.centerIn: parent
                                                        width: qrExpiredOverlay.width - 24
                                                        spacing: 8

                                                        Text {
                                                            font.family: Theme.fontFamily
                                                            Layout.alignment: Qt.AlignHCenter
                                                            text: "⌛"
                                                            font.pixelSize: Theme.fontDisplay
                                                        }

                                                        ZText {
                                                            Layout.fillWidth: true
                                                            horizontalAlignment: Text.AlignHCenter
                                                            wrapMode: Text.WordWrap
                                                            text: I18n.t("Mã QR đã hết hạn", "QR code expired")
                                                            font.pixelSize: Theme.fontSmall
                                                            font.weight: Font.DemiBold
                                                            color: Theme.badgeRed
                                                        }

                                                        Rectangle {
                                                            Layout.alignment: Qt.AlignHCenter
                                                            Layout.preferredWidth: refreshLabel.implicitWidth + 28
                                                            Layout.preferredHeight: 30
                                                            radius: 6
                                                            color: refreshMouse.containsMouse ? Theme.zaloBlueHover : Theme.zaloBlue

                                                            ZText {
                                                                id: refreshLabel
                                                                anchors.centerIn: parent
                                                                text: I18n.t("Lấy mã mới", "Get new code")
                                                                color: Theme.textOnColor
                                                                font.pixelSize: Theme.fontCaption
                                                                font.weight: Font.DemiBold
                                                            }

                                                            MouseArea {
                                                                id: refreshMouse
                                                                anchors.fill: parent
                                                                hoverEnabled: true
                                                                cursorShape: Qt.PointingHandCursor
                                                                onClicked: ZaloClient.refreshQrCode()
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }

                                    ZText {
                                        Layout.fillWidth: true
                                        horizontalAlignment: Text.AlignHCenter
                                        wrapMode: Text.WordWrap
                                        text: ZaloClient.qrSecondsRemaining > 0
                                              ? I18n.t("Mã có hiệu lực trong ", "Code valid for ") + ZaloClient.qrSecondsRemaining + I18n.t(" giây", " s")
                                              : I18n.t("Mã đã hết hạn, vui lòng bấm \"Lấy mã mới\"", "The code has expired. Please click \"Get new code\"")
                                        font.pixelSize: Theme.fontCaption
                                        font.weight: (ZaloClient.qrSecondsRemaining <= 0) ? Font.DemiBold : Font.Normal
                                        color: ZaloClient.qrSecondsRemaining > 0 ? ThemeManager.secondaryTextColor : Theme.badgeRed
                                    }
                                }

                                ColumnLayout {
                                    visible: ZaloClient.qrLoginStep === 1
                                    Layout.fillWidth: true
                                    spacing: 12

                                    Rectangle {
                                        Layout.alignment: Qt.AlignHCenter
                                        Layout.preferredWidth: root.qrSide + Theme.dp(20)
                                        id: scannedCard
                                        Layout.preferredHeight: scannedColumn.implicitHeight + 36
                                        radius: 12
                                        color: ThemeManager.surfaceColor
                                        border.color: Theme.zaloBlue
                                        border.width: 1

                                        ColumnLayout {
                                            id: scannedColumn
                                            anchors.centerIn: parent
                                            width: scannedCard.width - 28
                                            spacing: 10

                                            ZAvatar {
                                                Layout.alignment: Qt.AlignHCenter
                                                size: 64
                                                avatarUrl: ZaloClient.scannedUserAvatar
                                                name: ZaloClient.scannedUserName
                                            }

                                            ZText {
                                                Layout.fillWidth: true
                                                visible: ZaloClient.scannedUserName !== ""
                                                horizontalAlignment: Text.AlignHCenter
                                                elide: Text.ElideRight
                                                text: ZaloClient.scannedUserName
                                                font.pixelSize: Theme.fontBodyLarge
                                                font.weight: Font.DemiBold
                                            }

                                            ZText {
                                                Layout.fillWidth: true
                                                horizontalAlignment: Text.AlignHCenter
                                                wrapMode: Text.WordWrap
                                                text: I18n.t("Xác nhận đăng nhập trên điện thoại của bạn", "Confirm the login on your phone")
                                                font.pixelSize: Theme.fontSmall
                                                color: ThemeManager.secondaryTextColor
                                            }
                                        }
                                    }

                                    LinkText {
                                        text: I18n.t("Quay lại", "Go back")
                                        onActivated: ZaloClient.cancelQrScan()
                                    }
                                }

                                ZButton {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 40
                                    variant: "tonal"
                                    text: I18n.t("Đăng nhập bằng phiên trình duyệt", "Sign in with browser session")
                                    onClicked: {
                                        ZaloClient.clearLoginError();
                                        ZaloClient.syncFromBrowserSession();
                                    }
                                }
                            }
                        }
                    }
                }

                ZText {
                    objectName: "loginVersion"
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 4
                    text: "Zalos v" + ZaloClient.appVersion
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                }
            }
        }
    }

    Rectangle {
        id: loginNoticeBar
        visible: root.loginNoticeVisible && (ZaloClient.isLoggingIn || ZaloClient.hasLoginError)
        anchors.bottom: root.bottom
        anchors.horizontalCenter: root.horizontalCenter
        anchors.bottomMargin: 20
        width: Math.min(root.width - 32, Math.max(260, statusRow.implicitWidth + 28))
        height: statusRow.implicitHeight + 16
        radius: 10
        z: 50
        color: ZaloClient.hasLoginError ? ThemeManager.errorBackgroundColor : Theme.zaloBlueLight
        border.color: ZaloClient.hasLoginError ? Theme.badgeRed : Theme.zaloBlue
        border.width: 1

        RowLayout {
            id: statusRow
            anchors.left: loginNoticeBar.left
            anchors.right: loginNoticeBar.right
            anchors.verticalCenter: loginNoticeBar.verticalCenter
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            spacing: 8

            Text {
                textFormat: Text.PlainText
                font.family: Theme.fontFamily
                Layout.alignment: Qt.AlignTop
                text: ZaloClient.hasLoginError ? "⚠️" : "🔄"
                font.pixelSize: Theme.fontBody
            }

            ZText {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: ZaloClient.loginStatusMessage !== ""
                      ? ZaloClient.loginStatusMessage
                      : I18n.t("Đang xác thực tài khoản...", "Verifying your account...")
                font.pixelSize: Theme.fontSmall
                font.weight: Font.DemiBold
                color: ZaloClient.hasLoginError ? Theme.badgeRed : Theme.zaloBlueTonalText
            }
        }
    }
}
