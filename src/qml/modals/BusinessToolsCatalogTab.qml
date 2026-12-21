pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

Item {
    signal deleteCatalogRequested(catId: string)
    signal deleteProductRequested(catId: string, productId: string)
    signal deleteProductsRequested()
    signal photoPickRequested()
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
                visible: ZaloClient.business.limitTotalCatalogs > 1 || ZaloClient.business.catalogCount === 0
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
                                        if (ZaloClient.business.checkCanDeleteCatalog()) catalogTab.deleteCatalogRequested(catChip.cid);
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
            border.width: 0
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
            border.width: 0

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
                            onClicked: catalogTab.photoPickRequested()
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
                    onClicked: catalogTab.deleteProductsRequested()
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
                    color: ThemeManager.cardBackgroundColor
                    border.color: Theme.zaloBlue
                    border.width: prodRow.pSelected ? 1 : 0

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
                            color: ThemeManager.mediaPlaceholderColor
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
                                HoverHandler { cursorShape: prodDescText.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor }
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
                            onClicked: catalogTab.deleteProductRequested(prodRow.pCatId, prodRow.pId)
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
