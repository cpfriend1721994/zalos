pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZModal {
    id: root
    cardWidth: Theme.dp(660)
    cardHeight: Theme.dp(620)
    title: I18n.t("Công cụ zBusiness", "zBusiness Tools")
    titleSize: Theme.fontSubtitle
    subtitle: ZaloClient.business.loading
              ? I18n.t("Đang đồng bộ dữ liệu zBusiness…", "Syncing zBusiness data…")
              : I18n.t("Hồ sơ kinh doanh, danh mục sản phẩm và tin nhắn tự động",
                       "Business profile, product catalog and auto reply")
    headerBadge: "biz_tools"
    headerBadgeSize: Theme.dp32
    headerHeight: Theme.dp(54)
    headerLeftMargin: Theme.dp16
    headerRightMargin: Theme.dp12
    contentMargins: 0
    contentSpacing: 0
    onCloseRequested: ZaloClient.ui.closeBusinessTools()

    property string pendingLimitTitle: ""
    property string pendingLimitMessage: ""

    function openLimitDialog(title: string, message: string): void {
        root.pendingLimitTitle = title;
        root.pendingLimitMessage = message;
        catalogLimitLazy.open();
    }

    LazyPopup {
        id: catalogLimitLazy
        destroyOnClose: true
        ZConfirmDialog {
            showCancel: false
            title: root.pendingLimitTitle
            okText: I18n.t("Đóng", "Close")
            ZText {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: root.pendingLimitMessage
            }
        }
    }
    Connections {
        target: ZaloClient.business
        function onLimitReached(title: string, message: string): void {
            root.openLimitDialog(title, message);
        }
    }
    ZFilePicker {
        id: productPhotoPicker
        title: I18n.t("Chọn ảnh sản phẩm", "Choose product photo")
        fileMode: ZFilePicker.OpenFile
        nameFilters: [I18n.t("Hình ảnh (*.png *.jpg *.jpeg *.gif)", "Images (*.png *.jpg *.jpeg *.gif)")]
        onAccepted: ZaloClient.business.addProductPhoto(TextUtils.urlText(selectedFile))
    }

    Rectangle {
        id: tabBarBottom
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(42)
        color: "transparent"

        Rectangle {
            antialiasing: true
            anchors.bottom: tabBarBottom.bottom
            width: tabBarBottom.width
            height: 1
            color: ThemeManager.borderColor
        }

        Flickable {
            id: tabFlick
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 8
            contentWidth: tabRowStrip.width
            contentHeight: height
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.HorizontalFlick
            interactive: contentWidth > width

            function revealItem(item: Item): void {
                if (contentWidth <= width) return;
                const left = item.x;
                const right = item.x + item.width;
                if (left < contentX) contentX = left;
                else if (right > contentX + width) contentX = Math.min(contentWidth - width, right - width);
            }

            WheelHandler {
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                onWheel: function(event: WheelEvent): void {
                    const limit = Math.max(0, tabFlick.contentWidth - tabFlick.width);
                    if (limit <= 0) return;
                    tabFlick.contentX = Math.max(0, Math.min(limit, tabFlick.contentX - event.angleDelta.x - event.angleDelta.y));
                }
            }

            Row {
                id: tabRowStrip
                height: tabFlick.height
                spacing: 12

                Repeater {
                    model: PageList { name: "business" }

                    ZTile {
                        id: tabBtn
                        required property string key
                        required property string label
                        required property string glyph
                        anchors.verticalCenter: tabRowStrip.verticalCenter
                        height: Theme.dp30
                        width: tabBtn.implicitWidth
                        radius: height / 2
                        selected: ZaloClient.business.tab === tabBtn.key
                        onSelectedChanged: if (tabBtn.selected) tabFlick.revealItem(tabBtn)
                        selectedColor: ThemeManager.accentTonalColor
                        textColor: ThemeManager.secondaryTextColor
                        selectedTextColor: ThemeManager.accentTonalTextColor
                        boldWhenSelected: true
                        leftInset: Theme.dp10
                        rightInset: Theme.dp10
                        itemSpacing: 6
                        iconName: tabBtn.glyph
                        iconSize: 14
                        text: tabBtn.label
                        fontPx: Theme.fontSmall
                        onClicked: ZaloClient.business.tab = tabBtn.key
                    }
                }
            }
        }
    }

    Loader {
        Layout.fillWidth: true
        Layout.fillHeight: true
        sourceComponent: ZaloClient.business.tab === "catalog" ? catalogTabComp
                       : ZaloClient.business.tab === "autoreply" ? autoReplyTabComp
                       : ZaloClient.business.tab === "package" ? packageTabComp
                       : profileTabComp
    }
    Component { id: profileTabComp; BusinessToolsProfileTab {} }
    Component {
        id: catalogTabComp
        BusinessToolsCatalogTab {
            onDeleteCatalogRequested: function(catId: string): void {
                Confirm.deleteCatalog(catId);
            }
            onDeleteProductRequested: function(catId: string, productId: string): void {
                Confirm.deleteProduct(catId, productId);
            }
            onDeleteProductsRequested: Confirm.deleteSelectedProducts()
            onPhotoPickRequested: productPhotoPicker.open()
        }
    }
    Component {
        id: autoReplyTabComp
        BusinessToolsAutoReplyTab {
            onDeleteRuleRequested: function(ruleId: real): void {
                Confirm.deleteAutoReply(ruleId);
            }
        }
    }
    Component { id: packageTabComp; BusinessToolsPackageTab {} }
}
