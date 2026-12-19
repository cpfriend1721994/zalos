pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

Flickable {
    id: profileFlick
    T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
    clip: true
    contentWidth: width
    contentHeight: profileCol.implicitHeight + 40
    boundsBehavior: Flickable.StopAtBounds

    ColumnLayout {
        id: profileCol
        width: profileFlick.contentItem.width - 40
        anchors.horizontalCenter: profileFlick.contentItem.horizontalCenter
        anchors.top: profileFlick.contentItem.top
        anchors.topMargin: 20
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            ZText {
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: I18n.t("Thông tin cửa hàng / doanh nghiệp", "Store / Business Information")
                font.weight: Font.DemiBold
            }
            ZButton {
                variant: "secondary"
                text: I18n.t("Làm mới", "Refresh")
                enabled: !ZaloClient.business.loading
                onClicked: ZaloClient.business.loadProfile()
            }
        }

        component InfoBox: Rectangle {
            id: infoBox
            property string label: ""
            property string value: ""
            property string linkUrl: ""
            Layout.fillWidth: true
            implicitHeight: infoInner.implicitHeight + 16
            radius: 8
            color: ThemeManager.cardBackgroundColor
            border.color: ThemeManager.borderColor
            ColumnLayout {
                id: infoInner
                anchors.fill: parent
                anchors.margins: 10
                spacing: 3
                ZText {
                    Layout.fillWidth: true
                    text: infoBox.label
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                }
                ZText {
                    Layout.fillWidth: true
                    text: infoBox.value !== "" ? infoBox.value : I18n.t("Chưa thiết lập", "Not set")
                    wrapMode: Text.Wrap
                    font.weight: infoBox.value !== "" ? Font.Medium : Font.Normal
                    color: infoBox.linkUrl !== "" && infoBox.value !== ""
                           ? Theme.linkColor
                           : (infoBox.value !== "" ? ThemeManager.textColor : ThemeManager.secondaryTextColor)
                    MouseArea {
                        anchors.fill: parent
                        enabled: infoBox.linkUrl !== "" && infoBox.value !== ""
                        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                        onClicked: ZaloClient.openExternalUrl(infoBox.linkUrl)
                    }
                }
            }
        }

        InfoBox {
            label: I18n.t("Ngành hàng kinh doanh", "Business Category")
            value: ZaloClient.business.profileView.categoryLabel
        }
        InfoBox {
            label: I18n.t("Địa chỉ kinh doanh", "Business Address")
            value: ZaloClient.business.profileView.addr
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            InfoBox {
                label: I18n.t("Email liên hệ", "Contact Email")
                value: ZaloClient.business.profileView.email
            }
            InfoBox {
                readonly property string webUrl: ZaloClient.business.profileView.website
                label: I18n.t("Website / Gian hàng", "Website / Store URL")
                value: webUrl
                linkUrl: webUrl
            }
        }
        InfoBox {
            label: I18n.t("Mô tả kinh doanh", "Business Description")
            value: ZaloClient.business.profileView.desc
        }
        InfoBox {
            readonly property string publicUrl: ZaloClient.business.profileView.publicCatalogUrl
            visible: publicUrl !== ""
            label: I18n.t("Đường dẫn danh mục công khai", "Public Catalog URL")
            value: publicUrl
            linkUrl: publicUrl
        }

        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Chỉnh sửa thông tin hồ sơ kinh doanh hiện chỉ thực hiện trên Zalo điện thoại/web (Zalo chưa cho phép cập nhật hồ sơ từ máy tính).",
                         "Editing business profile fields is only supported on Zalo mobile/web (Zalo doesn't allow updating it from a computer yet).")
            font.pixelSize: Theme.fontCaption
            color: ThemeManager.secondaryTextColor
        }
    }
}
