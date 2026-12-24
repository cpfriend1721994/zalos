#pragma once

#include <QJsonArray>
#include <QVariantList>

#include "session_service.h"

Q_MOC_INCLUDE("views/bank_views.h")

namespace Zalos::Core::Views { class BankAccountListView; }

namespace Zalos::Core::Network {

class BankDirectory;

class BankAccounts : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(Zalos::Core::Views::BankAccountListView* list READ list CONSTANT FINAL)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged FINAL)

public:
    BankAccounts(const ServiceHooks& hooks, BankDirectory* directory, QObject* parent = nullptr);

    Zalos::Core::Views::BankAccountListView* list() const { return m_list; }
    bool loading() const { return m_requests > 0; }
    QString holderOf(int bin, const QString& accountNumber) const;
    void reset();

    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool contains(int bin, const QString& accountNumber, int excludeAccountId = 0) const;
    Q_INVOKABLE void create(int bin, const QString& accountNumber, const QString& holder);
    Q_INVOKABLE void update(int accountId, int bin, const QString& accountNumber, const QString& holder);
    Q_INVOKABLE void remove(int accountId, bool isDefault);
    Q_INVOKABLE int hintCount(const QString& text) const;

    void setAccountsForTesting(const QVariantList& accounts) { store(accounts); }

signals:
    void loadingChanged();
    void accountsChanged();

private:
    void beginRequest();
    void endRequest();
    void store(const QVariantList& accounts);
    QVariantList rowsFrom(const QJsonArray& accounts) const;
    bool rejectDuplicate(int bin, const QString& digits, int excludeAccountId) const;

    BankDirectory* m_directory;
    Zalos::Core::Views::BankAccountListView* m_list;
    int m_requests{0};
};

}
