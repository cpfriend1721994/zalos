pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Item {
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
        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Danh mục và toàn bộ sản phẩm trong đó sẽ bị xóa. Thao tác này không hoàn tác được.", "The catalog and all its products will be deleted. This cannot be undone.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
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
        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Sản phẩm sẽ bị xóa khỏi danh mục. Thao tác này không hoàn tác được.", "The product will be removed from the catalog. This cannot be undone.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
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
        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Quy tắc trả lời tự động sẽ bị xóa. Thao tác này không hoàn tác được.", "The auto-reply rule will be deleted. This cannot be undone.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
        }
    }
    id: root
    anchors.fill: parent

    function close(): void {
        ZaloClient.ui.closeBusinessTools();
    }

    function categoryName(code: int): string {
        switch (code) {
        case 1: return I18n.t("Bất động sản", "Real Estate");
        case 2: return I18n.t("Công nghệ & Thiết bị", "Technology & Devices");
        case 3: return I18n.t("Du lịch & Lưu trú", "Travel & Hospitality");
        case 4: return I18n.t("Giáo dục & Đào tạo", "Education & Training");
        case 5: return I18n.t("Mua sắm & Bán lẻ", "Shopping & Retail");
        case 6: return I18n.t("Mỹ phẩm & Làm đẹp", "Cosmetics & Beauty");
        case 7: return I18n.t("Nhà hàng & Quán", "Restaurant & Cafe");
        case 8: return I18n.t("Ô tô & Xe máy", "Auto & Motorbike");
        case 9: return I18n.t("Thời trang & May mặc", "Fashion & Apparel");
        case 10: return I18n.t("Thực phẩm & Đồ uống", "Food & Beverage");
        case 11: return I18n.t("Truyền thông & Giải trí", "Media & Entertainment");
        case 12: return I18n.t("Truyền thông nội bộ", "Internal Communications");
        case 13: return I18n.t("Vận tải", "Transportation");
        case 14: return I18n.t("Viễn thông", "Telecommunications");
        default: return I18n.t("Dịch vụ khác", "Other Services");
        }
    }

    function autoReplyScopeLabel(scope: int): string {
        switch (scope) {
        case 1: return I18n.t("Người lạ", "Strangers");
        case 2: return I18n.t("Bạn bè cụ thể", "Specific friends");
        case 3: return I18n.t("Bạn bè (trừ một số người)", "Friends except");
        default: return I18n.t("Mọi người", "Everyone");
        }
    }

    ZModalScrim {
        onDismissed: root.close()
    }

    Rectangle {
        id: card
        width: Math.min(parent.width - Theme.dp(32), Theme.dp(660))
        height: Math.min(parent.height - Theme.dp(40), Theme.dp(620))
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
                        Text {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: I18n.t("Công cụ zBusiness", "zBusiness Tools")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSubtitle
                            font.weight: Font.DemiBold
                            color: ThemeManager.textColor
                        }
                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: ZaloClient.business.loading
                                  ? I18n.t("Đang đồng bộ dữ liệu zBusiness…", "Syncing zBusiness data…")
                                  : I18n.t("Hồ sơ kinh doanh, danh mục sản phẩm và tin nhắn tự động",
                                           "Business profile, product catalog and auto reply")
                            font.family: Theme.fontFamily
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
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: 1
                    color: ThemeManager.borderColor
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(42)
                color: "transparent"

                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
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
                        onWheel: function(event) {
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

                                anchors.verticalCenter: parent.verticalCenter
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
                                    Text {
                                        text: I18n.t(tabBtn.tabVi, tabBtn.tabEn)
                                        font.family: Theme.fontFamily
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
                    T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                    clip: true
                    contentWidth: width
                    contentHeight: profileCol.implicitHeight + 40
                    boundsBehavior: Flickable.StopAtBounds

                    ColumnLayout {
                        id: profileCol
                        width: parent.width - 40
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.top: parent.top
                        anchors.topMargin: 20
                        spacing: 12

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                text: I18n.t("Thông tin cửa hàng / doanh nghiệp", "Store / Business Information")
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontBody
                                font.weight: Font.DemiBold
                                color: ThemeManager.textColor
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
                                Text {
                                    textFormat: Text.PlainText
                                    Layout.fillWidth: true
                                    text: infoBox.label
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontCaption
                                    color: ThemeManager.secondaryTextColor
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: infoBox.value.length > 0 ? infoBox.value : I18n.t("Chưa thiết lập", "Not set")
                                    textFormat: Text.PlainText
                                    wrapMode: Text.Wrap
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontBody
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
                            value: ZaloClient.business.profile
                                   ? root.categoryName(Math.round(JsonField.num(ZaloClient.business.profile, "cate")))
                                   : ""
                        }
                        InfoBox {
                            label: I18n.t("Địa chỉ kinh doanh", "Business Address")
                            value: JsonField.str(ZaloClient.business.profile, "addr")
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            InfoBox {
                                label: I18n.t("Email liên hệ", "Contact Email")
                                value: JsonField.str(ZaloClient.business.profile, "email")
                            }
                            InfoBox {
                                readonly property string webUrl: JsonField.str(ZaloClient.business.profile, "website")
                                label: I18n.t("Website / Gian hàng", "Website / Store URL")
                                value: webUrl
                                linkUrl: webUrl
                            }
                        }
                        InfoBox {
                            label: I18n.t("Mô tả kinh doanh", "Business Description")
                            value: JsonField.str(ZaloClient.business.profile, "desc")
                        }
                        InfoBox {
                            readonly property string slug: JsonField.str(ZaloClient.business.profile, "ctaCatalog")
                            visible: slug.length > 0
                            label: I18n.t("Đường dẫn danh mục công khai", "Public Catalog URL")
                            value: slug.length > 0 ? ("https://catalog.zalo.me/" + slug) : ""
                            linkUrl: slug.length > 0 ? ("https://catalog.zalo.me/" + slug) : ""
                        }

                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            text: I18n.t("Chỉnh sửa thông tin hồ sơ kinh doanh hiện chỉ thực hiện trên Zalo điện thoại/web (Zalo chưa cho phép cập nhật hồ sơ từ máy tính).",
                                         "Editing business profile fields is only supported on Zalo mobile/web (Zalo doesn't allow updating it from a computer yet).")
                            font.family: Theme.fontFamily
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
                        catalogTab.editingProductId = "";
                        catalogTab.editingCreateTime = 0;
                        prodName.text = "";
                        prodPrice.text = "";
                        prodDesc.text = "";
                        catalogTab.productFormOpen = true;
                    }

                    function startEditProduct(p: var): void {
                        const productId = JsonField.str(p, "productId");
                        const createTime = JsonField.num(p, "createTime");
                        const productName = JsonField.str(p, "name");
                        const productPrice = JsonField.str(p, "price");
                        const productDesc = JsonField.str(p, "description");
                        catalogTab.editingProductId = productId;
                        catalogTab.editingCreateTime = createTime;
                        prodName.text = productName;
                        prodPrice.text = productPrice;
                        prodDesc.text = productDesc;
                        catalogTab.productFormOpen = true;
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Text {
                                Layout.fillWidth: true
                                text: I18n.t("Danh mục & Sản phẩm", "Catalogs & Products")
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontBody
                                font.weight: Font.DemiBold
                                color: ThemeManager.textColor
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
                                text: "+ " + I18n.t("Danh mục", "Catalog")
                                onClicked: {
                                    catalogNameField.text = "";
                                    catalogTab.catalogFormOpen = !catalogTab.catalogFormOpen;
                                }
                            }
                            ZButton {
                                text: "+ " + I18n.t("Sản phẩm", "Product")
                                enabled: ZaloClient.business.selectedCatalogId.length > 0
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
                            visible: ZaloClient.business.catalogs.length > 0
                            Layout.fillWidth: true
                            Layout.preferredHeight: 34
                            contentWidth: catStrip.width
                            contentHeight: height
                            clip: true
                            boundsBehavior: Flickable.StopAtBounds
                            flickableDirection: Flickable.HorizontalFlick

                            Row {
                                id: catStrip
                                height: parent.height
                                spacing: 6
                                Repeater {
                                    model: ZaloClient.business.catalogs
                                    Rectangle {
                                        id: catChip
                                        required property var modelData
                                        readonly property string cid: JsonField.str(catChip.modelData, "id")
                                        readonly property string cname: JsonField.str(catChip.modelData, "name")
                                        readonly property bool active: cid === ZaloClient.business.selectedCatalogId
                                        readonly property bool isDefault: JsonField.flag(catChip.modelData, "isDefault")
                                        anchors.verticalCenter: parent.verticalCenter
                                        height: Theme.dp(28)
                                        width: catChipRow.implicitWidth + Theme.dp(16)
                                        radius: height / 2
                                        color: active ? ThemeManager.accentTonalColor : ThemeManager.cardBackgroundColor
                                        border.color: active ? Theme.zaloBlue : ThemeManager.borderColor
                                        RowLayout {
                                            id: catChipRow
                                            anchors.centerIn: parent
                                            spacing: 6
                                            Text {
                                                text: catChip.cname
                                                textFormat: Text.PlainText
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontSmall
                                                font.weight: catChip.active ? Font.DemiBold : Font.Normal
                                                color: catChip.active ? ThemeManager.accentTonalTextColor : ThemeManager.textColor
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
                                                    onClicked: deleteCatalogConfirm.confirmFor(catChip.cid)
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
                                        placeholderText: I18n.t("Tên sản phẩm *", "Product Name *")
                                    }
                                    ZTextField {
                                        id: prodPrice
                                        Layout.preferredWidth: 150
                                        placeholderText: I18n.t("Giá (VNĐ) *", "Price (VND) *")
                                    }
                                }
                                ZTextField {
                                    id: prodDesc
                                    Layout.fillWidth: true
                                    placeholderText: I18n.t("Mô tả sản phẩm, khuyến mãi...", "Description, discount...")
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
                                        text: catalogTab.editingProductId.length > 0
                                              ? I18n.t("Cập nhật", "Update")
                                              : I18n.t("Lưu sản phẩm", "Save Product")
                                        enabled: !TextUtils.isBlank(prodName.text) && !TextUtils.isBlank(prodPrice.text)
                                        onClicked: {
                                            if (catalogTab.editingProductId.length > 0) {
                                                ZaloClient.business.updateProduct(
                                                    ZaloClient.business.selectedCatalogId,
                                                    catalogTab.editingProductId,
                                                    prodName.text,
                                                    prodPrice.text,
                                                    prodDesc.text,
                                                    catalogTab.editingCreateTime);
                                            } else {
                                                ZaloClient.business.createProduct(
                                                    ZaloClient.business.selectedCatalogId,
                                                    prodName.text,
                                                    prodPrice.text,
                                                    prodDesc.text);
                                            }
                                            catalogTab.productFormOpen = false;
                                        }
                                    }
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
                                    required property var modelData
                                    readonly property string pImg: JsonField.str(prodRow.modelData, "image")
                                    readonly property string pName: JsonField.str(prodRow.modelData, "name")
                                    readonly property string pDesc: JsonField.str(prodRow.modelData, "description")
                                    readonly property string pPrice: JsonField.str(prodRow.modelData, "price")
                                    readonly property string pCur: {
                                        const c = JsonField.str(prodRow.modelData, "currency");
                                        return c.length > 0 ? c : "₫";
                                    }
                                    readonly property string pCatId: {
                                        const c = JsonField.str(prodRow.modelData, "catalogId");
                                        return c.length > 0 ? c : ZaloClient.business.selectedCatalogId;
                                    }
                                    readonly property string pId: JsonField.str(prodRow.modelData, "productId")
                                    width: prodList.width
                                    height: Theme.dp(74)
                                    radius: Theme.dp(8)
                                    color: ThemeManager.surfaceColor
                                    border.color: ThemeManager.borderColor

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: Theme.dp(10)
                                        spacing: Theme.dp(10)

                                        Rectangle {
                                            width: Theme.dp(52)
                                            height: Theme.dp(52)
                                            radius: Theme.dp(6)
                                            color: ThemeManager.cardBackgroundColor
                                            clip: true
                                            ZRoundedImage {
                                                visible: prodRow.pImg.length > 0
                                                anchors.fill: parent
                                                radius: Theme.dp(6)
                                                source: prodRow.pImg
                                            }
                                            ZIcon {
                                                visible: prodRow.pImg.length === 0
                                                anchors.centerIn: parent
                                                name: "catalog"
                                                size: 22
                                                color: Theme.zaloBlue
                                            }
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 2
                                            Text {
                                                Layout.fillWidth: true
                                                text: prodRow.pName
                                                textFormat: Text.PlainText
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontBody
                                                font.weight: Font.DemiBold
                                                color: ThemeManager.textColor
                                                elide: Text.ElideRight
                                            }
                                            Text {
                                                id: prodDescText
                                                Layout.fillWidth: true
                                                text: ZaloClient.linkifyText(prodRow.pDesc)
                                                textFormat: Text.StyledText
                                                linkColor: Theme.linkColor
                                                onLinkActivated: function(link) { ZaloClient.openLink(link); }
                                                HoverHandler { cursorShape: prodDescText.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor }
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontCaption
                                                color: ThemeManager.secondaryTextColor
                                                elide: Text.ElideRight
                                            }
                                            Text {
                                                Layout.fillWidth: true
                                                text: prodRow.pPrice + (prodRow.pCur.length > 0 ? " " + prodRow.pCur : "")
                                                textFormat: Text.PlainText
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontSmall
                                                font.weight: Font.DemiBold
                                                color: Theme.zaloBlue
                                                elide: Text.ElideRight
                                            }
                                        }

                                        ZButton {
                                            text: I18n.t("Gửi vào chat", "Send")
                                            onClicked: {
                                                const priceLabel = prodRow.pPrice + (prodRow.pCur.length > 0 ? " " + prodRow.pCur : "");
                                                ZaloClient.sendProductToCurrentChat(
                                                    prodRow.pName,
                                                    priceLabel,
                                                    prodRow.pDesc,
                                                    prodRow.pImg);
                                            }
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
                                visible: ZaloClient.business.products.length === 0
                                busy: ZaloClient.business.loading
                                iconName: "catalog"
                                title: ZaloClient.business.loading
                                       ? I18n.t("Đang tải sản phẩm…", "Loading products…")
                                       : (ZaloClient.business.catalogs.length === 0
                                          ? I18n.t("Chưa có danh mục sản phẩm", "No product catalogs yet")
                                          : I18n.t("Chưa có sản phẩm nào trong danh mục này", "No products in this catalog"))
                                subtitle: ZaloClient.business.loading ? ""
                                          : (ZaloClient.business.catalogs.length === 0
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
                    property real editingStartTime: 0
                    property real editingEndTime: 0
                    property bool formOpen: false

                    function startCreate(): void {
                        autoReplyTab.editingId = 0;
                        autoReplyTab.editingStartTime = 0;
                        autoReplyTab.editingEndTime = 0;
                        ruleSwitch.checked = true;
                        ruleContent.text = "";
                        ruleScopeCombo.currentIndex = 0;
                        autoReplyTab.formOpen = true;
                    }

                    function startEdit(r: var): void {
                        const ruleId = JsonField.num(r, "id");
                        const startTime = JsonField.num(r, "startTime");
                        const endTime = JsonField.num(r, "endTime");
                        const enabled = JsonField.flag(r, "enable");
                        const content = JsonField.str(r, "content");
                        const sc = Math.round(JsonField.num(r, "scope"));
                        autoReplyTab.editingId = ruleId;
                        autoReplyTab.editingStartTime = startTime;
                        autoReplyTab.editingEndTime = endTime;
                        ruleSwitch.checked = enabled;
                        ruleContent.text = content;
                        ruleScopeCombo.currentIndex = (sc >= 0 && sc <= 3) ? sc : 0;
                        autoReplyTab.formOpen = true;
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Text {
                                Layout.fillWidth: true
                                text: I18n.t("Tin nhắn trả lời tự động", "Auto Reply Rules")
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontBody
                                font.weight: Font.DemiBold
                                color: ThemeManager.textColor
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
                                    Text {
                                        Layout.fillWidth: true
                                        text: I18n.t("Kích hoạt quy tắc", "Enable rule")
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSmall
                                        font.weight: Font.DemiBold
                                        color: ThemeManager.textColor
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
                                    Text {
                                        text: I18n.t("Đối tượng:", "Scope:")
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSmall
                                        color: ThemeManager.secondaryTextColor
                                    }
                                    ZComboBox {
                                        id: ruleScopeCombo
                                        Layout.fillWidth: true
                                        readonly property list<string> scopeLabels: [
                                            I18n.t("Mọi người", "Everyone"),
                                            I18n.t("Người lạ", "Strangers"),
                                            I18n.t("Bạn bè cụ thể", "Specific friends"),
                                            I18n.t("Bạn bè (trừ một số người)", "Friends except")
                                        ]
                                        model: ruleScopeCombo.scopeLabels
                                    }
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
                                        enabled: !TextUtils.isBlank(ruleContent.text)
                                        onClicked: {
                                            if (autoReplyTab.editingId > 0) {
                                                ZaloClient.business.updateAutoReply(
                                                    autoReplyTab.editingId,
                                                    ruleContent.text,
                                                    ruleSwitch.checked,
                                                    ruleScopeCombo.currentIndex,
                                                    autoReplyTab.editingStartTime,
                                                    autoReplyTab.editingEndTime);
                                            } else {
                                                ZaloClient.business.createAutoReply(
                                                    ruleContent.text,
                                                    ruleSwitch.checked,
                                                    ruleScopeCombo.currentIndex,
                                                    0, 0);
                                            }
                                            autoReplyTab.formOpen = false;
                                        }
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
                                    required property var modelData
                                    readonly property real rId: JsonField.num(ruleRow.modelData, "id")
                                    readonly property bool rEnable: JsonField.flag(ruleRow.modelData, "enable")
                                    readonly property string rContent: JsonField.str(ruleRow.modelData, "content")
                                    readonly property int rScope: Math.round(JsonField.num(ruleRow.modelData, "scope"))
                                    readonly property real rStart: JsonField.num(ruleRow.modelData, "startTime")
                                    readonly property real rEnd: JsonField.num(ruleRow.modelData, "endTime")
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
                                            onToggled: function(val) {
                                                ZaloClient.business.updateAutoReply(
                                                    ruleRow.rId,
                                                    ruleRow.rContent,
                                                    val,
                                                    ruleRow.rScope,
                                                    ruleRow.rStart,
                                                    ruleRow.rEnd);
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
                                                onLinkActivated: function(link) { ZaloClient.openLink(link); }
                                                HoverHandler { cursorShape: ruleContentText.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor }
                                                wrapMode: Text.Wrap
                                                maximumLineCount: 3
                                                elide: Text.ElideRight
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontBody
                                                font.weight: Font.Medium
                                                color: ThemeManager.textColor
                                            }
                                            Text {
                                                textFormat: Text.PlainText
                                                Layout.fillWidth: true
                                                text: root.autoReplyScopeLabel(ruleRow.rScope)
                                                font.family: Theme.fontFamily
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
                                visible: ZaloClient.business.autoReplies.length === 0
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

                    readonly property bool pkgActive: ZaloClient.business.hasPackage
                                                   || Math.round(JsonField.num(ZaloClient.business.profile, "pkgId")) > 0

                    ColumnLayout {
                        id: pkgCol
                        width: parent.width - 40
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.top: parent.top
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
                                    Text {
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        text: pkgTab.pkgActive
                                              ? (ZaloClient.business.packageName.length > 0 ? ZaloClient.business.packageName : I18n.t("Tài Khoản zBusiness Chuyên Nghiệp", "zBusiness Pro Account"))
                                              : I18n.t("Tài khoản Zalo Cá nhân (Tiêu chuẩn)", "Standard Zalo Account")
                                        textFormat: Text.PlainText
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontTitle
                                        font.weight: Font.DemiBold
                                        color: Theme.textOnColor
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        textFormat: Text.PlainText
                                        text: pkgTab.pkgActive
                                              ? I18n.t("Đang hoạt động • Bộ công cụ bán hàng & chăm sóc khách hàng tối ưu", "Active • Full sales and CRM toolkit")
                                              : I18n.t("Chưa đăng ký gói zBusiness • Nâng cấp để mở rộng tính năng kinh doanh", "No active zBusiness package • Upgrade for business tools")
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSmall
                                        color: Theme.zaloBlueTonalText
                                    }
                                }
                            }
                        }

                        Text {
                            text: I18n.t("Quyền lợi gói zBusiness:", "zBusiness Benefits:")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            font.weight: Font.DemiBold
                            color: ThemeManager.textColor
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
                                    color: Qt.alpha(Theme.onlineGreen, 0.16)
                                    ZIcon {
                                        anchors.centerIn: parent
                                        name: "check"
                                        size: 12
                                        color: Theme.onlineGreen
                                    }
                                }
                                Text {
                                    textFormat: Text.PlainText
                                    Layout.fillWidth: true
                                    wrapMode: Text.WordWrap
                                    text: benefitRow.label
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSmall
                                    color: ThemeManager.textColor
                                }
                            }

                            BenefitRow { label: I18n.t("Huy hiệu xác thực zBusiness trên trang cá nhân & hội thoại", "Verified zBusiness badge on profile and chat") }
                            BenefitRow { label: I18n.t("Mở rộng danh bạ tối đa lên đến 5.000 bạn bè & khách hàng", "Expand contact list up to 5,000 friends & clients") }
                            BenefitRow { label: I18n.t("Tạo danh mục sản phẩm không giới hạn kèm nút chia sẻ báo giá nhanh", "Unlimited product catalog with quick quotation sharing") }
                            BenefitRow { label: I18n.t("Tin nhắn trả lời tự động và bộ phím tắt tin nhắn nhanh chuyên nghiệp", "Auto reply messaging and quick shortcut templates") }
                            BenefitRow { label: I18n.t("Dung lượng zCloud 100 GB lưu trữ dữ liệu an toàn & đồng bộ xuyên suốt", "100 GB zCloud secure storage and full sync") }
                        }
                    }
                }
            }
        }
    }
}
