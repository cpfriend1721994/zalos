#pragma once

#include "platform/qr_image_provider.h"
#include "views/view_list_pool.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include "network/bank_catalog.h"
#include "network/bank_directory.h"

namespace Zalos::Core::Views {

class QrCodeView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY changed FINAL)
    Q_PROPERTY(int size READ size NOTIFY changed FINAL)
    Q_PROPERTY(QList<bool> modules READ modules NOTIFY changed FINAL)
    Q_PROPERTY(QString imageUrl READ imageUrl NOTIFY changed FINAL)

public:
    explicit QrCodeView(QObject* parent = nullptr);
    QString text() const { return m_text; }
    void setText(const QString& text);
    int size() const { return m_size; }
    QList<bool> modules() const { return m_modules; }
    QString imageUrl() const { return m_imageUrl; }
    void setBrandStyle();
    void setImage(const QImage& image);

signals:
    void changed();

private:
    void render();
    QString m_text;
    int m_size{0};
    QList<bool> m_modules;
    QString m_imageUrl;
    Platform::QrImageProvider::Style m_style{Platform::QrImageProvider::Style::Plain};
};

class BankQrView : public QrCodeView {
    Q_OBJECT
    Q_PROPERTY(int bin READ bin WRITE setBin FINAL)
    Q_PROPERTY(QString account READ account WRITE setAccount FINAL)
    Q_PROPERTY(QString holder READ holder WRITE setHolder FINAL)

public:
    explicit BankQrView(QObject* parent = nullptr);
    int bin() const { return m_bin; }
    void setBin(int bin);
    QString account() const { return m_account; }
    void setAccount(const QString& account);
    QString holder() const { return m_holder; }
    void setHolder(const QString& holder);

private:
    void refresh();
    int m_bin{0};
    QString m_account;
    QString m_holder;
};

class BankHintView : public QObject {
    Q_OBJECT
    Q_PROPERTY(int bin READ bin NOTIFY changed FINAL)
    Q_PROPERTY(QString bankName READ bankName NOTIFY changed FINAL)
    Q_PROPERTY(QString accountNumber READ accountNumber NOTIFY changed FINAL)
    Q_PROPERTY(QString holderName READ holderName NOTIFY changed FINAL)

public:
    explicit BankHintView(QObject* parent = nullptr);
    void apply(const Network::BankCatalog::BankHint& hint);
    int bin() const { return m_bin; }
    QString bankName() const { return m_bankName; }
    QString accountNumber() const { return m_accountNumber; }
    QString holderName() const { return m_holderName; }

signals:
    void changed();

private:
    int m_bin{0};
    QString m_bankName;
    QString m_accountNumber;
    QString m_holderName;
};

class BankHintsView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY changed FINAL)
    Q_PROPERTY(Zalos::Core::Network::BankDirectory* directory READ directory WRITE setDirectory NOTIFY changed FINAL)
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)
    Q_PROPERTY(Zalos::Core::Views::BankHintView* first READ first NOTIFY changed FINAL)

public:
    explicit BankHintsView(QObject* parent = nullptr);
    QString text() const { return m_text; }
    void setText(const QString& text);
    Network::BankDirectory* directory() const { return m_directory; }
    void setDirectory(Network::BankDirectory* directory);
    int count() const { return static_cast<int>(m_hints.size()); }
    BankHintView* first() const { return m_hints.value(0); }

signals:
    void changed();

private:
    void refresh();
    QString m_text;
    Network::BankDirectory* m_directory{nullptr};
    PooledList<BankHintView> m_hints;
};

class BankRowView : public QObject {
    Q_OBJECT
    Q_PROPERTY(int bin READ bin NOTIFY changed FINAL)
    Q_PROPERTY(QString shortName READ shortName NOTIFY changed FINAL)

public:
    explicit BankRowView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    int bin() const { return m_bin; }
    QString shortName() const { return m_shortName; }

signals:
    void changed();

private:
    int m_bin{0};
    QString m_shortName;
};

class BankSearchView : public QObject {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Network::BankDirectory* directory READ directory WRITE setDirectory NOTIFY changed FINAL)
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY changed FINAL)
    Q_PROPERTY(int limit READ limit WRITE setLimit NOTIFY changed FINAL)
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)

public:
    explicit BankSearchView(QObject* parent = nullptr);
    Network::BankDirectory* directory() const { return m_directory; }
    void setDirectory(Network::BankDirectory* directory);
    QString query() const { return m_query; }
    void setQuery(const QString& query);
    int limit() const { return m_limit; }
    void setLimit(int limit);
    int count() const { return static_cast<int>(m_rows.size()); }
    Q_INVOKABLE Zalos::Core::Views::BankRowView* at(int index) const { return m_rows.value(index); }

signals:
    void changed();

private:
    void refresh();
    Network::BankDirectory* m_directory{nullptr};
    QString m_query;
    int m_limit{8};
    PooledList<BankRowView> m_rows;
};

class BankAccountView : public QObject {
    Q_OBJECT
    Q_PROPERTY(int accountId READ accountId NOTIFY changed FINAL)
    Q_PROPERTY(int bin READ bin NOTIFY changed FINAL)
    Q_PROPERTY(QString bankName READ bankName NOTIFY changed FINAL)
    Q_PROPERTY(QString numAccBank READ numAccBank NOTIFY changed FINAL)
    Q_PROPERTY(QString nameAccBank READ nameAccBank NOTIFY changed FINAL)
    Q_PROPERTY(bool isDefault READ isDefault NOTIFY changed FINAL)

public:
    explicit BankAccountView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    int accountId() const { return m_accountId; }
    int bin() const { return m_bin; }
    QString bankName() const { return m_bankName; }
    QString numAccBank() const { return m_numAccBank; }
    QString nameAccBank() const { return m_nameAccBank; }
    bool isDefault() const { return m_isDefault; }

signals:
    void changed();

private:
    int m_accountId{0};
    int m_bin{0};
    QString m_bankName;
    QString m_numAccBank;
    QString m_nameAccBank;
    bool m_isDefault{false};
};

class BankAccountListView : public QObject {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)

public:
    explicit BankAccountListView(QObject* parent = nullptr);
    void apply(const QVariantList& accounts);
    int count() const { return static_cast<int>(m_accounts.size()); }
    Q_INVOKABLE Zalos::Core::Views::BankAccountView* at(int index) const { return m_accounts.value(index); }

signals:
    void changed();

private:
    PooledList<BankAccountView> m_accounts;
};

}
