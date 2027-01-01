#pragma once

#include "platform/qr_image_provider.h"
#include "views/view_list_pool.h"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include "network/bank_catalog.h"
#include "network/bank_directory.h"
#include "network/qr_encoder.h"

Q_MOC_INCLUDE("network/bank_accounts.h")

namespace Zalos::Core::Network { class BankAccounts; }

namespace Zalos::Core::Views {

class QrCodeView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY changed FINAL)
    Q_PROPERTY(int size READ size NOTIFY changed FINAL)
    Q_PROPERTY(QString imageUrl READ imageUrl NOTIFY changed FINAL)

public:
    explicit QrCodeView(QObject* parent = nullptr);
    QString text() const { return m_text; }
    void setText(const QString& text);
    int size() const { return m_size; }
    QString imageUrl() const { return m_imageUrl; }
    void setBrandStyle();
    void setImage(const QImage& image);
    void setCenterAvatar(const QImage& avatar);

signals:
    void changed();

protected:
    void configure(const QString& text, Network::QrEncoder::Ecc ecc, const QImage& badge, const QString& badgeKey);

private:
    void render();
    QString m_text;
    int m_size{0};
    QString m_imageUrl;
    Platform::QrImageProvider::Style m_style{Platform::QrImageProvider::Style::Plain};
    Platform::QrImageProvider::BadgeShape m_badgeShape{Platform::QrImageProvider::BadgeShape::Pill};
    Network::QrEncoder::Ecc m_ecc{Network::QrEncoder::Ecc::Medium};
    QImage m_badge;
    QString m_badgeKey;
    QImage m_rawImage;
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
    void applyHint(const Network::BankCatalog::BankHint& hint);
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
    void shrinkPools();

signals:
    void changed();

private:
    PooledList<BankAccountView> m_accounts;
};

class BankNoteView : public QObject {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Network::BankDirectory* directory READ directory WRITE setDirectory NOTIFY changed FINAL)
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY changed FINAL)
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)

public:
    explicit BankNoteView(QObject* parent = nullptr);
    Network::BankDirectory* directory() const { return m_directory; }
    void setDirectory(Network::BankDirectory* directory);
    QString text() const { return m_text; }
    void setText(const QString& text);
    int count() const { return static_cast<int>(m_accounts.size()); }
    Q_INVOKABLE Zalos::Core::Views::BankAccountView* at(int index) const { return m_accounts.value(index); }

signals:
    void changed();

private:
    void refresh();
    Network::BankDirectory* m_directory{nullptr};
    QString m_text;
    PooledList<BankAccountView> m_accounts;
};

class BankAccountDraft : public QObject {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Network::BankAccounts* accounts READ accounts WRITE setAccounts NOTIFY changed FINAL)
    Q_PROPERTY(Zalos::Core::Network::BankDirectory* directory READ directory WRITE setDirectory NOTIFY changed FINAL)
    Q_PROPERTY(QString pasteText READ pasteText WRITE setPasteText NOTIFY changed FINAL)
    Q_PROPERTY(QString bankQuery READ bankQuery WRITE setBankQuery NOTIFY changed FINAL)
    Q_PROPERTY(QString number READ number WRITE setNumber NOTIFY changed FINAL)
    Q_PROPERTY(QString holder READ holder WRITE setHolder NOTIFY changed FINAL)
    Q_PROPERTY(int bin READ bin NOTIFY changed FINAL)
    Q_PROPERTY(int qrBin READ qrBin NOTIFY changed FINAL)
    Q_PROPERTY(QString bankName READ bankName NOTIFY changed FINAL)
    Q_PROPERTY(bool editing READ editing NOTIFY changed FINAL)
    Q_PROPERTY(bool hintFound READ hintFound NOTIFY changed FINAL)
    Q_PROPERTY(bool hintMissed READ hintMissed NOTIFY changed FINAL)
    Q_PROPERTY(QString hintBank READ hintBank NOTIFY changed FINAL)
    Q_PROPERTY(QString hintNumber READ hintNumber NOTIFY changed FINAL)
    Q_PROPERTY(bool duplicate READ duplicate NOTIFY changed FINAL)
    Q_PROPERTY(bool canSave READ canSave NOTIFY changed FINAL)

public:
    explicit BankAccountDraft(QObject* parent = nullptr);
    Network::BankAccounts* accounts() const { return m_accounts; }
    void setAccounts(Network::BankAccounts* accounts);
    Network::BankDirectory* directory() const { return m_directory; }
    void setDirectory(Network::BankDirectory* directory);
    QString pasteText() const { return m_fields.pasteText; }
    void setPasteText(const QString& text);
    QString bankQuery() const { return m_fields.bankQuery; }
    void setBankQuery(const QString& query);
    QString number() const { return m_fields.number; }
    void setNumber(const QString& number);
    QString holder() const { return m_fields.holder; }
    void setHolder(const QString& holder);
    int bin() const { return m_fields.bin; }
    int qrBin() const;
    QString bankName() const { return m_fields.bankName; }
    bool editing() const { return m_fields.accountId > 0; }
    bool hintFound() const { return m_fields.hintFound; }
    bool hintMissed() const { return m_fields.hintMissed; }
    QString hintBank() const { return m_fields.hintBank; }
    QString hintNumber() const { return m_fields.hintNumber; }
    bool duplicate() const;
    bool canSave() const;

    Q_INVOKABLE void clear();
    Q_INVOKABLE void prefill(const QString& text);
    Q_INVOKABLE void edit(Zalos::Core::Views::BankAccountView* account);
    Q_INVOKABLE void selectBank(int bin, const QString& name);
    Q_INVOKABLE void clearBank();
    Q_INVOKABLE bool submit();

signals:
    void changed();
    void refilled();

private:
    struct Fields {
        int accountId{0};
        int bin{0};
        QString bankName;
        QString number;
        QString holder;
        QString pasteText;
        QString hintText;
        QString bankQuery;
        QString hintBank;
        QString hintNumber;
        bool hintFound{false};
        bool hintMissed{false};
    };

    QList<Network::BankCatalog::BankHint> hintsIn(const QString& text) const;
    void applyHint(const Network::BankCatalog::BankHint& hint);
    void readHints();
    void onDirectoryChanged();
    void publishRefill();

    Network::BankAccounts* m_accounts{nullptr};
    Network::BankDirectory* m_directory{nullptr};
    Fields m_fields;
};

}
