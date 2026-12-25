#pragma once

#include "safe_network_access_manager.h"

#include <QNetworkReply>
#include <QNetworkAccessManager>
#include <QUrl>
#include <QtQml/qqmlnetworkaccessmanagerfactory.h>

#include <functional>

namespace Zalos::Core::Network {

class GuardedNetworkAccessManager : public SafeNetworkAccessManager {
public:
    using SafeNetworkAccessManager::SafeNetworkAccessManager;

protected:
    QNetworkReply* createRequest(Operation op, const QNetworkRequest& request, QIODevice* outgoingData) override;
    bool allowsUrl(const QUrl& url) const override;
};

class GuardedNetworkAccessManagerFactory : public QQmlNetworkAccessManagerFactory {
public:
    QNetworkAccessManager* create(QObject* parent) override;
};

using GuardedFetchFn = std::function<QNetworkReply*(const QUrl& url)>;

void startGuardedGet(const GuardedFetchFn& fetch, const QUrl& url, int hop,
                     std::function<void(QNetworkReply* reply)> onReply,
                     std::function<void(const QString& error, QNetworkReply::NetworkError code)> onError);

}
