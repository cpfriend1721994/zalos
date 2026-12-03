#pragma once

#include <QtQml/qqmlregistration.h>

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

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
    Q_PROPERTY(bool loading READ loading NOTIFY dataChanged FINAL)
    Q_PROPERTY(QVariantMap profile READ profile NOTIFY dataChanged FINAL)
    Q_PROPERTY(QVariantList catalogs READ catalogs NOTIFY dataChanged FINAL)
    Q_PROPERTY(QString selectedCatalogId READ selectedCatalogId NOTIFY dataChanged FINAL)
    Q_PROPERTY(QVariantList products READ products NOTIFY dataChanged FINAL)
    Q_PROPERTY(QVariantList autoReplies READ autoReplies NOTIFY dataChanged FINAL)

public:
    struct Hooks {
        std::function<ZaloSession*()> session;
        std::function<QString()> myUid;
        std::function<QString()> language;
        std::function<void(const QString&)> notice;
        std::function<QString(const QString&, int)> friendlyError;
        std::function<QString(const QString&, const QString&)> tr;
    };

    BusinessTools(Hooks hooks, Platform::UiState* ui, QObject* parent = nullptr);

    QString tab() const { return m_tab; }
    void setTab(const QString& tab);
    bool hasPackage() const { return m_hasPackage; }
    QString packageName() const { return m_packageName; }
    void setPackage(bool has, const QString& name);
    bool loading() const { return m_loading; }
    QVariantMap profile() const { return m_profile; }
    QVariantList catalogs() const { return m_catalogs; }
    QString selectedCatalogId() const { return m_selectedCatalogId; }
    QVariantList products() const { return m_products; }
    QVariantList autoReplies() const { return m_autoReplies; }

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
    Q_INVOKABLE void loadAutoReplies();
    Q_INVOKABLE void createAutoReply(const QString& content, bool enable, int scope,
                                     qint64 startTime, qint64 endTime);
    Q_INVOKABLE void updateAutoReply(qint64 id, const QString& content, bool enable, int scope,
                                     qint64 startTime, qint64 endTime);
    Q_INVOKABLE void deleteAutoReply(qint64 id);

    void reset();

signals:
    void tabChanged();
    void packageChanged();
    void dataChanged();

private:
    ZaloSession* session() const;
    QString myUid() const;
    QString language() const;
    QString tr(const QString& vi, const QString& en) const;
    void notice(const QString& text) const;
    void showTab(const QString& tab);
    void loadForTab(const QString& tab);
    void fetchCatalogPage(int page, QVariantList collected, quint64 gen);
    void applyCatalogs(const QVariantList& cats);

    static constexpr int kCatalogPageLimit = 20;
    static constexpr int kMaxCatalogPages = 25;

    Hooks m_hooks;
    Platform::UiState* m_ui{nullptr};
    QString m_tab{QStringLiteral("profile")};
    bool m_hasPackage{false};
    QString m_packageName;
    bool m_loading{false};
    QVariantMap m_profile;
    QVariantList m_catalogs;
    QString m_selectedCatalogId;
    QVariantList m_products;
    QVariantList m_autoReplies;
    quint64 m_catalogLoadGen{0};
};

}
