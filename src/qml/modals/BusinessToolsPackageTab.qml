pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Flickable {
    id: pkgTab
    ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
    clip: true
    contentWidth: width
    contentHeight: pkgCol.implicitHeight + 40
    boundsBehavior: Flickable.StopAtBounds

    readonly property bool pkgActive: ZaloClient.business.packageActive

    ColumnLayout {
        id: pkgCol
        width: pkgTab.contentItem.width - 40
        anchors.horizontalCenter: pkgTab.contentItem.horizontalCenter
        anchors.top: pkgTab.contentItem.top
        anchors.topMargin: 20
        spacing: 16

        Rectangle {
            Layout.fillWidth: true
            height: Math.max(Theme.dp(100), pkgCardLayout.implicitHeight + Theme.dp(36))
            radius: Theme.dp(12)
            color: ThemeManager.cardBackgroundColor
            gradient: pkgTab.pkgActive ? pkgActiveGradient : null

            Gradient {
                id: pkgActiveGradient
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: Theme.zaloBlue }
                GradientStop { position: 1.0; color: Theme.zaloBlueHover }
            }

            RowLayout {
                id: pkgCardLayout
                anchors.fill: parent
                anchors.margins: Theme.dp(18)
                spacing: Theme.dp(14)
                ZIconBadge {
                    size: Theme.dp(44)
                    color: pkgTab.pkgActive ? "#33FFFFFF" : Theme.zaloBlueLight
                    iconName: "biz_tools"
                    iconSize: 24
                    iconColor: pkgTab.pkgActive ? Theme.textOnColor : Theme.zaloBlueTonalText
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    ZTitle {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: ZaloClient.business.packageTitle
                        color: pkgTab.pkgActive ? Theme.textOnColor : ThemeManager.textColor
                    }
                    ZText {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: ZaloClient.business.packageSubtitle
                        font.pixelSize: Theme.fontSmall
                        color: pkgTab.pkgActive ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
                    }
                }
            }
        }

        ZText {
            text: I18n.t("Quyền lợi gói zBusiness:", "zBusiness Benefits:")
            font.weight: Font.DemiBold
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 10

            component BenefitRow: RowLayout {
                id: benefitRow
                property string label: ""
                spacing: 10
                Rectangle {
                    width: Theme.dp(20)
                    height: Theme.dp(20)
                    radius: width / 2
                    color: "transparent"
                    Rectangle {
                        anchors.fill: parent
                        radius: width / 2
                        color: Theme.onlineGreen
                        opacity: 0.16
                    }
                    ZIcon {
                        anchors.centerIn: parent
                        name: "check"
                        size: 12
                        color: Theme.onlineGreen
                    }
                }
                ZText {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: benefitRow.label
                    font.pixelSize: Theme.fontSmall
                }
            }

            BenefitRow { label: I18n.t("Huy hiệu zBusiness trên trang cá nhân và hội thoại", "zBusiness badge on profile and chat") }
            BenefitRow { label: I18n.t("Danh mục sản phẩm để giới thiệu và gửi nhanh cho khách hàng", "Product catalog to showcase and share with customers") }
            BenefitRow { label: I18n.t("Tin nhắn trả lời tự động", "Auto-reply messages") }
            BenefitRow { label: I18n.t("Tin nhắn nhanh", "Quick messages") }
        }
    }
}
