#include "views/bank_views.h"

#include "base/text_fold.h"
#include "network/bank_accounts.h"
#include "network/qr_encoder.h"
#include "platform/qr_image_provider.h"
#include "network/vietqr.h"

#include <QRegularExpression>

namespace Zalos::Core::Views {

namespace {

constexpr int kMinAccountDigits = 6;
constexpr int kMaxAccountDigits = 19;

}

QrCodeView::QrCodeView(QObject* parent) : QObject(parent) {}

void QrCodeView::setText(const QString& text) {
    if (text == m_text) return;
    m_text = text;
    render();
}

void QrCodeView::setImage(const QImage& image) {
    m_text.clear();
    m_size = 0;
    m_imageUrl = Platform::QrImageProvider::publishImage(image);
    emit changed();
}

void QrCodeView::setBrandStyle() {
    if (m_style == Platform::QrImageProvider::Style::ZaloBrand) return;
    m_style = Platform::QrImageProvider::Style::ZaloBrand;
    render();
}

void QrCodeView::render() {
    m_size = 0;
    m_imageUrl.clear();
    if (!m_text.isEmpty()) {
        if (const auto qr = Network::QrEncoder::encodeBytes(m_text.toUtf8())) {
            m_size = qr->size;
            QList<bool> modules;
            modules.reserve(static_cast<qsizetype>(qr->modules.size()));
            for (uint8_t module : qr->modules) modules.append(module != 0);
            m_imageUrl = Platform::QrImageProvider::publish(m_size, modules, m_style);
        }
    }
    emit changed();
}

BankQrView::BankQrView(QObject* parent) : QrCodeView(parent) {}

void BankQrView::setBin(int bin) {
    m_bin = bin;
    refresh();
}

void BankQrView::setAccount(const QString& account) {
    m_account = account;
    refresh();
}

void BankQrView::setHolder(const QString& holder) {
    m_holder = holder;
    refresh();
}

void BankQrView::refresh() {
    if (m_bin <= 0 || m_account.isEmpty()) {
        setText(QString());
        return;
    }
    setText(Network::VietQr::buildBankPayload(m_bin, m_account, m_holder, 0, QString()));
}

BankRowView::BankRowView(QObject* parent) : QObject(parent) {}

void BankRowView::apply(const QVariantMap& map) {
    m_bin = map.value(QStringLiteral("bin")).toInt();
    m_shortName = map.value(QStringLiteral("shortName")).toString();
    emit changed();
}

BankSearchView::BankSearchView(QObject* parent) : QObject(parent) {}

void BankSearchView::setDirectory(Network::BankDirectory* directory) {
    if (m_directory) disconnect(m_directory, &Network::BankDirectory::changed, this, &BankSearchView::refresh);
    m_directory = directory;
    if (m_directory) connect(m_directory, &Network::BankDirectory::changed, this, &BankSearchView::refresh);
    refresh();
}

void BankSearchView::setQuery(const QString& query) {
    m_query = query;
    refresh();
}

void BankSearchView::setLimit(int limit) {
    m_limit = limit;
    refresh();
}

void BankSearchView::refresh() {
    const QVariantList rows = m_directory ? m_directory->search(m_query, m_limit) : QVariantList{};
    m_rows.resize(this, rows.size());
    m_rows.shrink(16);
    for (qsizetype i = 0; i < rows.size(); ++i) m_rows[i]->apply(rows.at(i).toMap());
    emit changed();
}

void BankSearchView::shrinkPools() {
    m_rows.shrink();
}

BankAccountView::BankAccountView(QObject* parent) : QObject(parent) {}

void BankAccountView::apply(const QVariantMap& map) {
    m_accountId = map.value(QStringLiteral("accountId")).toInt();
    m_bin = map.value(QStringLiteral("bin")).toInt();
    m_bankName = map.value(QStringLiteral("bankName")).toString();
    m_numAccBank = map.value(QStringLiteral("numAccBank")).toString();
    m_nameAccBank = map.value(QStringLiteral("nameAccBank")).toString();
    m_isDefault = map.value(QStringLiteral("isDefault")).toBool();
    emit changed();
}

void BankAccountView::applyHint(const Network::BankCatalog::BankHint& hint) {
    m_bin = hint.bin;
    m_bankName = hint.bankName;
    m_numAccBank = hint.accountNumber;
    m_nameAccBank = hint.holderName;
    emit changed();
}

BankAccountListView::BankAccountListView(QObject* parent) : QObject(parent) {}

void BankAccountListView::apply(const QVariantList& accounts) {
    m_accounts.resize(this, accounts.size());
    for (qsizetype i = 0; i < accounts.size(); ++i) m_accounts[i]->apply(accounts.at(i).toMap());
    emit changed();
}

void BankAccountListView::shrinkPools() {
    m_accounts.shrink();
}

BankNoteView::BankNoteView(QObject* parent) : QObject(parent) {}

void BankNoteView::setDirectory(Network::BankDirectory* directory) {
    if (m_directory == directory) return;
    m_directory = directory;
    refresh();
}

void BankNoteView::setText(const QString& text) {
    if (m_text == text) return;
    m_text = text;
    refresh();
}

void BankNoteView::refresh() {
    const QList<Network::BankCatalog::BankHint> hints =
        m_directory ? Network::BankCatalog::findPayableHints(m_text, m_directory->banks()) : QList<Network::BankCatalog::BankHint>{};
    m_accounts.resize(this, hints.size());
    for (qsizetype i = 0; i < hints.size(); ++i) m_accounts[i]->applyHint(hints.at(i));
    emit changed();
}

BankAccountDraft::BankAccountDraft(QObject* parent) : QObject(parent) {}

void BankAccountDraft::setAccounts(Network::BankAccounts* accounts) {
    if (m_accounts == accounts) return;
    if (m_accounts) disconnect(m_accounts->list(), nullptr, this, nullptr);
    m_accounts = accounts;
    if (m_accounts) connect(m_accounts->list(), &BankAccountListView::changed, this, &BankAccountDraft::changed);
    emit changed();
}

void BankAccountDraft::setDirectory(Network::BankDirectory* directory) {
    if (m_directory == directory) return;
    if (m_directory) disconnect(m_directory, nullptr, this, nullptr);
    m_directory = directory;
    if (m_directory) connect(m_directory, &Network::BankDirectory::changed, this, &BankAccountDraft::onDirectoryChanged);
    onDirectoryChanged();
}

void BankAccountDraft::onDirectoryChanged() {
    if (m_fields.bin <= 0 && !m_fields.hintText.isEmpty()) readHints();
    publishRefill();
}

void BankAccountDraft::publishRefill() {
    emit changed();
    emit refilled();
}

QList<Network::BankCatalog::BankHint> BankAccountDraft::hintsIn(const QString& text) const {
    return m_directory ? Network::BankCatalog::findHints(text, m_directory->banks()) : QList<Network::BankCatalog::BankHint>{};
}

void BankAccountDraft::applyHint(const Network::BankCatalog::BankHint& hint) {
    if (hint.bin > 0) {
        m_fields.bin = hint.bin;
        m_fields.bankName = hint.bankName;
    }
    m_fields.number = hint.accountNumber;
    if (!hint.holderName.isEmpty()) m_fields.holder = hint.holderName;
    m_fields.hintFound = true;
    m_fields.hintMissed = false;
    m_fields.hintBank = hint.bankName;
    m_fields.hintNumber = hint.accountNumber;
}

void BankAccountDraft::readHints() {
    const QList<Network::BankCatalog::BankHint> hints = hintsIn(m_fields.hintText);
    m_fields.hintFound = false;
    m_fields.hintMissed = !m_fields.hintText.trimmed().isEmpty();
    if (!hints.isEmpty()) applyHint(hints.first());
}

void BankAccountDraft::setPasteText(const QString& text) {
    if (m_fields.pasteText == text) return;
    m_fields.pasteText = text;
    m_fields.hintText = text;
    readHints();
    publishRefill();
}

void BankAccountDraft::setBankQuery(const QString& query) {
    if (m_fields.bankQuery == query) return;
    static const QRegularExpression sixDigits(QStringLiteral("\\d{6}"));
    const QList<Network::BankCatalog::BankHint> hints = query.contains(sixDigits) ? hintsIn(query) : QList<Network::BankCatalog::BankHint>{};
    m_fields.bankQuery = hints.isEmpty() ? query : QString();
    if (!hints.isEmpty()) applyHint(hints.first());
    publishRefill();
}

void BankAccountDraft::setNumber(const QString& number) {
    if (m_fields.number == number) return;
    m_fields.number = number;
    emit changed();
}

void BankAccountDraft::setHolder(const QString& holder) {
    if (m_fields.holder == holder) return;
    m_fields.holder = holder;
    emit changed();
}

int BankAccountDraft::qrBin() const {
    return m_fields.number.size() >= kMinAccountDigits ? m_fields.bin : 0;
}

bool BankAccountDraft::duplicate() const {
    return m_accounts && qrBin() > 0 && m_accounts->contains(m_fields.bin, m_fields.number, m_fields.accountId);
}

bool BankAccountDraft::canSave() const {
    return qrBin() > 0 && m_fields.number.size() <= kMaxAccountDigits && !m_fields.holder.isEmpty() && !duplicate();
}

void BankAccountDraft::clear() {
    m_fields = {};
    publishRefill();
}

void BankAccountDraft::prefill(const QString& text) {
    m_fields = {};
    m_fields.pasteText = flattenLineBreaks(text);
    m_fields.hintText = text;
    readHints();
    publishRefill();
}

void BankAccountDraft::edit(BankAccountView* account) {
    m_fields = {};
    if (account) {
        m_fields.accountId = account->accountId();
        m_fields.bin = account->bin();
        m_fields.bankName = account->bankName();
        m_fields.number = account->numAccBank();
        m_fields.holder = account->nameAccBank();
    }
    publishRefill();
}

void BankAccountDraft::selectBank(int bin, const QString& name) {
    m_fields.bin = bin;
    m_fields.bankName = name;
    m_fields.bankQuery.clear();
    publishRefill();
}

void BankAccountDraft::clearBank() {
    m_fields.bin = 0;
    m_fields.bankName.clear();
    emit changed();
}

bool BankAccountDraft::submit() {
    if (!m_accounts || !canSave()) return false;
    if (editing()) m_accounts->update(m_fields.accountId, m_fields.bin, m_fields.number, m_fields.holder);
    else m_accounts->create(m_fields.bin, m_fields.number, m_fields.holder);
    return true;
}

}
