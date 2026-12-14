#pragma once

#include <QNetworkAccessManager>
#include <QUrl>

namespace Zalos::Core::Network {

class SafeNetworkAccessManager : public QNetworkAccessManager {
public:
    using QNetworkAccessManager::QNetworkAccessManager;

    static bool routesThroughCurl(Operation op, const QNetworkRequest& request, const QIODevice* outgoingData);
    static bool isZaloServiceHost(const QString& host);

protected:
    QNetworkReply* createRequest(Operation op, const QNetworkRequest& request, QIODevice* outgoingData) override;
    virtual bool allowsUrl(const QUrl& url) const;
};

}
