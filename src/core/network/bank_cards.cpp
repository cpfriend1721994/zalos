#include "bank_cards.h"

#include "bank_accounts.h"
#include "bank_card_json.h"
#include "bank_catalog.h"
#include "bank_directory.h"
#include "base/url_policy.h"
#include "models/conversation_model.h"
#include "offline/offline_store.h"
#include "profile_json.h"
#include "views/bank_views.h"
#include "zalo_session.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QUrl>
#include <QVariantMap>

#include <utility>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {

QString bankCardText(const QString& bankName, const QString& accountNumber) {
    if (bankName.isEmpty() || accountNumber.isEmpty()) return accountNumber;
    return QStringLiteral("%1 · %2").arg(bankName, accountNumber);
}

BankCardFields bankCardOf(const Models::MessageItem& item) {
    const QVariantMap& ex = item.extra();
    return {ex.value(QStringLiteral("binBank")).toInt(), ex.value(QStringLiteral("bankName")).toString(),
            ex.value(QStringLiteral("accountNumber")).toString(),
            ex.value(QStringLiteral("accountHolder")).toString()};
}

}

BankCards::BankCards(Hooks hooks, BankAccounts* accounts, BankDirectory* directory, Models::MessageModel* messages,
                     Models::ConversationModel* conversations, Offline::ZaloOfflineStore* store, QObject* parent)
    : SessionService(hooks, parent), m_hooks(std::move(hooks)), m_accounts(accounts), m_directory(directory),
      m_messages(messages), m_conversations(conversations), m_store(store) {
    connect(m_accounts, &BankAccounts::accountsChanged, this, &BankCards::backfillHolders);
}

void BankCards::reset() {
    dropPendingReplies();
    m_fetching.clear();
    m_resolved.clear();
}

QJsonObject BankCards::remember(const QString& convId, const Models::MessageItem& item, const QJsonObject& raw,
                                const BankCardFields& card) const {
    const QJsonObject patched = embedBankCardInRaw(raw, item.id, item.cliMsgId, convId, item.ts, card.binBank, card.bankName,
                                                   card.accountNumber, card.accountHolder);
    m_hooks.rememberRaw(item.id, patched);
    return patched;
}

void BankCards::save(const QString& convId, const Models::MessageItem& item, const QJsonObject& raw,
                     const BankCardFields& card) const {
    if (item.id.isEmpty() || !m_hooks.cacheUsable()) return;
    m_store->saveMessage(convId, item, remember(convId, item, raw, card), m_hooks.isGroup(convId));
}

bool BankCards::fillHolder(Models::MessageItem* item) const {
    const BankCardFields card = bankCardOf(*item);
    if (!card.accountHolder.isEmpty()) return false;
    const QString holder = m_accounts->holderOf(card.binBank, card.accountNumber);
    if (holder.isEmpty()) return false;
    item->insertExtra(QStringLiteral("accountHolder"), holder);
    item->insertExtra(QStringLiteral("desc"), holder);
    return true;
}

void BankCards::sendBankCard(int binBank, const QString& numAccBank, const QString& nameAccBank) {
    ZaloSession* s = session();
    const QString convId = m_hooks.currentConversation();
    const QString accountNumber = keepDigits(numAccBank);
    if (!s || convId.isEmpty() || binBank <= 0 || accountNumber.isEmpty()) return;
    const BankCardFields card{binBank, m_directory->shortName(binBank), accountNumber, nameAccBank.trimmed().toUpper()};
    Models::MessageItem local = m_hooks.newOutgoing(convId);
    local.setMessageType(Models::MessageType::Bankcard);
    local.text = bankCardText(card.bankName, card.accountNumber);
    local.setExtra({{"binBank", card.binBank},
                   {"bankName", card.bankName},
                   {"accountNumber", card.accountNumber},
                   {"accountHolder", card.accountHolder},
                   {"desc", card.accountHolder}});
    m_messages->mergeMessages(convId, {local});
    m_conversations->recordMessage(convId, local.text, QString(), local.ts, false);
    s->sendBankCard(convId, m_hooks.isGroup(convId), binBank, accountNumber, nameAccBank.trimmed(),
        whileCurrent([this, convId, localId = local.id, card](bool ok, const QJsonValue& data, const QString& error, int code) {
            if (!ok) {
                m_messages->setStatus(convId, localId, QStringLiteral("failed"));
                failNotice("Gửi thẻ ngân hàng thất bại: ", "Failed to send bank card: ", error, code);
                return;
            }
            const QString serverId = idOf(data.toObject().value("msgId"));
            m_messages->setStatus(convId, localId, QStringLiteral("sent"));
            if (!serverId.isEmpty()) m_messages->confirmMessage(convId, localId, serverId);
            const QString savedId = !serverId.isEmpty() ? serverId : localId;
            save(convId, m_messages->message(convId, savedId), m_hooks.rawMessage(savedId), card);
            notice(t("Đã gửi thông tin tài khoản ngân hàng", "Bank card sent"));
        }), local.cliMsgId);
}

void BankCards::backfillHolders() {
    if (m_accounts->list()->count() == 0) return;
    bool batchStarted = false;
    for (const QString& convId : m_hooks.openThreads()) {
        for (Models::MessageItem& item : m_messages->bankCardMessages(convId)) {
            if (!fillHolder(&item)) continue;
            m_messages->setMessageExtra(convId, item.id, QString(), item.extra());
            if (!batchStarted && m_hooks.cacheUsable()) batchStarted = m_store->beginBatch();
            save(convId, m_messages->message(convId, item.id), m_hooks.rawMessage(item.id), bankCardOf(item));
        }
    }
    if (batchStarted) m_store->endBatch();
}

void BankCards::restoreHolder(const QString& convId, Models::MessageItem* row, const QJsonObject& raw) {
    if (fillHolder(row)) save(convId, *row, raw, bankCardOf(*row));
}

void BankCards::keepMerged(const QString& convId, Models::MessageItem* item, QJsonObject* raw) {
    Models::MessageItem merged = m_messages->message(convId, item->id);
    if (merged.id.isEmpty()) return;
    if (fillHolder(&merged)) m_messages->setMessageExtra(convId, merged.id, QString(), merged.extra());
    const BankCardFields card = bankCardOf(merged);
    if (card.accountHolder.isEmpty() && card.accountNumber.isEmpty()) return;
    *raw = remember(convId, merged, *raw, card);
    *item = std::move(merged);
}

void BankCards::resolve(const QString& convId, const Models::MessageItem& item) {
    const BankCardFields card = bankCardOf(item);
    if (!card.accountNumber.isEmpty() && !card.accountHolder.isEmpty()) return;
    const QString dataUrl = item.extra().value(QStringLiteral("dataUrl")).toString();
    if (!session() || convId.isEmpty() || item.id.isEmpty() || dataUrl.isEmpty()) return;
    const QString key = convId + QLatin1Char(':') + item.id;
    if (m_resolved.contains(key) || m_fetching.contains(key)) return;
    const QUrl url = UrlPolicy::upgradeToHttps(QUrl(dataUrl.trimmed()));
    if (!UrlPolicy::isWebUrl(url) || url.scheme() != QLatin1String("https")) return;
    m_fetching.insert(key);
    m_hooks.fetchBytes(url.toString(), whileCurrent([this, key, convId, msgId = item.id](const QByteArray& bytes, const QString& error) {
        m_fetching.remove(key);
        if (error.isEmpty() && !bytes.isEmpty()) applyFetched(convId, msgId, bytes);
    }));
}

void BankCards::applyFetched(const QString& convId, const QString& msgId, const QByteArray& bytes) {
    const QJsonDocument doc = QJsonDocument::fromJson(bytes);
    const QString plain = QString::fromUtf8(bytes);
    BankCardFields card = extractBankCardFields(
        doc.isNull() ? QJsonValue() : (doc.isObject() ? QJsonValue(doc.object()) : QJsonValue(doc.array())), plain);
    if (card.binBank <= 0 && card.accountNumber.isEmpty() && card.accountHolder.isEmpty()) return;
    if (card.binBank <= 0) {
        const BankCatalog::BankHint named = BankCatalog::bankInText(plain, m_directory->banks());
        card.binBank = named.bin;
        if (card.bankName.isEmpty()) card.bankName = named.bankName;
    }
    if (card.bankName.isEmpty() && card.binBank > 0) card.bankName = BankCatalog::shortNameForBin(card.binBank);
    if (card.accountHolder.isEmpty()) card.accountHolder = m_accounts->holderOf(card.binBank, card.accountNumber);
    QVariantMap extra;
    if (card.binBank > 0) extra.insert(QStringLiteral("binBank"), card.binBank);
    if (!card.bankName.isEmpty()) extra.insert(QStringLiteral("bankName"), card.bankName);
    if (!card.accountNumber.isEmpty()) extra.insert(QStringLiteral("accountNumber"), card.accountNumber);
    if (!card.accountHolder.isEmpty()) {
        extra.insert(QStringLiteral("accountHolder"), card.accountHolder);
        extra.insert(QStringLiteral("desc"), card.accountHolder);
    }
    m_resolved.insert(convId + QLatin1Char(':') + msgId);
    m_messages->setMessageExtra(convId, msgId, bankCardText(card.bankName, card.accountNumber), extra);
    save(convId, m_messages->message(convId, msgId), m_hooks.rawMessage(msgId), card);
}

}
