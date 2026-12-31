#include "business_tools.h"

#include "base/json_view.h"
#include "platform/language.h"
#include "platform/ui_state.h"
#include "zalo_session.h"

#include <QFileInfo>
#include <QPointer>
#include <QSet>
#include <QUrl>

#include <memory>
#include <utility>

namespace Zalos::Core::Network {


BusinessTools::BusinessTools(Hooks hooks, Platform::UiState* ui, QObject* parent)
    : SessionService(hooks, parent), m_hooks(std::move(hooks)), m_ui(ui), m_profileView(new Views::BusinessProfileView(this)) {}

QString BusinessTools::myUid() const { return m_hooks.myUid ? m_hooks.myUid() : QString(); }

QString BusinessTools::language() const { return m_hooks.language ? m_hooks.language() : QString(); }

bool BusinessTools::english() const { return language() == QLatin1String("en"); }

bool BusinessTools::packageActive() const { return m_hasPackage || m_profileView->pkgId() > 0; }

QString BusinessTools::packageTitle() const {
    if (!packageActive()) return t("Tài khoản Zalo Cá nhân (Tiêu chuẩn)", "Standard Zalo Account");
    if (m_packageName.isEmpty()) return t("Tài Khoản zBusiness Chuyên Nghiệp", "zBusiness Pro Account");
    return m_packageName;
}

QString BusinessTools::packageSubtitle() const {
    if (packageActive()) return t("Đang hoạt động • Bộ công cụ bán hàng & chăm sóc khách hàng tối ưu", "Active • Full sales and CRM toolkit");
    return t("Chưa đăng ký gói zBusiness • Nâng cấp để mở rộng tính năng kinh doanh", "No active zBusiness package • Upgrade for business tools");
}

QStringList BusinessTools::autoReplyScopeLabels() const {
    const bool en = english();
    QStringList labels;
    for (int scope = 0; scope <= 1; ++scope) labels.append(Views::businessAutoReplyScopeText(scope, en));
    return labels;
}

QStringList BusinessTools::autoReplyTimeLabels() const {
    QStringList labels;
    for (int minute = 0; minute < 24 * 60; minute += kAutoReplyTimeStep) labels.append(Views::businessMinuteLabel(minute));
    return labels;
}

QPair<qint64, qint64> BusinessTools::autoReplyWindow(bool allDay, int startMinute, int endMinute, const QDateTime& now) {
    constexpr qint64 kMinuteMs = 60 * 1000;
    constexpr qint64 kDayMs = 24 * 60 * kMinuteMs;
    const qint64 base = now.addMSecs(-kDayMs).toLocalTime().date().startOfDay().toMSecsSinceEpoch();
    if (allDay) return {base, base + kDayMs};
    const int startClamped = qBound(0, startMinute, 24 * 60 - 1);
    const int endClamped = qBound(0, endMinute, 24 * 60 - 1);
    const qint64 start = base + startClamped * kMinuteMs;
    qint64 end = base + endClamped * kMinuteMs;
    if (endClamped == startClamped) end = start + kDayMs;
    else if (endClamped < startClamped) end += kDayMs;
    return {start, end};
}

bool BusinessTools::autoReplyRangeValid(bool allDay, int startMinute, int endMinute) const {
    if (allDay) return true;
    if (startMinute < 0 || endMinute < 0 || startMinute >= 24 * 60 || endMinute >= 24 * 60 || startMinute == endMinute) {
        notice(t("Thời gian kết thúc phải khác thời gian bắt đầu.", "End time must be different from start time."));
        return false;
    }
    return true;
}

int BusinessTools::selectedProductCount() const {
    int count = 0;
    for (const Views::BusinessProductView* item : m_products.active) {
        if (item->selected()) ++count;
    }
    return count;
}

void BusinessTools::setProductSelected(const QString& productId, bool selected) {
    for (Views::BusinessProductView* item : std::as_const(m_products.active)) {
        if (item->productId() != productId) continue;
        if (item->selected() == selected) return;
        item->setSelected(selected);
        emit selectionChanged();
        return;
    }
}

void BusinessTools::clearProductSelection() {
    bool changed = false;
    for (Views::BusinessProductView* item : std::as_const(m_products.active)) {
        if (!item->selected()) continue;
        item->setSelected(false);
        changed = true;
    }
    if (changed) emit selectionChanged();
}

void BusinessTools::setPackage(bool has, const QString& name, int pkgId) {
    const bool pkgChanged = m_pkgId != pkgId;
    m_pkgId = pkgId;
    if (pkgChanged) emit dataChanged();
    if (m_hasPackage == has && m_packageName == name) return;
    m_hasPackage = has;
    m_packageName = name;
    emit packageChanged();
}

int BusinessTools::currentPkgId() const {
    const int fromProfile = m_profileView->pkgId();
    return fromProfile > 0 ? fromProfile : m_pkgId;
}

int BusinessTools::catalogLimit(const QString& key, int fallback, bool packageOverride) const {
    ZaloSession* s = session();
    if (!s) return fallback;
    if (packageOverride) {
        const QJsonObject pkgConfig = s->businessPackageConfig(QStringLiteral("catalog"));
        const QString pkg = QString::number(currentPkgId());
        if (pkgConfig.value(QLatin1String("enable")).toObject().value(pkg).toVariant().toBool()) {
            const QJsonValue v = pkgConfig.value(QLatin1String("config")).toObject().value(key).toObject().value(pkg);
            if (v.isDouble() || v.isString()) return v.toVariant().toInt();
        }
    }
    const QJsonValue v = s->productCatalogConfig().value(key);
    return v.isDouble() || v.isString() ? v.toVariant().toInt() : fallback;
}

int BusinessTools::limitProductName() const { return catalogLimit(QStringLiteral("limit_length_name_prod"), 120, false); }

int BusinessTools::limitDescription() const { return catalogLimit(QStringLiteral("limit_length_des"), 3000, false); }

int BusinessTools::limitCatalogName() const { return catalogLimit(QStringLiteral("limit_length_name_catalog"), 36, false); }

int BusinessTools::limitPriceDigits() const { return catalogLimit(QStringLiteral("limit_price_num"), 9, false); }

int BusinessTools::priceMaxLength() const {
    const int digits = limitPriceDigits();
    return digits + qMax(0, digits / 3 - 1);
}

int BusinessTools::limitPhotosPerProduct() const {
    const int fallback = catalogLimit(QStringLiteral("limit_num_photo_per_product"), 1, false);
    return qMax(0, catalogLimit(QStringLiteral("limit_photo_per_product"), fallback, true));
}

int BusinessTools::limitProductsPerCatalog() const {
    return catalogLimit(QStringLiteral("limit_num_product_per_catalog"), 100, false);
}

int BusinessTools::limitTotalProducts() const { return catalogLimit(QStringLiteral("limit_total_product_create"), 10, true); }

int BusinessTools::limitTotalCatalogs() const { return catalogLimit(QStringLiteral("limit_total_catalog_create"), 1, true); }

qint64 BusinessTools::limitPhotoSize() const {
    ZaloSession* s = session();
    const QJsonValue v = s ? s->productCatalogConfig().value(QLatin1String("limit_size_photo")) : QJsonValue();
    return v.isDouble() || v.isString() ? v.toVariant().toLongLong() : qint64(10485760);
}

int BusinessTools::totalProductCount() const {
    int total = 0;
    for (const Views::BusinessCatalogView* c : m_catalogs.active) total += c->totalProduct();
    return total;
}

bool BusinessTools::checkCanCreateCatalog() {
    const int limit = limitTotalCatalogs();
    if (catalogCount() < limit) return true;
    emit limitReached(t("Không thể tạo danh mục", "Unable to create new catalog"),
                      t("Đã đạt giới hạn %1 danh mục. Vui lòng xóa danh mục không sử dụng và thử lại.",
                         "Exceed the limit of %1 catalogs. Please remove the unnecessary ones, then try again.").arg(limit));
    return false;
}

bool BusinessTools::checkCanDeleteCatalog() {
    if (catalogCount() > 1) return true;
    notice(t("Không thể xóa. Vui lòng giữ lại ít nhất 1 danh mục.", "Unable to delete. Please keep at least 1 catalog."));
    return false;
}

bool BusinessTools::checkCanCreateProduct(const QString& catalogId) {
    const QString cid = catalogId.isEmpty() ? m_selectedCatalogId : catalogId;
    const int total = totalProductCount();
    const int totalLimit = limitTotalProducts();
    if (total > 0 && total >= totalLimit) {
        emit limitReached(t("Không thể thêm sản phẩm", "Unable to add new product"),
                          t("Đã đạt giới hạn %1 sản phẩm. Vui lòng xóa sản phẩm không sử dụng và thử lại.",
                             "Exceed the limit of %1 products. Please remove the unnecessary ones, then try again.").arg(totalLimit));
        return false;
    }
    int inCatalog = 0;
    if (cid == m_selectedCatalogId) {
        inCatalog = productCount();
    } else {
        for (const Views::BusinessCatalogView* c : m_catalogs.active) {
            if (c->catalogId() == cid) inCatalog = c->totalProduct();
        }
    }
    const int perCatalog = limitProductsPerCatalog();
    if (inCatalog >= perCatalog) {
        emit limitReached(t("Không thể thêm sản phẩm", "Unable to add new product"),
                          t("Đã đạt giới hạn %1 sản phẩm mỗi danh mục. Vui lòng xóa sản phẩm không sử dụng và thử lại.",
                             "Exceed the limit of %1 products per catalog. Please remove the unnecessary ones, then try again.").arg(perCatalog));
        return false;
    }
    return true;
}

bool BusinessTools::productFieldsValid(const QString& name, const QString& price, const QString& description) const {
    int digits = 0;
    for (const QChar ch : price) {
        if (ch.isDigit()) ++digits;
    }
    if (name.size() > limitProductName() || description.size() > limitDescription() || digits > limitPriceDigits()) {
        notice(t("Bạn đã nhập quá số kí tự cho phép", "Exceed character limit"));
        return false;
    }
    return true;
}

QString BusinessTools::catalogEmptyTitle() const {
    if (m_loading) return Platform::L("Đang tải sản phẩm…", "Loading products…");
    if (catalogUnavailable()) return Platform::L("Tài khoản của bạn chưa dùng được Danh mục sản phẩm", "Product catalog isn't available for your account");
    return catalogCount() == 0 ? Platform::L("Chưa có danh mục sản phẩm", "No product catalogs yet")
                               : Platform::L("Chưa có sản phẩm nào trong danh mục này", "No products in this catalog");
}

QString BusinessTools::catalogEmptyHint() const {
    if (m_loading) return {};
    if (catalogUnavailable())
        return Platform::L("Zalo chưa mở tính năng này cho tài khoản. Hãy thử lại sau.",
                           "Zalo hasn't enabled this feature for your account yet. Please try again later.");
    return catalogCount() == 0 ? Platform::L("Bấm \"+ Danh mục\" phía trên để tạo danh mục đầu tiên.", "Click \"+ Catalog\" above to create your first catalog.")
                               : Platform::L("Bấm \"+ Sản phẩm\" phía trên để thêm sản phẩm và đồng bộ lên Zalo.",
                                             "Click \"+ Product\" above to add products synced to Zalo.");
}

bool BusinessTools::openProductForm(Views::BusinessProductDraft* draft, Views::BusinessProductView* product) {
    if (!draft || (!product && !checkCanCreateProduct(m_selectedCatalogId))) return false;
    beginProductForm(product ? product->productId() : QString());
    draft->load(product);
    return true;
}

bool BusinessTools::submitProduct(Views::BusinessProductDraft* draft, const QString& name, const QString& price, const QString& description) {
    if (!draft) return false;
    if (!draft->editing()) return createProduct(m_selectedCatalogId, name, price, description);
    return updateProduct(m_selectedCatalogId, draft->productId(), name, price, description, draft->createTime());
}

void BusinessTools::beginProductForm(const QString& productId) {
    m_formOpen = true;
    m_formProductId = productId;
    m_formPhotos.clear();
    if (!productId.isEmpty()) {
        for (const Views::BusinessProductView* item : m_products.active) {
            if (item->productId() == productId) {
                m_formPhotos = item->photos();
                break;
            }
        }
    }
    emit productFormChanged();
}

void BusinessTools::clearProductForm() {
    m_formOpen = false;
    m_formProductId.clear();
    m_formPhotos.clear();
    emit productFormChanged();
}

void BusinessTools::setSavingProduct(bool saving) {
    if (m_savingProduct == saving) return;
    m_savingProduct = saving;
    emit productFormChanged();
}

bool BusinessTools::addProductPhoto(const QString& fileUrl) {
    const QUrl url(fileUrl);
    const QString path = url.isLocalFile() ? url.toLocalFile() : fileUrl;
    const QFileInfo info(path);
    static const QStringList kExts{QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("gif")};
    if (path.isEmpty() || !info.isFile() || !kExts.contains(info.suffix().toLower())) {
        notice(t("Vui lòng chọn ảnh PNG, JPG hoặc GIF.", "Please choose a PNG, JPG or GIF photo."));
        return false;
    }
    const qint64 limit = limitPhotoSize();
    if (info.size() <= 0 || info.size() > limit) {
        notice(t("Ảnh vượt quá dung lượng cho phép (%1mb).", "Photo size exceeds the uploading limit (%1mb).")
                   .arg(qMax<qint64>(1, limit / (1024 * 1024))));
        return false;
    }
    if (!canAddProductPhoto()) return false;
    m_formPhotos.append(QUrl::fromLocalFile(info.absoluteFilePath()).toString());
    emit productFormChanged();
    return true;
}

void BusinessTools::removeProductPhoto(int index) {
    if (index < 0 || index >= m_formPhotos.size()) return;
    m_formPhotos.removeAt(index);
    emit productFormChanged();
}

void BusinessTools::resolveProductPhotos(const QStringList& photos,
                                         std::function<void(bool, const QStringList&, const QString&, int)> done) {
    auto resolved = std::make_shared<QStringList>();
    auto step = std::make_shared<std::function<void(int)>>();
    QPointer<BusinessTools> self(this);
    const quint64 sessionGen = m_generation;
    const std::weak_ptr<std::function<void(int)>> weakStep = step;
    *step = [self, sessionGen, photos, resolved, weakStep, done](int index) {
        if (!self || self->m_generation != sessionGen) return;
        const auto keep = weakStep.lock();
        if (!keep) return;
        if (index >= photos.size()) {
            done(true, *resolved, {}, 0);
            return;
        }
        const QUrl url(photos.at(index));
        if (!url.isLocalFile()) {
            resolved->append(photos.at(index));
            (*keep)(index + 1);
            return;
        }
        ZaloSession* s = self->session();
        if (!s) {
            done(false, {}, QStringLiteral("not_logged_in"), -1);
            return;
        }
        s->uploadProductPhoto(url.toLocalFile(), [keep, resolved, index, done](bool ok, const QJsonValue& data, const QString& err, int code) {
            if (!ok) {
                done(false, {}, err, code);
                return;
            }
            const QJsonObject res = data.toObject();
            const QString normal = res.value(QLatin1String("normalUrl")).toString();
            resolved->append(normal.isEmpty() ? res.value(QLatin1String("hdUrl")).toString() : normal);
            (*keep)(index + 1);
        });
    };
    (*step)(0);
}

QString BusinessTools::catalogShareLink(const QString& catalogId) const {
    QString path;
    for (const Views::BusinessCatalogView* c : m_catalogs.active) {
        if (c->catalogId() == catalogId) {
            path = c->path();
            break;
        }
    }
    if (path.isEmpty()) return {};
    ZaloSession* s = session();
    const QString configured = s ? s->productCatalogConfig().value(QLatin1String("domain_link_h5_catalog")).toString() : QString();
    const QString domain = configured.isEmpty() ? QStringLiteral("https://catalog.zalo.me") : configured;
    return domain + QLatin1Char('/') + path;
}

void BusinessTools::copyCatalogLink(const QString& catalogId) {
    const QString link = catalogShareLink(catalogId);
    if (link.isEmpty()) {
        notice(t("Danh mục này chưa có liên kết chia sẻ.", "This catalog has no share link yet."));
        return;
    }
    if (m_hooks.copyText) m_hooks.copyText(link);
    notice(t("Đã sao chép", "Copied"));
}

void BusinessTools::loadForTab(const QString& tab) {
    if (tab == QLatin1String("catalog")) loadCatalogs();
    else if (tab == QLatin1String("autoreply")) loadAutoReplies();
    else loadProfile();
}

void BusinessTools::showTab(const QString& tab) {
    m_tab = tab;
    emit tabChanged();
    m_ui->setShowBusinessToolsModal(true);
    loadForTab(tab);
}

void BusinessTools::open() { showTab(QStringLiteral("profile")); }

void BusinessTools::openCatalog() { showTab(QStringLiteral("catalog")); }

void BusinessTools::openAutoReply() { showTab(QStringLiteral("autoreply")); }

void BusinessTools::openPackage() { showTab(QStringLiteral("package")); }

void BusinessTools::setTab(const QString& tab) {
    if (tab == m_tab) return;
    m_tab = tab;
    emit tabChanged();
    if (m_ui->showBusinessToolsModal()) loadForTab(m_tab);
}

void BusinessTools::retranslate() {
    m_profileView->apply(m_profileData, english());
    emit packageChanged();
    emit dataChanged();
}

void BusinessTools::reset() {
    ++m_generation;
    ++m_catalogLoadGen;
    m_loading = false;
    m_profileData.clear();
    m_profileView->apply(m_profileData, english());
    m_catalogs.clear();
    m_catalogUnavailable = false;
    m_catalogRegistered = false;
    m_catalogRegisterTried = false;
    m_catalogBusyRetried = false;
    m_selectedCatalogId.clear();
    clearProductSelection();
    m_products.clear();
    m_autoReplies.clear();
    m_hasPackage = false;
    m_packageName.clear();
    m_pkgId = 0;
    m_savingProduct = false;
    clearProductForm();
}

void BusinessTools::loadProfile() {
    if (!session() || myUid().isEmpty()) return;
    m_loading = true;
    emit dataChanged();
    QPointer<BusinessTools> self(this);
    const quint64 sessionGen = m_generation;
    session()->fetchBizAccount(myUid(), [self, sessionGen](bool ok, const QJsonValue& data, const QString& err, int code) {
        if (!self || self->m_generation != sessionGen) return;
        self->m_loading = false;
        if (!ok) {
            if (code != 0) self->notice(self->err(err, code));
            emit self->dataChanged();
            return;
        }
        const QJsonObject obj = data.toObject();
        const QJsonObject biz = obj.value(QLatin1String("biz")).toObject();
        const QJsonObject startPage = obj.value(QLatin1String("setting_start_page")).toObject();
        const int pkgId = obj.value(QLatin1String("pkgId")).toVariant().toInt();
        self->m_profileData = QVariantMap{
            {"pkgId", pkgId},
            {"cate", biz.value(QLatin1String("cate")).toVariant().toInt()},
            {"addr", biz.value(QLatin1String("addr")).toString()},
            {"website", biz.value(QLatin1String("website")).toString()},
            {"email", biz.value(QLatin1String("email")).toString()},
            {"desc", biz.value(QLatin1String("desc")).toString()},
            {"ctaCatalog", startPage.value(QLatin1String("cta_catalog")).toString()}
        };
        self->m_profileView->apply(self->m_profileData, self->english());
        if (pkgId > 0 && !self->m_hasPackage) self->m_hasPackage = true;
        emit self->packageChanged();
        emit self->dataChanged();
    });
}

void BusinessTools::loadCatalogs() {
    if (!session()) return;
    const quint64 gen = ++m_catalogLoadGen;
    m_catalogRegisterTried = false;
    m_catalogBusyRetried = false;
    const QJsonObject config = session()->productCatalogConfig();
    const QJsonValue enabled = config.value(QLatin1String("enable_feature"));
    if (!enabled.isUndefined() && !enabled.toVariant().toBool()) {
        m_catalogUnavailable = true;
        m_loading = false;
        m_catalogs.clear();
        m_selectedCatalogId.clear();
        m_products.clear();
        emit dataChanged();
        return;
    }
    m_catalogUnavailable = false;
    m_loading = true;
    emit dataChanged();
    const QJsonValue registered = config.value(QLatin1String("register_catalog"));
    if (!m_catalogRegistered && !registered.isUndefined() && !registered.toVariant().toBool()) {
        registerCatalogThenLoad(gen);
        return;
    }
    fetchCatalogPage(0, {}, gen);
}

void BusinessTools::failCatalogLoad(const QString& message) {
    m_loading = false;
    notice(message);
    emit dataChanged();
}

void BusinessTools::registerCatalogThenLoad(quint64 gen) {
    if (!session()) return;
    m_catalogRegisterTried = true;
    QPointer<BusinessTools> self(this);
    const quint64 sessionGen = m_generation;
    session()->registerCatalog(true, [self, sessionGen, gen](bool ok, const QJsonValue&, const QString& err, int code) {
        if (!self || gen != self->m_catalogLoadGen || self->m_generation != sessionGen) return;
        if (!ok) {
            if (code == kCatalogRegisterUnavailableErr) {
                self->failCatalogLoad(self->t("Tính năng hiện đang không khả dụng, vui lòng thử lại sau.",
                                               "This feature is not available right now, please retry later."));
            } else {
                self->failCatalogLoad(self->err(err, code));
            }
            return;
        }
        self->m_catalogRegistered = true;
        self->fetchCatalogPage(0, {}, gen);
    });
}

void BusinessTools::fetchCatalogPage(int page, QVariantList collected, quint64 gen) {
    if (!session()) return;
    QPointer<BusinessTools> self(this);
    const quint64 sessionGen = m_generation;
    session()->fetchCatalogList(page, kCatalogPageLimit,
        [self, sessionGen, page, collected, gen](bool ok, const QJsonValue& data, const QString& err, int code) mutable {
        if (!self || gen != self->m_catalogLoadGen || self->m_generation != sessionGen) return;
        if (!ok) {
            if (page > 0 && !collected.isEmpty()) {
                self->applyCatalogs(collected);
                return;
            }
            if (code == kCatalogNotRegisteredErr && !self->m_catalogRegisterTried) {
                self->registerCatalogThenLoad(gen);
                return;
            }
            if (code == kCatalogBusyErr && !self->m_catalogBusyRetried) {
                self->m_catalogBusyRetried = true;
                self->fetchCatalogPage(0, {}, gen);
                return;
            }
            self->failCatalogLoad(self->err(err, code));
            return;
        }
        const QJsonObject obj = data.toObject();
        QSet<QString> seen;
        for (const QVariant& c : std::as_const(collected)) seen.insert(c.toMap().value(QStringLiteral("id")).toString());
        const QJsonArray items = obj.value(QLatin1String("items")).toArray();
        for (const QJsonValue& v : items) {
            const QJsonObject c = v.toObject();
            const QString id = idOf(c.value(QLatin1String("id")));
            if (id.isEmpty() || seen.contains(id)) continue;
            seen.insert(id);
            collected.append(QVariantMap{
                {"id", id},
                {"name", c.value(QLatin1String("name")).toString()},
                {"isDefault", c.value(QLatin1String("isDefault")).toBool()},
                {"totalProduct", c.value(QLatin1String("totalProduct")).toVariant().toInt()},
                {"path", c.value(QLatin1String("path")).toString()}
            });
        }
        const bool hasMore = obj.value(QLatin1String("has_more")).toVariant().toInt() != 0;
        if (hasMore && !items.isEmpty() && page + 1 < kMaxCatalogPages) {
            self->fetchCatalogPage(page + 1, std::move(collected), gen);
            return;
        }
        self->applyCatalogs(collected);
    });
}

void BusinessTools::applyCatalogs(const QVariantList& cats) {
    m_catalogs.resize(this, cats.size());
    for (qsizetype i = 0; i < cats.size(); ++i) m_catalogs[i]->apply(cats.at(i).toMap());
    QString nextSelected = m_selectedCatalogId;
    bool selectedFound = false;
    for (const QVariant& c : cats) {
        if (c.toMap().value(QStringLiteral("id")).toString() == nextSelected) {
            selectedFound = true;
            break;
        }
    }
    if (!selectedFound) nextSelected = cats.isEmpty() ? QString() : cats.first().toMap().value(QStringLiteral("id")).toString();
    m_selectedCatalogId = nextSelected;
    if (nextSelected.isEmpty()) {
        m_products.clear();
        m_loading = false;
        emit dataChanged();
        return;
    }
    selectCatalog(nextSelected);
}

void BusinessTools::applyProducts(const QVariantList& items, const QString& catalogId) {
    m_products.resize(this, items.size());
    for (qsizetype i = 0; i < items.size(); ++i) m_products[i]->apply(items.at(i).toMap(), catalogId);
    emit selectionChanged();
}

void BusinessTools::selectCatalog(const QString& catalogId) {
    clearProductSelection();
    m_selectedCatalogId = catalogId;
    if (catalogId.isEmpty() || !session()) {
        m_products.clear();
        m_loading = false;
        emit dataChanged();
        return;
    }
    m_loading = true;
    emit dataChanged();
    fetchProductPage(catalogId, 0, QString(), {});
}

void BusinessTools::fetchProductPage(const QString& catalogId, int page, const QString& lastProductId,
                                     QVariantList collected) {
    if (!session()) return;
    QPointer<BusinessTools> self(this);
    const quint64 sessionGen = m_generation;
    session()->fetchProductCatalogList(catalogId, page, kProductPageLimit, lastProductId,
        [self, sessionGen, catalogId, page, collected](bool ok, const QJsonValue& data, const QString& err, int code) mutable {
        if (!self || self->m_generation != sessionGen || self->m_selectedCatalogId != catalogId) return;
        if (!ok) {
            self->m_loading = false;
            if (page > 0) self->applyProducts(collected, catalogId);
            else self->notice(self->err(err, code));
            emit self->dataChanged();
            return;
        }
        const QJsonObject obj = data.toObject();
        QSet<QString> seen;
        for (const QVariant& p : std::as_const(collected)) seen.insert(p.toMap().value(QStringLiteral("productId")).toString());
        const QJsonArray items = obj.value(QLatin1String("items")).toArray();
        QString firstId;
        for (const QJsonValue& v : items) {
            const QJsonObject p = v.toObject();
            const QString pid = idOf(p.value(QLatin1String("product_id")));
            if (pid.isEmpty()) continue;
            if (firstId.isEmpty()) firstId = pid;
            if (seen.contains(pid)) continue;
            seen.insert(pid);
            QStringList photos;
            for (const QJsonValue& ph : p.value(QLatin1String("product_photos")).toArray()) {
                const QString u = ph.toString();
                if (!u.isEmpty()) photos.append(u);
            }
            const QString currency = p.value(QLatin1String("currency_unit")).toString(QStringLiteral("₫"));
            const QString price = p.value(QLatin1String("price")).toVariant().toString();
            collected.append(QVariantMap{
                {"productId", pid},
                {"catalogId", idOf(p.value(QLatin1String("catalog_id")))},
                {"name", p.value(QLatin1String("product_name")).toString()},
                {"price", price},
                {"currency", currency},
                {"description", p.value(QLatin1String("description")).toString()},
                {"path", p.value(QLatin1String("path")).toString()},
                {"photos", photos},
                {"createTime", p.value(QLatin1String("create_time")).toVariant().toLongLong()}
            });
        }
        const bool hasMore = obj.value(QLatin1String("has_more")).toVariant().toInt() != 0;
        if (hasMore && !firstId.isEmpty() && page + 1 < kMaxCatalogPages) {
            self->fetchProductPage(catalogId, page + 1, firstId, std::move(collected));
            return;
        }
        self->m_loading = false;
        self->applyProducts(collected, catalogId);
        emit self->dataChanged();
    });
}

void BusinessTools::createCatalog(const QString& name) {
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || !session()) return;
    if (!checkCanCreateCatalog()) return;
    if (trimmed.size() > limitCatalogName()) {
        notice(t("Bạn đã nhập quá số kí tự cho phép", "Exceed character limit"));
        return;
    }
    session()->createCatalog(trimmed, onSuccess([this](const QJsonValue& data) {
        const QString createdId = idOf(data.toObject().value(QLatin1String("item")).toObject().value(QLatin1String("id")));
        if (!createdId.isEmpty()) m_selectedCatalogId = createdId;
        notice(t("Đã tạo danh mục sản phẩm", "Catalog created"));
        loadCatalogs();
    }));
}

void BusinessTools::deleteCatalog(const QString& catalogId) {
    if (catalogId.isEmpty() || !session()) return;
    if (!checkCanDeleteCatalog()) return;
    session()->deleteCatalog(catalogId, onSuccess([this, catalogId](const QJsonValue&) {
        if (m_selectedCatalogId == catalogId) m_selectedCatalogId.clear();
        notice(t("Đã xóa danh mục", "Catalog deleted"));
        loadCatalogs();
    }));
}

BusinessTools::ApiReply BusinessTools::onSuccess(std::function<void(const QJsonValue&)> done) {
    return [self = QPointer<BusinessTools>(this), sessionGen = m_generation, done = std::move(done)](
               bool ok, const QJsonValue& data, const QString& error, int code) {
        if (!self || self->m_generation != sessionGen) return;
        if (!ok) {
            self->notice(self->err(error, code));
            return;
        }
        done(data);
    };
}

void BusinessTools::saveProduct(const QString& catalogId, const QStringList& photos, const QString& savedVi,
                                const QString& savedEn, ProductSave save) {
    clearProductForm();
    setSavingProduct(true);
    QPointer<BusinessTools> self(this);
    const quint64 sessionGen = m_generation;
    resolveProductPhotos(photos, [self, sessionGen, catalogId, savedVi, savedEn, save = std::move(save)](
                                     bool ok, const QStringList& urls, const QString& err, int code) {
        if (!self || self->m_generation != sessionGen) return;
        if (!ok || !self->session()) {
            self->setSavingProduct(false);
            self->notice(self->err(err, code));
            return;
        }
        save(self->session(), urls,
             [self, sessionGen, catalogId, savedVi, savedEn](bool saved, const QJsonValue&, const QString& saveErr, int saveCode) {
                 if (!self || self->m_generation != sessionGen) return;
                 self->setSavingProduct(false);
                 if (!saved) {
                     self->notice(self->err(saveErr, saveCode));
                     return;
                 }
                 self->notice(self->t(savedVi, savedEn));
                 self->selectCatalog(catalogId);
             });
    });
}

bool BusinessTools::createProduct(const QString& catalogId, const QString& name,
                                  const QString& price, const QString& description) {
    const QString cid = catalogId.isEmpty() ? m_selectedCatalogId : catalogId;
    if (cid.isEmpty() || name.trimmed().isEmpty() || !session() || m_savingProduct) return false;
    if (!checkCanCreateProduct(cid)) return false;
    const QString n = name.trimmed();
    const QString p = price.trimmed();
    const QString d = description.trimmed();
    if (!productFieldsValid(n, p, d)) return false;
    const QStringList photos = m_formOpen && m_formProductId.isEmpty() ? m_formPhotos : QStringList();
    saveProduct(cid, photos, "Đã thêm sản phẩm vào danh mục", "Product added to catalog",
                [cid, n, p, d](ZaloSession* target, const QStringList& urls, ApiReply done) {
                    target->createProductCatalog(cid, n, p, d, urls, std::move(done));
                });
    return true;
}

bool BusinessTools::updateProduct(const QString& catalogId, const QString& productId,
                                  const QString& name, const QString& price,
                                  const QString& description, qint64 createTime) {
    const QString cid = catalogId.isEmpty() ? m_selectedCatalogId : catalogId;
    if (cid.isEmpty() || productId.isEmpty() || name.trimmed().isEmpty() || !session() || m_savingProduct) return false;
    const QString n = name.trimmed();
    const QString p = price.trimmed();
    const QString d = description.trimmed();
    if (!productFieldsValid(n, p, d)) return false;
    QStringList photos;
    if (m_formOpen && m_formProductId == productId) {
        photos = m_formPhotos;
    } else {
        for (const Views::BusinessProductView* item : m_products.active) {
            if (item->productId() == productId) {
                photos = item->photos();
                break;
            }
        }
    }
    saveProduct(cid, photos, "Đã cập nhật sản phẩm", "Product updated",
                [cid, productId, n, p, d, createTime](ZaloSession* target, const QStringList& urls, ApiReply done) {
                    target->updateProductCatalog(cid, productId, n, p, d, urls, createTime, std::move(done));
                });
    return true;
}

void BusinessTools::deleteProduct(const QString& catalogId, const QString& productId) {
    deleteProducts(catalogId, {productId});
}

void BusinessTools::deleteProducts(const QString& catalogId, const QStringList& productIds) {
    const QString cid = catalogId.isEmpty() ? m_selectedCatalogId : catalogId;
    QStringList ids;
    for (const QString& id : productIds) {
        if (!id.isEmpty() && !ids.contains(id)) ids.append(id);
    }
    if (cid.isEmpty() || ids.isEmpty() || !session()) return;
    const int count = int(ids.size());
    session()->deleteProductCatalog(cid, ids, onSuccess([this, cid, count](const QJsonValue&) {
        notice(count == 1 ? t("Đã xóa sản phẩm", "Product deleted")
                          : t("Đã xóa %1 sản phẩm", "Deleted %1 products").arg(count));
        selectCatalog(cid);
    }));
}

void BusinessTools::deleteSelectedProducts() {
    QStringList ids;
    for (const Views::BusinessProductView* item : m_products.active) {
        if (item->selected()) ids.append(item->productId());
    }
    deleteProducts(m_selectedCatalogId, ids);
}

void BusinessTools::loadAutoReplies() {
    if (!session()) return;
    m_loading = true;
    emit dataChanged();
    QPointer<BusinessTools> self(this);
    const quint64 sessionGen = m_generation;
    session()->fetchAutoReplyList(language(), [self, sessionGen](bool ok, const QJsonValue& data, const QString& err, int code) {
        if (!self || self->m_generation != sessionGen) return;
        self->m_loading = false;
        if (!ok) {
            self->notice(self->err(err, code));
            emit self->dataChanged();
            return;
        }
        QVariantList rules;
        const QJsonArray items = data.toObject().value(QLatin1String("item")).toArray();
        for (const QJsonValue& v : items) {
            const QJsonObject r = v.toObject();
            rules.append(QVariantMap{
                {"id", r.value(QLatin1String("id")).toVariant().toLongLong()},
                {"content", r.value(QLatin1String("content")).toString()},
                {"enable", r.value(QLatin1String("enable")).toBool()},
                {"scope", r.value(QLatin1String("scope")).toInt()},
                {"startTime", r.value(QLatin1String("startTime")).toVariant().toLongLong()},
                {"endTime", r.value(QLatin1String("endTime")).toVariant().toLongLong()},
                {"uids", r.value(QLatin1String("uids")).toVariant().toStringList()}
            });
        }
        self->applyAutoReplies(rules);
        emit self->dataChanged();
    });
}

void BusinessTools::applyAutoReplies(const QVariantList& rules) {
    const bool en = english();
    m_autoReplies.resize(this, rules.size());
    for (qsizetype i = 0; i < rules.size(); ++i) m_autoReplies[i]->apply(rules.at(i).toMap(), en);
}

BusinessTools::ApiReply BusinessTools::autoReplyChanged(const QString& vi, const QString& en) {
    return onSuccess([this, vi, en](const QJsonValue&) {
        notice(t(vi, en));
        loadAutoReplies();
    });
}

void BusinessTools::createAutoReply(const QString& content, bool enable, int scope,
                                    bool allDay, int startMinute, int endMinute) {
    const QString trimmed = content.trimmed();
    if (trimmed.isEmpty() || (scope != 0 && scope != 1) || !session()) return;
    if (!autoReplyRangeValid(allDay, startMinute, endMinute)) return;
    const QPair<qint64, qint64> window =
        autoReplyWindow(allDay, startMinute, endMinute, QDateTime::currentDateTime());
    session()->createAutoReply(
        language(), trimmed, enable, window.first, window.second, scope, {},
        autoReplyChanged("Đã tạo cấu hình trả lời tự động", "Auto reply created"));
}

void BusinessTools::updateAutoReply(qint64 id, const QString& content, bool enable, int scope,
                                    bool allDay, int startMinute, int endMinute) {
    const QString trimmed = content.trimmed();
    if (id <= 0 || trimmed.isEmpty() || !session()) return;
    QStringList uids;
    int currentScope = -1;
    for (const Views::BusinessAutoReplyView* rule : m_autoReplies.active) {
        if (rule->ruleId() == id) {
            uids = rule->uids();
            currentScope = rule->scope();
            break;
        }
    }
    if (scope != 0 && scope != 1 && scope != currentScope) return;
    if (!autoReplyRangeValid(allDay, startMinute, endMinute)) return;
    const QPair<qint64, qint64> window =
        autoReplyWindow(allDay, startMinute, endMinute, QDateTime::currentDateTime());
    session()->updateAutoReply(
        language(), id, trimmed, enable, window.first, window.second, scope, uids,
        autoReplyChanged("Đã cập nhật cấu hình trả lời tự động", "Auto reply updated"));
}

void BusinessTools::saveAutoReply(Views::BusinessAutoReplyDraft* draft, const QString& content, bool enable,
                                  int scopeIndex, bool allDay, int startMinute, int endMinute) {
    if (!draft) return;
    const int scope = draft->scopeFor(scopeIndex);
    if (draft->editing()) updateAutoReply(draft->ruleId(), content, enable, scope, allDay, startMinute, endMinute);
    else createAutoReply(content, enable, scope, allDay, startMinute, endMinute);
}

void BusinessTools::deleteAutoReply(qint64 id) {
    if (id <= 0 || !session()) return;
    session()->deleteAutoReply(language(), id,
                               autoReplyChanged("Đã xóa cấu hình trả lời tự động", "Auto reply deleted"));
}

}
