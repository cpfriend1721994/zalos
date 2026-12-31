#pragma once

#include <QtQml/qqmlregistration.h>

#include <QDateTime>
#include <QJsonValue>
#include <QObject>
#include <QPair>
#include <QQmlListProperty>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

#include "session_service.h"
#include "views/business_views.h"
#include "views/view_list_pool.h"

namespace Zalos::Core::Platform {
class UiState;
}

namespace Zalos::Core::Network {

class ZaloSession;

class BusinessTools : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QString tab READ tab WRITE setTab NOTIFY tabChanged FINAL)
    Q_PROPERTY(bool packageActive READ packageActive NOTIFY packageChanged FINAL)
    Q_PROPERTY(QString packageTitle READ packageTitle NOTIFY packageChanged FINAL)
    Q_PROPERTY(QString packageSubtitle READ packageSubtitle NOTIFY packageChanged FINAL)
    Q_PROPERTY(bool loading READ loading NOTIFY dataChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::BusinessProfileView* profileView READ profileView CONSTANT FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::BusinessCatalogView> catalogs READ catalogs NOTIFY dataChanged FINAL)
    Q_PROPERTY(int catalogCount READ catalogCount NOTIFY dataChanged FINAL)
    Q_PROPERTY(QString catalogEmptyTitle READ catalogEmptyTitle NOTIFY dataChanged FINAL)
    Q_PROPERTY(QString catalogEmptyHint READ catalogEmptyHint NOTIFY dataChanged FINAL)
    Q_PROPERTY(bool catalogUnavailable READ catalogUnavailable NOTIFY dataChanged FINAL)
    Q_PROPERTY(QString selectedCatalogId READ selectedCatalogId NOTIFY dataChanged FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::BusinessProductView> products READ products NOTIFY dataChanged FINAL)
    Q_PROPERTY(int productCount READ productCount NOTIFY dataChanged FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::BusinessAutoReplyView> autoReplies READ autoReplies NOTIFY dataChanged FINAL)
    Q_PROPERTY(int autoReplyCount READ autoReplyCount NOTIFY dataChanged FINAL)
    Q_PROPERTY(QStringList autoReplyScopeLabels READ autoReplyScopeLabels NOTIFY dataChanged FINAL)
    Q_PROPERTY(QStringList autoReplyTimeLabels READ autoReplyTimeLabels CONSTANT FINAL)
    Q_PROPERTY(int autoReplyTimeStep READ autoReplyTimeStep CONSTANT FINAL)
    Q_PROPERTY(int selectedProductCount READ selectedProductCount NOTIFY selectionChanged FINAL)
    Q_PROPERTY(int limitProductName READ limitProductName NOTIFY dataChanged FINAL)
    Q_PROPERTY(int limitDescription READ limitDescription NOTIFY dataChanged FINAL)
    Q_PROPERTY(int limitCatalogName READ limitCatalogName NOTIFY dataChanged FINAL)
    Q_PROPERTY(int priceMaxLength READ priceMaxLength NOTIFY dataChanged FINAL)
    Q_PROPERTY(int limitPhotosPerProduct READ limitPhotosPerProduct NOTIFY dataChanged FINAL)
    Q_PROPERTY(int limitTotalCatalogs READ limitTotalCatalogs NOTIFY dataChanged FINAL)
    Q_PROPERTY(QStringList productFormPhotos READ productFormPhotos NOTIFY productFormChanged FINAL)
    Q_PROPERTY(int productFormPhotoCount READ productFormPhotoCount NOTIFY productFormChanged FINAL)
    Q_PROPERTY(bool canAddProductPhoto READ canAddProductPhoto NOTIFY productFormChanged FINAL)
    Q_PROPERTY(bool savingProduct READ savingProduct NOTIFY productFormChanged FINAL)

public:
    struct Hooks : ServiceHooks {
        std::function<QString()> myUid;
        std::function<QString()> language;
        std::function<void(const QString&)> copyText;
    };

    BusinessTools(Hooks hooks, Platform::UiState* ui, QObject* parent = nullptr);

    QString tab() const { return m_tab; }
    void setTab(const QString& tab);
    bool packageActive() const;
    QString packageTitle() const;
    QString packageSubtitle() const;
    void setPackage(bool has, const QString& name, int pkgId = 0);
    bool loading() const { return m_loading; }
    Views::BusinessProfileView* profileView() const { return m_profileView; }
    QQmlListProperty<Views::BusinessCatalogView> catalogs() { return m_catalogs.qmlProperty(this); }
    int catalogCount() const { return static_cast<int>(m_catalogs.size()); }
    bool catalogUnavailable() const { return m_catalogUnavailable; }
    QString selectedCatalogId() const { return m_selectedCatalogId; }
    QQmlListProperty<Views::BusinessProductView> products() { return m_products.qmlProperty(this); }
    int productCount() const { return static_cast<int>(m_products.size()); }
    QQmlListProperty<Views::BusinessAutoReplyView> autoReplies() { return m_autoReplies.qmlProperty(this); }
    int autoReplyCount() const { return static_cast<int>(m_autoReplies.size()); }
    QStringList autoReplyScopeLabels() const;
    QStringList autoReplyTimeLabels() const;
    int autoReplyTimeStep() const { return kAutoReplyTimeStep; }
    int selectedProductCount() const;
    int limitProductName() const;
    int limitDescription() const;
    int limitCatalogName() const;
    int limitPriceDigits() const;
    int priceMaxLength() const;
    int limitPhotosPerProduct() const;
    int limitProductsPerCatalog() const;
    int limitTotalProducts() const;
    int limitTotalCatalogs() const;
    qint64 limitPhotoSize() const;
    QStringList productFormPhotos() const { return m_formPhotos; }
    int productFormPhotoCount() const { return static_cast<int>(m_formPhotos.size()); }
    bool canAddProductPhoto() const { return m_formPhotos.size() < limitPhotosPerProduct(); }
    QString catalogEmptyTitle() const;
    QString catalogEmptyHint() const;
    bool savingProduct() const { return m_savingProduct; }
    static QPair<qint64, qint64> autoReplyWindow(bool allDay, int startMinute, int endMinute, const QDateTime& now);

    Q_INVOKABLE void open();
    Q_INVOKABLE void openCatalog();
    Q_INVOKABLE void openAutoReply();
    Q_INVOKABLE void openPackage();
    Q_INVOKABLE void loadProfile();
    Q_INVOKABLE void loadCatalogs();
    Q_INVOKABLE void selectCatalog(const QString& catalogId);
    Q_INVOKABLE void createCatalog(const QString& name);
    Q_INVOKABLE void deleteCatalog(const QString& catalogId);
    Q_INVOKABLE bool createProduct(const QString& catalogId, const QString& name,
                                   const QString& price, const QString& description);
    Q_INVOKABLE bool updateProduct(const QString& catalogId, const QString& productId,
                                   const QString& name, const QString& price,
                                   const QString& description, qint64 createTime);
    Q_INVOKABLE bool checkCanCreateCatalog();
    Q_INVOKABLE bool checkCanDeleteCatalog();
    Q_INVOKABLE bool checkCanCreateProduct(const QString& catalogId);
    Q_INVOKABLE void beginProductForm(const QString& productId);
    Q_INVOKABLE bool openProductForm(Zalos::Core::Views::BusinessProductDraft* draft, Zalos::Core::Views::BusinessProductView* product);
    Q_INVOKABLE bool submitProduct(Zalos::Core::Views::BusinessProductDraft* draft, const QString& name, const QString& price,
                                   const QString& description);
    Q_INVOKABLE bool addProductPhoto(const QString& fileUrl);
    Q_INVOKABLE void removeProductPhoto(int index);
    QString catalogShareLink(const QString& catalogId) const;
    Q_INVOKABLE void copyCatalogLink(const QString& catalogId);
    Q_INVOKABLE void deleteProduct(const QString& catalogId, const QString& productId);
    void deleteProducts(const QString& catalogId, const QStringList& productIds);
    Q_INVOKABLE void setProductSelected(const QString& productId, bool selected);
    Q_INVOKABLE void clearProductSelection();
    Q_INVOKABLE void deleteSelectedProducts();
    Q_INVOKABLE void loadAutoReplies();
    Q_INVOKABLE void createAutoReply(const QString& content, bool enable, int scope,
                                     bool allDay, int startMinute, int endMinute);
    Q_INVOKABLE void updateAutoReply(qint64 id, const QString& content, bool enable, int scope,
                                     bool allDay, int startMinute, int endMinute);
    Q_INVOKABLE void saveAutoReply(Zalos::Core::Views::BusinessAutoReplyDraft* draft, const QString& content, bool enable,
                                   int scopeIndex, bool allDay, int startMinute, int endMinute);
    Q_INVOKABLE void deleteAutoReply(qint64 id);

    void reset();
    void shrinkPools() {
        m_catalogs.shrink();
        m_products.shrink();
        m_autoReplies.shrink();
    }
    void retranslate();

signals:
    void tabChanged();
    void packageChanged();
    void dataChanged();
    void selectionChanged();
    void productFormChanged();
    void limitReached(const QString& title, const QString& message);

private:
    using ApiReply = std::function<void(bool, const QJsonValue&, const QString&, int)>;
    using ProductSave = std::function<void(ZaloSession* session, const QStringList& photoUrls, ApiReply done)>;

    QString myUid() const;
    QString language() const;
    bool english() const;
    void showTab(const QString& tab);
    void loadForTab(const QString& tab);
    void fetchCatalogPage(int page, QVariantList collected, quint64 gen);
    void registerCatalogThenLoad(quint64 gen);
    void fetchProductPage(const QString& catalogId, int page, const QString& lastProductId, QVariantList collected);
    void failCatalogLoad(const QString& message);
    void applyCatalogs(const QVariantList& cats);
    void applyProducts(const QVariantList& items, const QString& catalogId);
    void applyAutoReplies(const QVariantList& rules);
    bool autoReplyRangeValid(bool allDay, int startMinute, int endMinute) const;
    int currentPkgId() const;
    int catalogLimit(const QString& key, int fallback, bool packageOverride) const;
    int totalProductCount() const;
    bool productFieldsValid(const QString& name, const QString& price, const QString& description) const;
    void clearProductForm();
    void setSavingProduct(bool saving);
    void resolveProductPhotos(const QStringList& photos, std::function<void(bool, const QStringList&, const QString&, int)> done);
    void saveProduct(const QString& catalogId, const QStringList& photos, const QString& savedVi,
                     const QString& savedEn, ProductSave save);
    ApiReply onSuccess(std::function<void(const QJsonValue&)> done);
    ApiReply autoReplyChanged(const QString& vi, const QString& en);

    static constexpr int kCatalogPageLimit = 20;
    static constexpr int kMaxCatalogPages = 25;
    static constexpr int kProductPageLimit = 100;
    static constexpr int kCatalogNotRegisteredErr = 113;
    static constexpr int kCatalogBusyErr = 230;
    static constexpr int kCatalogRegisterUnavailableErr = 825;
    static constexpr int kAutoReplyTimeStep = 30;

    Hooks m_hooks;
    Platform::UiState* m_ui{nullptr};
    QString m_tab{QStringLiteral("profile")};
    QVariantMap m_profileData;
    bool m_hasPackage{false};
    QString m_packageName;
    bool m_loading{false};
    Views::BusinessProfileView* m_profileView{nullptr};
    Views::PooledList<Views::BusinessCatalogView> m_catalogs;
    QString m_selectedCatalogId;
    Views::PooledList<Views::BusinessProductView> m_products;
    Views::PooledList<Views::BusinessAutoReplyView> m_autoReplies;
    quint64 m_catalogLoadGen{0};
    bool m_catalogUnavailable{false};
    bool m_catalogRegistered{false};
    bool m_catalogRegisterTried{false};
    bool m_catalogBusyRetried{false};
    quint64 m_generation{0};
    int m_pkgId{0};
    QStringList m_formPhotos;
    QString m_formProductId;
    bool m_formOpen{false};
    bool m_savingProduct{false};
};

}
