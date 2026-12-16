#pragma once

#include <QtQml/qqmlregistration.h>

#include <QDateTime>
#include <QObject>
#include <QPair>
#include <QQmlListProperty>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

#include "service_hooks.h"
#include "views/business_views.h"
#include "views/view_list_pool.h"

namespace Zalos::Core::Platform {
class UiState;
}

namespace Zalos::Core::Network {

class ZaloSession;

class BusinessTools : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QString tab READ tab WRITE setTab NOTIFY tabChanged FINAL)
    Q_PROPERTY(bool hasPackage READ hasPackage NOTIFY packageChanged FINAL)
    Q_PROPERTY(QString packageName READ packageName NOTIFY packageChanged FINAL)
    Q_PROPERTY(bool packageActive READ packageActive NOTIFY packageChanged FINAL)
    Q_PROPERTY(QString packageTitle READ packageTitle NOTIFY packageChanged FINAL)
    Q_PROPERTY(QString packageSubtitle READ packageSubtitle NOTIFY packageChanged FINAL)
    Q_PROPERTY(bool loading READ loading NOTIFY dataChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::BusinessProfileView* profileView READ profileView CONSTANT FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::BusinessCatalogView> catalogs READ catalogs NOTIFY dataChanged FINAL)
    Q_PROPERTY(int catalogCount READ catalogCount NOTIFY dataChanged FINAL)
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

public:
    struct Hooks : ServiceHooks {
        std::function<QString()> myUid;
        std::function<QString()> language;
    };

    BusinessTools(Hooks hooks, Platform::UiState* ui, QObject* parent = nullptr);

    QString tab() const { return m_tab; }
    void setTab(const QString& tab);
    bool hasPackage() const { return m_hasPackage; }
    QString packageName() const { return m_packageName; }
    bool packageActive() const;
    QString packageTitle() const;
    QString packageSubtitle() const;
    void setPackage(bool has, const QString& name);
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
    static QPair<qint64, qint64> autoReplyWindow(bool allDay, int startMinute, int endMinute, const QDateTime& now);

    Q_INVOKABLE void open();
    Q_INVOKABLE void openCatalog();
    Q_INVOKABLE void openAutoReply();
    Q_INVOKABLE void openPackage();
    Q_INVOKABLE void loadProfile();
    Q_INVOKABLE void loadCatalogs();
    Q_INVOKABLE void selectCatalog(const QString& catalogId);
    Q_INVOKABLE void createCatalog(const QString& name);
    Q_INVOKABLE void updateCatalog(const QString& catalogId, const QString& name);
    Q_INVOKABLE void deleteCatalog(const QString& catalogId);
    Q_INVOKABLE void createProduct(const QString& catalogId, const QString& name,
                                   const QString& price, const QString& description);
    Q_INVOKABLE void updateProduct(const QString& catalogId, const QString& productId,
                                   const QString& name, const QString& price,
                                   const QString& description, qint64 createTime);
    Q_INVOKABLE void deleteProduct(const QString& catalogId, const QString& productId);
    Q_INVOKABLE void deleteProducts(const QString& catalogId, const QStringList& productIds);
    Q_INVOKABLE void setProductSelected(const QString& productId, bool selected);
    Q_INVOKABLE void clearProductSelection();
    Q_INVOKABLE void deleteSelectedProducts();
    Q_INVOKABLE void loadAutoReplies();
    Q_INVOKABLE void createAutoReply(const QString& content, bool enable, int scope,
                                     bool allDay, int startMinute, int endMinute);
    Q_INVOKABLE void updateAutoReply(qint64 id, const QString& content, bool enable, int scope,
                                     bool allDay, int startMinute, int endMinute);
    Q_INVOKABLE void deleteAutoReply(qint64 id);

    void reset();

signals:
    void tabChanged();
    void packageChanged();
    void dataChanged();
    void selectionChanged();

private:
    ZaloSession* session() const;
    QString myUid() const;
    QString language() const;
    bool english() const;
    QString tr(const QString& vi, const QString& en) const;
    void notice(const QString& text) const;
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
};

}
