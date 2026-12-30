#pragma once

#include <QList>
#include <QString>
#include <QVariantList>

namespace Zalos::Core::Network::BankCatalog {

struct BankHint {
    int bin = 0;
    QString bankName;
    QString accountNumber;
    QString holderName;
};

QString normalizeKey(const QString& text);
QString shortNameForBin(int bin);
QVariantList knownBanks();
QVariantList bundledBanks();
QList<BankHint> findHints(const QString& text, const QVariantList& serverBanks);
QList<BankHint> findPayableHints(const QString& text, const QVariantList& serverBanks);
BankHint bankInText(const QString& text, const QVariantList& serverBanks);

}
