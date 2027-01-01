pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    objectName: "welcomeArea"
    color: ThemeManager.chatBackgroundColor

    property int currentSlide: 0
    readonly property int totalSlides: slides.count

    readonly property bool showChevrons: width >= 480
    readonly property int sideMargin: showChevrons ? 68 : 16

    component ChevronButton: ZIconButton {
        visible: root.showChevrons
        width: Theme.dp44
        height: Theme.dp44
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

    WelcomeSlides {
        id: slides
        index: root.currentSlide
    }

    Timer {
        interval: 6000
        running: root.visible && UiWindow.showing
        repeat: true
        onTriggered: root.currentSlide = slides.stepFrom(root.currentSlide, 1)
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
                    font.pixelSize: Theme.fontDisplay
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
                        label: slides.label
                        actionLabel: slides.actionLabel
                        keys: slides.keys
                        moreKeys: slides.moreKeys
                    }
                }
            }

            ZTitle {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: slides.title
                color: Theme.linkColor
            }

            ZText {
                Layout.fillWidth: true
                Layout.maximumWidth: 420
                Layout.alignment: Qt.AlignHCenter
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: slides.text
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
                spacing: Theme.dp8

                SlideButton { id: firstSlideButton; slot: 0 }
                SlideButton { slot: 1 }
                SlideButton { slot: 2 }
            }
        }
    }

    ChevronButton {
        anchors.left: root.left
        anchors.leftMargin: Theme.dp20
        anchors.verticalCenter: root.verticalCenter
        iconName: "chevron_left"
        tooltip: I18n.t("Trước", "Previous")
        onClicked: root.currentSlide = slides.stepFrom(root.currentSlide, -1)
    }

    ChevronButton {
        anchors.right: root.right
        anchors.rightMargin: Theme.dp20
        anchors.verticalCenter: root.verticalCenter
        iconName: "chevron_right"
        tooltip: I18n.t("Tiếp", "Next")
        onClicked: root.currentSlide = slides.stepFrom(root.currentSlide, 1)
    }
}
