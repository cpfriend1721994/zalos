#include "bank_accounts.h"

#include "bank_catalog.h"
#include "bank_directory.h"
#include "views/bank_views.h"
#include "zalo_client_internal.h"
#include "zalo_session.h"

#include <QJsonObject>
#include <QVariantMap>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {
constexpr int kAccountPage = 50;
}

BankAccounts::BankAccounts(const ServiceHooks& hooks, BankDirectory* directory, QObject* parent)
    : SessionService(hooks, parent), m_directory(directory), m_list(new Views::BankAccountListView(this)) {}

void BankAccounts::reset() {
    dropPendingReplies();
    m_requests = 0;
    m_list->apply(QVariantList{});
    emit loadingChanged();
}

void BankAccounts::beginRequest() {
    ++m_requests;
    emit loadingChanged();
}

void BankAccounts::endRequest() {
    --m_requests;
    emit loadingChanged();
}

void BankAccounts::store(const QVariantList& accounts) {
    m_list->apply(accounts);
    emit accountsChanged();
}

void BankAccounts::refresh() {
    ZaloSession* s = session();
    if (!s) return;
    s->fetchBankList(whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        if (ok) m_directory->setBanks(data.toObject().value(QStringLiteral("banks")).toArray());
    }));
    beginRequest();
    s->fetchBankAccounts(0, kAccountPage, whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        if (ok) store(rowsFrom(data.toObject().value(QStringLiteral("myBanks")).toArray()));
        endRequest();
    }));
}

QVariantList BankAccounts::rowsFrom(const QJsonArray& accounts) const {
    QVariantList rows;
    for (const QJsonValue& value : accounts) {
        const QJsonObject account = value.toObject();
        const int bin = account.value(QStringLiteral("bin")).toVariant().toInt();
        QString bankName = m_directory->shortName(bin);
        if (bankName.isEmpty()) bankName = account.value(QStringLiteral("bank_name")).toString();
        rows.append(QVariantMap{
            {QStringLiteral("accountId"), account.value(QStringLiteral("account_id")).toVariant().toInt()},
            {QStringLiteral("bin"), bin},
            {QStringLiteral("bankName"), bankName},
            {QStringLiteral("numAccBank"), account.value(QStringLiteral("bank_number")).toString()},
            {QStringLiteral("nameAccBank"), account.value(QStringLiteral("holder_name")).toString()},
            {QStringLiteral("isDefault"), account.value(QStringLiteral("is_default")).toBool(account.value(QStringLiteral("default")).toBool())},
        });
    }
    return rows;
}

bool BankAccounts::contains(int bin, const QString& accountNumber, int excludeAccountId) const {
    const QString digits = keepDigits(accountNumber);
    if (bin <= 0 || digits.isEmpty()) return false;
    for (int i = 0; i < m_list->count(); ++i) {
        const auto* acc = m_list->at(i);
        if (!acc) continue;
        if (excludeAccountId > 0 && acc->accountId() == excludeAccountId) continue;
        if (acc->bin() == bin && keepDigits(acc->numAccBank()) == digits) return true;
    }
    return false;
}

QString BankAccounts::holderOf(int bin, const QString& accountNumber) const {
    if (accountNumber.isEmpty()) return {};
    const QString targetDigits = keepDigits(accountNumber);
    if (targetDigits.isEmpty()) return {};
    if (bin > 0) {
        for (int i = 0; i < m_list->count(); ++i) {
            const auto* acc = m_list->at(i);
            if (!acc) continue;
            if (acc->bin() == bin && keepDigits(acc->numAccBank()) == targetDigits) {
                const QString holder = acc->nameAccBank().trimmed();
                if (!holder.isEmpty()) return holder;
            }
        }
        return {};
    }
    QString uniqueHolder;
    int matchCount = 0;
    for (int i = 0; i < m_list->count(); ++i) {
        const auto* acc = m_list->at(i);
        if (!acc || keepDigits(acc->numAccBank()) != targetDigits) continue;
        const QString holder = acc->nameAccBank().trimmed();
        if (holder.isEmpty()) continue;
        if (matchCount == 0) uniqueHolder = holder;
        ++matchCount;
        if (matchCount > 1) return {};
    }
    return matchCount == 1 ? uniqueHolder : QString();
}

bool BankAccounts::rejectDuplicate(int bin, const QString& digits, int excludeAccountId) const {
    if (!contains(bin, digits, excludeAccountId)) return false;
    notice(t("Tài khoản ngân hàng này đã tồn tại.", "This bank account already exists."));
    return true;
}

void BankAccounts::create(int bin, const QString& accountNumber, const QString& holder) {
    ZaloSession* s = session();
    const QString digits = keepDigits(accountNumber);
    if (!s || bin <= 0 || digits.isEmpty() || rejectDuplicate(bin, digits, 0)) return;
    beginRequest();
    s->createBankAccount(bin, digits, holder.trimmed(), whileCurrent([this](bool ok, const QJsonValue&, const QString& error, int code) {
        if (ok) {
            refresh();
            notice(t("Đã thêm tài khoản ngân hàng", "Bank account added"));
        } else {
            failNotice("Không thể thêm tài khoản: ", "Could not add account: ", error, code);
        }
        endRequest();
    }));
}

void BankAccounts::update(int accountId, int bin, const QString& accountNumber, const QString& holder) {
    ZaloSession* s = session();
    const QString digits = keepDigits(accountNumber);
    if (!s || accountId <= 0 || bin <= 0 || digits.isEmpty() || rejectDuplicate(bin, digits, accountId)) return;
    s->updateBankAccount(accountId, bin, digits, holder.trimmed(), whileCurrent([this](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) { failNotice("Không thể cập nhật tài khoản: ", "Could not update account: ", error, code); return; }
        refresh();
        notice(t("Đã cập nhật tài khoản ngân hàng", "Bank account updated"));
    }));
}

void BankAccounts::remove(int accountId, bool isDefault) {
    ZaloSession* s = session();
    if (!s || accountId <= 0) return;
    s->deleteBankAccount(accountId, isDefault, whileCurrent([this](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) { failNotice("Không thể xóa tài khoản: ", "Could not delete account: ", error, code); return; }
        refresh();
        notice(t("Đã xóa tài khoản ngân hàng", "Bank account deleted"));
    }));
}

int BankAccounts::hintCount(const QString& text) const {
    return int(BankCatalog::findHints(text, m_directory->banks()).size());
}

}
