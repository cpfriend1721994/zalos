#include "views/bank_views.h"

#include "network/qr_encoder.h"
#include "platform/qr_image_provider.h"
#include "network/vietqr.h"

namespace Zalos::Core::Views {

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

BankHintView::BankHintView(QObject* parent) : QObject(parent) {}

void BankHintView::apply(const Network::BankCatalog::BankHint& hint) {
    m_bin = hint.bin;
    m_bankName = hint.bankName;
    m_accountNumber = hint.accountNumber;
    m_holderName = hint.holderName;
    emit changed();
}

BankHintsView::BankHintsView(QObject* parent) : QObject(parent) {}

void BankHintsView::setText(const QString& text) {
    m_text = text;
    refresh();
}

void BankHintsView::setDirectory(Network::BankDirectory* directory) {
    if (m_directory) disconnect(m_directory, &Network::BankDirectory::changed, this, &BankHintsView::refresh);
    m_directory = directory;
    if (m_directory) connect(m_directory, &Network::BankDirectory::changed, this, &BankHintsView::refresh);
    refresh();
}

void BankHintsView::refresh() {
    const QList<Network::BankCatalog::BankHint> hints = m_directory
        ? Network::BankCatalog::findHints(m_text, m_directory->banks())
        : QList<Network::BankCatalog::BankHint>{};
    m_hints.resize(this, hints.size());
    for (qsizetype i = 0; i < hints.size(); ++i) m_hints[i]->apply(hints.at(i));
    emit changed();
}

void BankHintsView::shrinkPools() {
    m_hints.shrink();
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

BankAccountListView::BankAccountListView(QObject* parent) : QObject(parent) {}

void BankAccountListView::apply(const QVariantList& accounts) {
    m_accounts.resize(this, accounts.size());
    for (qsizetype i = 0; i < accounts.size(); ++i) m_accounts[i]->apply(accounts.at(i).toMap());
    emit changed();
}

void BankAccountListView::shrinkPools() {
    m_accounts.shrink();
}

}
