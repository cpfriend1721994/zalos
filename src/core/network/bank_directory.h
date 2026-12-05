#pragma once

#include <QtQml/qqmlregistration.h>

#include <QHash>
#include <QJsonArray>
#include <QObject>
#include <QSet>
#include <QUrl>
#include <QVariantList>

class QNetworkAccessManager;

namespace Zalos::Core::Network {

class BankDirectory : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QVariantList banks READ banks NOTIFY changed FINAL)
    Q_PROPERTY(int logoRevision READ logoRevision NOTIFY changed FINAL)

public:
    explicit BankDirectory(QObject* parent = nullptr);

    QVariantList banks() const { return m_banks; }
    int logoRevision() const { return m_logoRevision; }

    void setBanks(const QJsonArray& banks);

    Q_INVOKABLE QVariantList search(const QString& query, int limit = 8) const;
    Q_INVOKABLE QString shortName(int bin) const;
    Q_INVOKABLE QString fullName(int bin) const;
    Q_INVOKABLE QString logoSource(int bin) const;

signals:
    void changed();

private:
    void adoptCachedLogos();
    void requestLogos();
    void fetchLogo(int bin, const QUrl& url);
    QString cacheDirectory() const;

    QVariantList m_banks;
    QHash<int, QString> m_logoFiles;
    QSet<int> m_logoPending;
    QNetworkAccessManager* m_network = nullptr;
    int m_logoRevision = 0;
};

}
