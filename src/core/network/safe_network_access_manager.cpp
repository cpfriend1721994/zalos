#include "safe_network_access_manager.h"

#include "curl_reply.h"
#include "curl_runtime.h"

#include <QPointer>

namespace Zalos::Core::Network {

bool SafeNetworkAccessManager::isZaloServiceHost(const QString& host) {
    const QString h = host.toLower();
    return h == QLatin1String("zalo.me") || h.endsWith(QLatin1String(".zalo.me"));
}

bool SafeNetworkAccessManager::routesThroughCurl(Operation op, const QNetworkRequest& request, const QIODevice* outgoingData) {
    if (op != GetOperation && op != HeadOperation) return false;
    if (outgoingData) return false;
    const QString scheme = request.url().scheme().toLower();
    if (scheme != QLatin1String("http") && scheme != QLatin1String("https")) return false;
    if (isZaloServiceHost(request.url().host())) return false;
    return Curl::available();
}

bool SafeNetworkAccessManager::allowsUrl(const QUrl&) const {
    return true;
}

QNetworkReply* SafeNetworkAccessManager::createRequest(Operation op, const QNetworkRequest& request, QIODevice* outgoingData) {
    if (!routesThroughCurl(op, request, outgoingData)) return QNetworkAccessManager::createRequest(op, request, outgoingData);
    QPointer<SafeNetworkAccessManager> self(this);
    return new CurlReply(op, request, cookieJar(), transferTimeout(),
                         [self](const QUrl& url) { return self && self->allowsUrl(url); }, this);
}

}
