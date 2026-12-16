pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Item {
    ZConfirmDialog {
        id: catalogLimitDialog
        property string message: ""
        maxWidth: Theme.dp(360)
        showCancel: false
        okText: I18n.t("Đóng", "Close")
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: catalogLimitDialog.message
        }
    }
    Connections {
        target: ZaloClient.business
        function onLimitReached(title: string, message: string): void {
            catalogLimitDialog.title = title;
            catalogLimitDialog.message = message;
            catalogLimitDialog.open();
        }
    }
    ZFilePicker {
        id: productPhotoPicker
        title: I18n.t("Chọn ảnh sản phẩm", "Choose product photo")
        fileMode: ZFilePicker.OpenFile
        nameFilters: [I18n.t("Hình ảnh (*.png *.jpg *.jpeg *.gif)", "Images (*.png *.jpg *.jpeg *.gif)")]
        onAccepted: ZaloClient.business.addProductPhoto(TextUtils.urlText(selectedFile))
    }
    ZConfirmDialog {
        id: deleteCatalogConfirm
        property string targetId: ""
        property string catId: ""
        property string productId: ""
        function confirmFor(targetValue: string): void {
            targetId = targetValue;
            open();
        }
        maxWidth: Theme.dp(360)
        danger: true
        title: I18n.t("Xóa danh mục này?", "Delete this catalog?")
        okText: I18n.t("Xóa", "Delete")
        onAccepted: ZaloClient.business.deleteCatalog(deleteCatalogConfirm.targetId)
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Danh mục và toàn bộ sản phẩm trong đó sẽ bị xóa. Thao tác này không hoàn tác được.", "The catalog and all its products will be deleted. This cannot be undone.")
        }
    }
    ZConfirmDialog {
        id: deleteProductConfirm
        property string targetId: ""
        property string catId: ""
        property string productId: ""
        function confirmFor(catIdValue: string, productIdValue: string): void {
            catId = catIdValue;
            productId = productIdValue;
            open();
        }
        maxWidth: Theme.dp(360)
        danger: true
        title: I18n.t("Xóa sản phẩm này?", "Delete this product?")
        okText: I18n.t("Xóa", "Delete")
        onAccepted: ZaloClient.business.deleteProduct(deleteProductConfirm.catId, deleteProductConfirm.productId)
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Sản phẩm sẽ bị xóa khỏi danh mục. Thao tác này không hoàn tác được.", "The product will be removed from the catalog. This cannot be undone.")
        }
    }
    ZConfirmDialog {
        id: deleteProductsConfirm
        maxWidth: Theme.dp(360)
        danger: true
        title: I18n.t("Xóa %1 sản phẩm?", "Delete %1 products?").arg(ZaloClient.business.selectedProductCount)
        okText: I18n.t("Xóa", "Delete")
        onAccepted: ZaloClient.business.deleteSelectedProducts()
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Các sản phẩm đã chọn sẽ bị xóa khỏi danh mục. Thao tác này không hoàn tác được.", "The selected products will be removed from the catalog. This cannot be undone.")
        }
    }
    ZConfirmDialog {
        id: deleteAutoReplyConfirm
        property string targetId: ""
        property string catId: ""
        property string productId: ""
        function confirmFor(targetValue: string): void {
            targetId = targetValue;
            open();
        }
        maxWidth: Theme.dp(360)
        danger: true
        title: I18n.t("Xóa tin trả lời tự động này?", "Delete this auto-reply?")
        okText: I18n.t("Xóa", "Delete")
        onAccepted: ZaloClient.business.deleteAutoReply(deleteAutoReplyConfirm.targetId)
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Quy tắc trả lời tự động sẽ bị xóa. Thao tác này không hoàn tác được.", "The auto-reply rule will be deleted. This cannot be undone.")
        }
    }
    id: root
    anchors.fill: parent

    function close(): void {
        ZaloClient.ui.closeBusinessTools();
    }

    ZModalScrim {
        onDismissed: root.close()
    }

    Rectangle {
        id: card
        width: Math.min(root.width - Theme.dp(32), Theme.dp(660))
        height: Math.min(root.height - Theme.dp(40), Theme.dp(620))
        anchors.centerIn: parent
        color: ThemeManager.surfaceColor
        radius: Theme.dp(12)
        border.color: ThemeManager.borderColor
        border.width: 1
        clip: true

        MouseArea { anchors.fill: parent }

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            Rectangle {
                id: tabBarTop
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(54)
                color: "transparent"

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: Theme.dp(16)
                    anchors.rightMargin: Theme.dp(12)
                    spacing: Theme.dp(10)

                    Rectangle {
                        width: Theme.dp(32)
                        height: Theme.dp(32)
                        radius: width / 2
                        color: ThemeManager.accentTonalColor
                        ZIcon {
                            anchors.centerIn: parent
                            name: "biz_tools"
                            size: 18
                            color: ThemeManager.accentTonalTextColor
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        ZText {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: I18n.t("Công cụ zBusiness", "zBusiness Tools")
                            font.pixelSize: Theme.fontSubtitle
                            font.weight: Font.DemiBold
                        }
                        ZText {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: ZaloClient.business.loading
                                  ? I18n.t("Đang đồng bộ dữ liệu zBusiness…", "Syncing zBusiness data…")
                                  : I18n.t("Hồ sơ kinh doanh, danh mục sản phẩm và tin nhắn tự động",
                                           "Business profile, product catalog and auto reply")
                            font.pixelSize: Theme.fontCaption
                            color: ThemeManager.secondaryTextColor
                        }
                    }

                    ZIconButton {
                        width: Theme.dp(28)
                        height: Theme.dp(28)
                        iconName: "close"
                        iconSize: 16
                        iconColor: ThemeManager.secondaryTextColor
                        tooltip: I18n.t("Đóng", "Close")
                        onClicked: root.close()
                    }
                }

                Rectangle {
                    anchors.bottom: tabBarTop.bottom
                    width: tabBarTop.width
                    height: 1
                    color: ThemeManager.borderColor
                }
            }

            Rectangle {
                id: tabBarBottom
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(42)
                color: "transparent"

                Rectangle {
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

                        ListModel {
                            id: tabsModel
                            ListElement { tabKey: "profile"; tabVi: "Hồ sơ kinh doanh"; tabEn: "Profile"; tabIcon: "biz_tools" }
                            ListElement { tabKey: "catalog"; tabVi: "Danh mục sản phẩm"; tabEn: "Catalog"; tabIcon: "catalog" }
                            ListElement { tabKey: "autoreply"; tabVi: "Trả lời tự động"; tabEn: "Auto Reply"; tabIcon: "autoreply" }
                            ListElement { tabKey: "package"; tabVi: "Gói zBusiness"; tabEn: "Package"; tabIcon: "briefcase" }
                        }
                        Repeater {
                            model: tabsModel

                            Rectangle {
                                id: tabBtn
                                required property string tabKey
                                required property string tabVi
                                required property string tabEn
                                required property string tabIcon
                                readonly property bool selected: ZaloClient.business.tab === tabBtn.tabKey

                                anchors.verticalCenter: tabRowStrip.verticalCenter
                                height: Theme.dp(30)
                                width: tabInner.implicitWidth + Theme.dp(20)
                                radius: height / 2
                                onSelectedChanged: if (tabBtn.selected) tabFlick.revealItem(tabBtn)
                                color: tabBtn.selected
                                       ? ThemeManager.accentTonalColor
                                       : (tabBtnMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor)

                                RowLayout {
                                    id: tabInner
                                    anchors.centerIn: parent
                                    spacing: 6
                                    ZIcon {
                                        name: tabBtn.tabIcon
                                        size: 14
                                        color: tabBtn.selected ? ThemeManager.accentTonalTextColor : ThemeManager.secondaryTextColor
                                    }
                                    ZText {
                                        text: I18n.t(tabBtn.tabVi, tabBtn.tabEn)
                                        font.pixelSize: Theme.fontSmall
                                        font.weight: tabBtn.selected ? Font.DemiBold : Font.Normal
                                        color: tabBtn.selected ? ThemeManager.accentTonalTextColor
                                                               : ThemeManager.secondaryTextColor
                                    }
                                }

                                MouseArea {
                                    id: tabBtnMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: ZaloClient.business.tab = tabBtn.tabKey
                                }
                            }
                        }
                    }
                }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: ZaloClient.business.tab === "catalog" ? 1
                              : ZaloClient.business.tab === "autoreply" ? 2
                              : ZaloClient.business.tab === "package" ? 3 : 0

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
                                    text: infoBox.value.length > 0 ? infoBox.value : I18n.t("Chưa thiết lập", "Not set")
                                    wrapMode: Text.Wrap
                                    font.weight: infoBox.value.length > 0 ? Font.Medium : Font.Normal
                                    color: infoBox.linkUrl.length > 0 && infoBox.value.length > 0
                                           ? Theme.linkColor
                                           : (infoBox.value.length > 0 ? ThemeManager.textColor : ThemeManager.secondaryTextColor)
                                    MouseArea {
                                        anchors.fill: parent
                                        enabled: infoBox.linkUrl.length > 0 && infoBox.value.length > 0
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

                Item {
                    id: catalogTab
                    property string editingProductId: ""
                    property real editingCreateTime: 0
                    property bool catalogFormOpen: false
                    property bool productFormOpen: false

                    function startCreateProduct(): void {
                        if (!ZaloClient.business.checkCanCreateProduct(ZaloClient.business.selectedCatalogId)) return;
                        ZaloClient.business.beginProductForm("");
                        catalogTab.editingProductId = "";
                        catalogTab.editingCreateTime = 0;
                        prodName.text = "";
                        prodPrice.text = "";
                        prodDesc.text = "";
                        catalogTab.productFormOpen = true;
                    }

                    function startEditProduct(p: BusinessProductView): void {
                        ZaloClient.business.beginProductForm(p.productId);
                        catalogTab.editingProductId = p.productId;
                        catalogTab.editingCreateTime = p.createTime;
                        prodName.text = p.name;
                        prodPrice.text = p.price;
                        prodDesc.text = p.description;
                        catalogTab.productFormOpen = true;
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            ZText {
                                Layout.fillWidth: true
                                text: I18n.t("Danh mục & Sản phẩm", "Catalogs & Products")
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }
                            ZButton {
                                variant: "secondary"
                                text: I18n.t("Làm mới", "Refresh")
                                enabled: !ZaloClient.business.loading
                                onClicked: ZaloClient.business.loadCatalogs()
                            }
                            ZButton {
                                variant: "secondary"
                                visible: ZaloClient.business.limitTotalCatalogs > 1
                                text: "+ " + I18n.t("Danh mục", "Catalog")
                                enabled: !ZaloClient.business.catalogUnavailable
                                onClicked: {
                                    catalogNameField.text = "";
                                    if (catalogTab.catalogFormOpen) {
                                        catalogTab.catalogFormOpen = false;
                                    } else if (ZaloClient.business.checkCanCreateCatalog()) {
                                        catalogTab.catalogFormOpen = true;
                                    }
                                }
                            }
                            ZButton {
                                text: "+ " + I18n.t("Sản phẩm", "Product")
                                enabled: ZaloClient.business.selectedCatalogId !== ""
                                onClicked: {
                                    if (catalogTab.productFormOpen && catalogTab.editingProductId === "") {
                                        catalogTab.productFormOpen = false;
                                    } else {
                                        catalogTab.startCreateProduct();
                                    }
                                }
                            }
                        }

                        Flickable {
                            id: catFlick
                            visible: ZaloClient.business.catalogCount > 0
                            Layout.fillWidth: true
                            Layout.preferredHeight: catStrip.implicitHeight + Theme.dp(4)
                            contentWidth: catStrip.implicitWidth
                            contentHeight: height
                            clip: true
                            boundsBehavior: Flickable.StopAtBounds
                            flickableDirection: Flickable.HorizontalFlick

                            Row {
                                id: catStrip
                                y: Theme.dp(2)
                                spacing: Theme.dp(6)
                                Repeater {
                                    model: ZaloClient.business.catalogs
                                    Rectangle {
                                        id: catChip
                                        required property BusinessCatalogView modelData
                                        readonly property string cid: catChip.modelData.catalogId
                                        readonly property string cname: catChip.modelData.name
                                        readonly property bool active: cid === ZaloClient.business.selectedCatalogId
                                        readonly property bool isDefault: catChip.modelData.isDefault
                                        readonly property bool shareable: catChip.modelData.path !== ""
                                        height: Math.max(Theme.dp(28), catChipRow.implicitHeight + Theme.dp(10))
                                        width: catChipRow.implicitWidth + Theme.dp(20)
                                        radius: height / 2
                                        color: active ? ThemeManager.accentTonalColor : ThemeManager.cardBackgroundColor
                                        border.color: active ? Theme.zaloBlue : ThemeManager.borderColor
                                        RowLayout {
                                            id: catChipRow
                                            anchors.centerIn: catChip
                                            spacing: Theme.dp(6)
                                            ZText {
                                                text: catChip.cname
                                                font.pixelSize: Theme.fontSmall
                                                font.weight: catChip.active ? Font.DemiBold : Font.Normal
                                                color: catChip.active ? ThemeManager.accentTonalTextColor : ThemeManager.textColor
                                            }
                                            Rectangle {
                                                id: catShareButton
                                                visible: catChip.shareable
                                                width: Theme.dp(14)
                                                height: Theme.dp(14)
                                                radius: catShareButton.width / 2
                                                color: catShareMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                                                ZIcon {
                                                    anchors.centerIn: catShareButton
                                                    name: "link"
                                                    size: 10
                                                    color: catShareMouse.containsMouse ? Theme.zaloBlue : ThemeManager.secondaryTextColor
                                                }
                                                MouseArea {
                                                    id: catShareMouse
                                                    anchors.fill: catShareButton
                                                    hoverEnabled: true
                                                    cursorShape: Qt.PointingHandCursor
                                                    onClicked: ZaloClient.business.copyCatalogLink(catChip.cid)
                                                }
                                                ZLazyTip {
                                                    host: catShareMouse
                                                    shown: catShareMouse.containsMouse
                                                    openDelay: 400
                                                    text: I18n.t("Chia sẻ danh mục: sao chép liên kết", "Share catalog: copy link")
                                                }
                                            }
                                            Rectangle {
                                                visible: !catChip.isDefault
                                                width: Theme.dp(14)
                                                height: Theme.dp(14)
                                                radius: width / 2
                                                color: catDelMouse.containsMouse ? Theme.badgeRed : ThemeManager.hoverClearColor
                                                ZIcon {
                                                    anchors.centerIn: parent
                                                    name: "close"
                                                    size: 9
                                                    color: catDelMouse.containsMouse ? Theme.textOnColor : ThemeManager.secondaryTextColor
                                                }
                                                MouseArea {
                                                    id: catDelMouse
                                                    anchors.fill: parent
                                                    hoverEnabled: true
                                                    cursorShape: Qt.PointingHandCursor
                                                    onClicked: {
                                                        if (ZaloClient.business.checkCanDeleteCatalog()) deleteCatalogConfirm.confirmFor(catChip.cid);
                                                    }
                                                }
                                            }
                                        }
                                        MouseArea {
                                            z: -1
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: ZaloClient.business.selectCatalog(catChip.cid)
                                        }
                                    }
                                }
                            }
                        }

                        Rectangle {
                            visible: catalogTab.catalogFormOpen
                            Layout.fillWidth: true
                            height: catFormRow.implicitHeight + 16
                            radius: 8
                            color: ThemeManager.cardBackgroundColor
                            border.color: ThemeManager.borderColor
                            RowLayout {
                                id: catFormRow
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 8
                                ZTextField {
                                    id: catalogNameField
                                    Layout.fillWidth: true
                                    maximumLength: ZaloClient.business.limitCatalogName
                                    placeholderText: I18n.t("Tên danh mục mới...", "New catalog name...")
                                }
                                ZButton {
                                    text: I18n.t("Tạo", "Create")
                                    enabled: !TextUtils.isBlank(catalogNameField.text)
                                    onClicked: {
                                        ZaloClient.business.createCatalog(catalogNameField.text);
                                        catalogNameField.text = "";
                                        catalogTab.catalogFormOpen = false;
                                    }
                                }
                            }
                        }

                        Rectangle {
                            visible: catalogTab.productFormOpen
                            Layout.fillWidth: true
                            height: formCol.implicitHeight + 20
                            radius: 8
                            color: ThemeManager.cardBackgroundColor
                            border.color: ThemeManager.borderColor

                            ColumnLayout {
                                id: formCol
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 8

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    ZTextField {
                                        id: prodName
                                        Layout.fillWidth: true
                                        maximumLength: ZaloClient.business.limitProductName
                                        placeholderText: I18n.t("Tên sản phẩm *", "Product Name *")
                                    }
                                    ZTextField {
                                        id: prodPrice
                                        Layout.preferredWidth: Theme.dp(150)
                                        maximumLength: ZaloClient.business.priceMaxLength
                                        placeholderText: I18n.t("Giá (VNĐ) *", "Price (VND) *")
                                    }
                                }
                                ZTextField {
                                    id: prodDesc
                                    Layout.fillWidth: true
                                    maximumLength: ZaloClient.business.limitDescription
                                    placeholderText: I18n.t("Mô tả sản phẩm, khuyến mãi...", "Description, discount...")
                                }
                                ZText {
                                    Layout.fillWidth: true
                                    text: I18n.t("Ảnh sản phẩm (%1/%2)", "Product photo (%1/%2)")
                                          .arg(ZaloClient.business.productFormPhotoCount)
                                          .arg(ZaloClient.business.limitPhotosPerProduct)
                                    font.pixelSize: Theme.fontSmall
                                    color: ThemeManager.secondaryTextColor
                                }
                                Flow {
                                    Layout.fillWidth: true
                                    spacing: Theme.dp(8)
                                    Repeater {
                                        model: ZaloClient.business.productFormPhotos
                                        Rectangle {
                                            id: photoThumb
                                            required property string modelData
                                            required property int index
                                            width: Theme.dp(64)
                                            height: Theme.dp(64)
                                            radius: Theme.dp(6)
                                            color: ThemeManager.surfaceColor
                                            border.color: ThemeManager.borderColor
                                            ZRoundedImage {
                                                anchors.fill: photoThumb
                                                radius: Theme.dp(6)
                                                source: photoThumb.modelData
                                            }
                                            Rectangle {
                                                id: photoRemoveButton
                                                anchors.top: photoThumb.top
                                                anchors.right: photoThumb.right
                                                anchors.margins: Theme.dp(3)
                                                width: Theme.dp(18)
                                                height: Theme.dp(18)
                                                radius: photoRemoveButton.width / 2
                                                color: photoRemoveMouse.containsMouse ? Theme.badgeRed : ThemeManager.surfaceColor
                                                border.color: ThemeManager.borderColor
                                                ZIcon {
                                                    anchors.centerIn: photoRemoveButton
                                                    name: "close"
                                                    size: 10
                                                    color: photoRemoveMouse.containsMouse ? Theme.textOnColor : ThemeManager.secondaryTextColor
                                                }
                                                MouseArea {
                                                    id: photoRemoveMouse
                                                    anchors.fill: photoRemoveButton
                                                    hoverEnabled: true
                                                    cursorShape: Qt.PointingHandCursor
                                                    enabled: !ZaloClient.business.savingProduct
                                                    onClicked: ZaloClient.business.removeProductPhoto(photoThumb.index)
                                                }
                                            }
                                        }
                                    }
                                    Rectangle {
                                        id: addPhotoTile
                                        visible: ZaloClient.business.canAddProductPhoto
                                        width: Theme.dp(64)
                                        height: Theme.dp(64)
                                        radius: Theme.dp(6)
                                        color: addPhotoMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.surfaceColor
                                        border.color: ThemeManager.borderColor
                                        ZIcon {
                                            anchors.centerIn: addPhotoTile
                                            name: "image"
                                            size: 22
                                            color: Theme.zaloBlue
                                        }
                                        MouseArea {
                                            id: addPhotoMouse
                                            anchors.fill: addPhotoTile
                                            hoverEnabled: true
                                            cursorShape: Qt.PointingHandCursor
                                            enabled: !ZaloClient.business.savingProduct
                                            onClicked: productPhotoPicker.open()
                                        }
                                        ZLazyTip {
                                            host: addPhotoMouse
                                            shown: addPhotoMouse.containsMouse
                                            openDelay: 400
                                            text: I18n.t("Thêm ảnh sản phẩm", "Add product photo")
                                        }
                                    }
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    Item { Layout.fillWidth: true }
                                    ZButton {
                                        variant: "secondary"
                                        text: I18n.t("Đóng", "Close")
                                        onClicked: catalogTab.productFormOpen = false
                                    }
                                    ZButton {
                                        text: catalogTab.editingProductId !== ""
                                              ? I18n.t("Cập nhật", "Update")
                                              : I18n.t("Lưu sản phẩm", "Save Product")
                                        enabled: !TextUtils.isBlank(prodName.text) && !TextUtils.isBlank(prodPrice.text)
                                                 && !ZaloClient.business.savingProduct
                                        onClicked: {
                                            let started = false;
                                            if (catalogTab.editingProductId !== "") {
                                                started = ZaloClient.business.updateProduct(
                                                    ZaloClient.business.selectedCatalogId,
                                                    catalogTab.editingProductId,
                                                    prodName.text,
                                                    prodPrice.text,
                                                    prodDesc.text,
                                                    catalogTab.editingCreateTime);
                                            } else {
                                                started = ZaloClient.business.createProduct(
                                                    ZaloClient.business.selectedCatalogId,
                                                    prodName.text,
                                                    prodPrice.text,
                                                    prodDesc.text);
                                            }
                                            if (started) catalogTab.productFormOpen = false;
                                        }
                                    }
                                }
                            }
                        }

                        Rectangle {
                            visible: ZaloClient.business.selectedProductCount > 0
                            Layout.fillWidth: true
                            height: selectionRow.implicitHeight + Theme.dp(12)
                            radius: Theme.dp(8)
                            color: ThemeManager.accentTonalColor
                            RowLayout {
                                id: selectionRow
                                anchors.fill: parent
                                anchors.leftMargin: Theme.dp(12)
                                anchors.rightMargin: Theme.dp(6)
                                spacing: Theme.dp(8)
                                ZText {
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                    text: I18n.t("Đã chọn %1 sản phẩm", "%1 products selected").arg(ZaloClient.business.selectedProductCount)
                                    font.weight: Font.DemiBold
                                    color: ThemeManager.accentTonalTextColor
                                }
                                ZButton {
                                    variant: "secondary"
                                    text: I18n.t("Bỏ chọn", "Clear")
                                    onClicked: ZaloClient.business.clearProductSelection()
                                }
                                ZButton {
                                    variant: "danger"
                                    text: I18n.t("Xóa %1 sản phẩm", "Delete %1 products").arg(ZaloClient.business.selectedProductCount)
                                    onClicked: deleteProductsConfirm.open()
                                }
                            }
                        }

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            ListView {
                                id: prodList
                                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                                anchors.fill: parent
                                clip: true
                                spacing: 8
                                model: ZaloClient.business.products

                                delegate: Rectangle {
                                    id: prodRow
                                    required property BusinessProductView modelData
                                    readonly property string pImg: prodRow.modelData.image
                                    readonly property string pName: prodRow.modelData.name
                                    readonly property string pDesc: prodRow.modelData.description
                                    readonly property string pPriceLabel: prodRow.modelData.priceLabel
                                    readonly property string pCatId: prodRow.modelData.catalogId
                                    readonly property string pId: prodRow.modelData.productId
                                    readonly property bool pSelected: prodRow.modelData.selected
                                    width: prodList.width
                                    height: Theme.dp(74)
                                    radius: Theme.dp(8)
                                    color: ThemeManager.surfaceColor
                                    border.color: prodRow.pSelected ? Theme.zaloBlue : ThemeManager.borderColor

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: Theme.dp(10)
                                        spacing: Theme.dp(10)

                                        ZCheckBox {
                                            checked: prodRow.pSelected
                                            onToggled: function(value: bool): void {
                                                ZaloClient.business.setProductSelected(prodRow.pId, value);
                                            }
                                        }

                                        Rectangle {
                                            width: Theme.dp(52)
                                            height: Theme.dp(52)
                                            radius: Theme.dp(6)
                                            color: ThemeManager.cardBackgroundColor
                                            clip: true
                                            ZRoundedImage {
                                                visible: prodRow.pImg !== ""
                                                anchors.fill: parent
                                                radius: Theme.dp(6)
                                                source: prodRow.pImg
                                            }
                                            ZIcon {
                                                visible: prodRow.pImg === ""
                                                anchors.centerIn: parent
                                                name: "catalog"
                                                size: 22
                                                color: Theme.zaloBlue
                                            }
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 2
                                            ZText {
                                                Layout.fillWidth: true
                                                text: prodRow.pName
                                                font.weight: Font.DemiBold
                                                elide: Text.ElideRight
                                            }
                                            Text {
                                                id: prodDescText
                                                Layout.fillWidth: true
                                                text: ZaloClient.linkifyText(prodRow.pDesc)
                                                textFormat: Text.StyledText
                                                linkColor: Theme.linkColor
                                                onLinkActivated: function(link: string): void { ZaloClient.openLink(link); }
                                                HoverHandler { cursorShape: prodDescText.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor }
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontCaption
                                                color: ThemeManager.secondaryTextColor
                                                elide: Text.ElideRight
                                            }
                                            ZText {
                                                Layout.fillWidth: true
                                                text: prodRow.pPriceLabel
                                                font.pixelSize: Theme.fontSmall
                                                font.weight: Font.DemiBold
                                                color: Theme.zaloBlue
                                                elide: Text.ElideRight
                                            }
                                        }

                                        ZButton {
                                            text: I18n.t("Gửi vào chat", "Send")
                                            onClicked: ZaloClient.sendProductToCurrentChat(
                                                prodRow.pName,
                                                prodRow.pPriceLabel,
                                                prodRow.pDesc,
                                                prodRow.pImg)
                                        }
                                        ZButton {
                                            variant: "secondary"
                                            text: I18n.t("Sửa", "Edit")
                                            onClicked: catalogTab.startEditProduct(prodRow.modelData)
                                        }
                                        ZButton {
                                            variant: "danger"
                                            text: I18n.t("Xóa", "Delete")
                                            onClicked: deleteProductConfirm.confirmFor(prodRow.pCatId, prodRow.pId)
                                        }
                                    }
                                }
                            }

                            ZEmptyState {
                                anchors.centerIn: parent
                                width: Math.min(catalogTab.width - 40, 380)
                                visible: ZaloClient.business.productCount === 0
                                busy: ZaloClient.business.loading
                                iconName: "catalog"
                                title: ZaloClient.business.loading
                                       ? I18n.t("Đang tải sản phẩm…", "Loading products…")
                                       : ZaloClient.business.catalogUnavailable
                                       ? I18n.t("Tài khoản của bạn chưa dùng được Danh mục sản phẩm",
                                                "Product catalog isn't available for your account")
                                       : (ZaloClient.business.catalogCount === 0
                                          ? I18n.t("Chưa có danh mục sản phẩm", "No product catalogs yet")
                                          : I18n.t("Chưa có sản phẩm nào trong danh mục này", "No products in this catalog"))
                                subtitle: ZaloClient.business.loading ? ""
                                          : ZaloClient.business.catalogUnavailable
                                          ? I18n.t("Zalo chưa mở tính năng này cho tài khoản. Hãy thử lại sau.",
                                                   "Zalo hasn't enabled this feature for your account yet. Please try again later.")
                                          : (ZaloClient.business.catalogCount === 0
                                             ? I18n.t("Bấm \"+ Danh mục\" phía trên để tạo danh mục đầu tiên.",
                                                      "Click \"+ Catalog\" above to create your first catalog.")
                                             : I18n.t("Bấm \"+ Sản phẩm\" phía trên để thêm sản phẩm và đồng bộ lên Zalo.",
                                                      "Click \"+ Product\" above to add products synced to Zalo."))
                            }
                        }
                    }
                }

                Item {
                    id: autoReplyTab
                    property real editingId: 0
                    property int editingScope: 0
                    property bool editingScopeEditable: true
                    property string editingScopeLabel: ""
                    property bool formOpen: false
                    readonly property bool customRange: ruleRangeCombo.currentIndex === 1
                    readonly property int startMinute: ruleStartCombo.currentIndex * ZaloClient.business.autoReplyTimeStep
                    readonly property int endMinute: ruleEndCombo.currentIndex * ZaloClient.business.autoReplyTimeStep
                    readonly property bool rangeValid: !autoReplyTab.customRange || autoReplyTab.startMinute !== autoReplyTab.endMinute

                    function startCreate(): void {
                        autoReplyTab.editingId = 0;
                        autoReplyTab.editingScope = 0;
                        autoReplyTab.editingScopeEditable = true;
                        autoReplyTab.editingScopeLabel = "";
                        ruleSwitch.checked = true;
                        ruleContent.text = "";
                        ruleScopeCombo.currentIndex = 0;
                        ruleRangeCombo.currentIndex = 0;
                        ruleStartCombo.currentIndex = 0;
                        ruleEndCombo.currentIndex = 0;
                        autoReplyTab.formOpen = true;
                    }

                    function startEdit(r: BusinessAutoReplyView): void {
                        autoReplyTab.editingId = r.ruleId;
                        autoReplyTab.editingScope = r.scope;
                        autoReplyTab.editingScopeEditable = r.scopeEditable;
                        autoReplyTab.editingScopeLabel = r.scopeLabel;
                        ruleSwitch.checked = r.enable;
                        ruleContent.text = r.content;
                        ruleScopeCombo.currentIndex = r.scopeIndex;
                        ruleRangeCombo.currentIndex = r.allDay ? 0 : 1;
                        ruleStartCombo.currentIndex = Math.floor(r.startMinute / ZaloClient.business.autoReplyTimeStep);
                        ruleEndCombo.currentIndex = Math.floor(r.endMinute / ZaloClient.business.autoReplyTimeStep);
                        autoReplyTab.formOpen = true;
                    }

                    function save(): void {
                        const scope = autoReplyTab.editingScopeEditable ? ruleScopeCombo.currentIndex : autoReplyTab.editingScope;
                        if (autoReplyTab.editingId > 0) {
                            ZaloClient.business.updateAutoReply(
                                autoReplyTab.editingId,
                                ruleContent.text,
                                ruleSwitch.checked,
                                scope,
                                !autoReplyTab.customRange,
                                autoReplyTab.startMinute,
                                autoReplyTab.endMinute);
                        } else {
                            ZaloClient.business.createAutoReply(
                                ruleContent.text,
                                ruleSwitch.checked,
                                scope,
                                !autoReplyTab.customRange,
                                autoReplyTab.startMinute,
                                autoReplyTab.endMinute);
                        }
                        autoReplyTab.formOpen = false;
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            ZText {
                                Layout.fillWidth: true
                                text: I18n.t("Tin nhắn trả lời tự động", "Auto Reply Rules")
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }
                            ZButton {
                                variant: "secondary"
                                text: I18n.t("Làm mới", "Refresh")
                                enabled: !ZaloClient.business.loading
                                onClicked: ZaloClient.business.loadAutoReplies()
                            }
                            ZButton {
                                text: "+ " + I18n.t("Thêm quy tắc", "Add Rule")
                                onClicked: {
                                    if (autoReplyTab.formOpen && autoReplyTab.editingId === 0) {
                                        autoReplyTab.formOpen = false;
                                    } else {
                                        autoReplyTab.startCreate();
                                    }
                                }
                            }
                        }

                        Rectangle {
                            visible: autoReplyTab.formOpen
                            Layout.fillWidth: true
                            height: autoFormCol.implicitHeight + 20
                            radius: 8
                            color: ThemeManager.cardBackgroundColor
                            border.color: ThemeManager.borderColor

                            ColumnLayout {
                                id: autoFormCol
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 8

                                RowLayout {
                                    Layout.fillWidth: true
                                    ZText {
                                        Layout.fillWidth: true
                                        text: I18n.t("Kích hoạt quy tắc", "Enable rule")
                                        font.pixelSize: Theme.fontSmall
                                        font.weight: Font.DemiBold
                                    }
                                    ZSwitch {
                                        id: ruleSwitch
                                        checked: true
                                    }
                                }
                                ZTextField {
                                    id: ruleContent
                                    Layout.fillWidth: true
                                    placeholderText: I18n.t("Nhập nội dung trả lời tự động *", "Enter auto reply content *")
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    ZText {
                                        text: I18n.t("Đối tượng:", "Scope:")
                                        font.pixelSize: Theme.fontSmall
                                        color: ThemeManager.secondaryTextColor
                                    }
                                    ZComboBox {
                                        id: ruleScopeCombo
                                        visible: autoReplyTab.editingScopeEditable
                                        Layout.fillWidth: true
                                        model: ZaloClient.business.autoReplyScopeLabels
                                    }
                                    ZText {
                                        visible: !autoReplyTab.editingScopeEditable
                                        Layout.fillWidth: true
                                        wrapMode: Text.Wrap
                                        text: I18n.t("%1 (Zalos chưa hỗ trợ đổi đối tượng này)", "%1 (Zalos can't change this audience yet)").arg(autoReplyTab.editingScopeLabel)
                                        font.pixelSize: Theme.fontSmall
                                    }
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    ZText {
                                        text: I18n.t("Thời gian:", "Time:")
                                        font.pixelSize: Theme.fontSmall
                                        color: ThemeManager.secondaryTextColor
                                    }
                                    ZComboBox {
                                        id: ruleRangeCombo
                                        readonly property list<string> rangeLabels: [I18n.t("Cả ngày", "All day"), I18n.t("Tùy chọn", "Custom")]
                                        Layout.fillWidth: true
                                        model: ruleRangeCombo.rangeLabels
                                    }
                                }
                                RowLayout {
                                    visible: autoReplyTab.customRange
                                    Layout.fillWidth: true
                                    spacing: 8
                                    ZText {
                                        text: I18n.t("Từ", "From")
                                        font.pixelSize: Theme.fontSmall
                                        color: ThemeManager.secondaryTextColor
                                    }
                                    ZComboBox {
                                        id: ruleStartCombo
                                        chromeMinimumWidth: Theme.dp(96)
                                        measureLabels: false
                                        model: ZaloClient.business.autoReplyTimeLabels
                                    }
                                    ZText {
                                        text: I18n.t("đến", "to")
                                        font.pixelSize: Theme.fontSmall
                                        color: ThemeManager.secondaryTextColor
                                    }
                                    ZComboBox {
                                        id: ruleEndCombo
                                        chromeMinimumWidth: Theme.dp(96)
                                        measureLabels: false
                                        model: ZaloClient.business.autoReplyTimeLabels
                                    }
                                    Item { Layout.fillWidth: true }
                                }
                                ZText {
                                    visible: !autoReplyTab.rangeValid
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                    text: I18n.t("Thời gian kết thúc phải khác thời gian bắt đầu.", "End time must be different from start time.")
                                    font.pixelSize: Theme.fontCaption
                                    color: Theme.badgeRed
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    Item { Layout.fillWidth: true }
                                    ZButton {
                                        variant: "secondary"
                                        text: I18n.t("Đóng", "Close")
                                        onClicked: autoReplyTab.formOpen = false
                                    }
                                    ZButton {
                                        text: autoReplyTab.editingId > 0
                                              ? I18n.t("Cập nhật", "Update")
                                              : I18n.t("Lưu quy tắc", "Save Rule")
                                        enabled: !TextUtils.isBlank(ruleContent.text) && autoReplyTab.rangeValid
                                        onClicked: autoReplyTab.save()
                                    }
                                }
                            }
                        }

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            ListView {
                                id: autoList
                                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                                anchors.fill: parent
                                clip: true
                                spacing: 8
                                model: ZaloClient.business.autoReplies

                                delegate: Rectangle {
                                    id: ruleRow
                                    required property BusinessAutoReplyView modelData
                                    readonly property real rId: ruleRow.modelData.ruleId
                                    readonly property bool rEnable: ruleRow.modelData.enable
                                    readonly property string rContent: ruleRow.modelData.content
                                    readonly property int rScope: ruleRow.modelData.scope
                                    readonly property bool rAllDay: ruleRow.modelData.allDay
                                    readonly property int rStartMinute: ruleRow.modelData.startMinute
                                    readonly property int rEndMinute: ruleRow.modelData.endMinute
                                    width: autoList.width
                                    height: ruleInner.implicitHeight + 20
                                    radius: 8
                                    color: ThemeManager.surfaceColor
                                    border.color: ThemeManager.borderColor

                                    RowLayout {
                                        id: ruleInner
                                        anchors.fill: parent
                                        anchors.margins: 10
                                        spacing: 10

                                        ZSwitch {
                                            checked: ruleRow.rEnable
                                            onToggled: function(val: bool): void {
                                                ZaloClient.business.updateAutoReply(
                                                    ruleRow.rId,
                                                    ruleRow.rContent,
                                                    val,
                                                    ruleRow.rScope,
                                                    ruleRow.rAllDay,
                                                    ruleRow.rStartMinute,
                                                    ruleRow.rEndMinute);
                                            }
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 3
                                            Text {
                                                id: ruleContentText
                                                Layout.fillWidth: true
                                                text: ZaloClient.linkifyText(ruleRow.rContent)
                                                textFormat: Text.StyledText
                                                linkColor: Theme.linkColor
                                                onLinkActivated: function(link: string): void { ZaloClient.openLink(link); }
                                                HoverHandler { cursorShape: ruleContentText.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor }
                                                wrapMode: Text.Wrap
                                                maximumLineCount: 3
                                                elide: Text.ElideRight
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontBody
                                                font.weight: Font.Medium
                                                color: ThemeManager.textColor
                                            }
                                            ZText {
                                                Layout.fillWidth: true
                                                text: ruleRow.modelData.scopeLabel + " · " + ruleRow.modelData.timeRangeLabel
                                                font.pixelSize: Theme.fontCaption
                                                color: ThemeManager.secondaryTextColor
                                            }
                                        }

                                        ZButton {
                                            variant: "secondary"
                                            text: I18n.t("Sửa", "Edit")
                                            onClicked: autoReplyTab.startEdit(ruleRow.modelData)
                                        }
                                        ZButton {
                                            variant: "danger"
                                            text: I18n.t("Xóa", "Delete")
                                            onClicked: deleteAutoReplyConfirm.confirmFor(ruleRow.rId)
                                        }
                                    }
                                }
                            }

                            ZEmptyState {
                                anchors.centerIn: parent
                                width: Math.min(autoReplyTab.width - 40, 380)
                                visible: ZaloClient.business.autoReplyCount === 0
                                busy: ZaloClient.business.loading
                                iconName: "autoreply"
                                title: ZaloClient.business.loading
                                       ? I18n.t("Đang tải tin nhắn tự động…", "Loading auto-replies…")
                                       : I18n.t("Chưa có cấu hình trả lời tự động", "No auto-reply rules yet")
                                subtitle: ZaloClient.business.loading ? ""
                                          : I18n.t("Bấm \"+ Thêm quy tắc\" phía trên để tạo câu trả lời tự động trên tài khoản zBusiness.",
                                                   "Click \"+ Add Rule\" above to configure server-synced auto replies.")
                            }
                        }
                    }
                }

                Flickable {
                    id: pkgTab
                    T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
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
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0.0; color: pkgTab.pkgActive ? Theme.zaloBlue : ThemeManager.controlFillColor }
                                GradientStop { position: 1.0; color: pkgTab.pkgActive ? Theme.zaloBlueHover : ThemeManager.controlFillHoverColor }
                            }

                            RowLayout {
                                id: pkgCardLayout
                                anchors.fill: parent
                                anchors.margins: Theme.dp(18)
                                spacing: Theme.dp(14)
                                Rectangle {
                                    width: Theme.dp(44)
                                    height: Theme.dp(44)
                                    radius: width / 2
                                    color: "#33FFFFFF"
                                    ZIcon {
                                        anchors.centerIn: parent
                                        name: "biz_tools"
                                        size: 24
                                        color: Theme.textOnColor
                                    }
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    ZText {
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        text: ZaloClient.business.packageTitle
                                        font.pixelSize: Theme.fontTitle
                                        font.weight: Font.DemiBold
                                        color: Theme.textOnColor
                                    }
                                    ZText {
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        text: ZaloClient.business.packageSubtitle
                                        font.pixelSize: Theme.fontSmall
                                        color: Theme.zaloBlueTonalText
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
            }
        }
    }
}
