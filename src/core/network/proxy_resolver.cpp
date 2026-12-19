#include "proxy_resolver.h"

#include <QList>
#include <QNetworkProxyFactory>
#include <QNetworkProxyQuery>
#include <QString>

namespace Zalos::Core::Network {

QNetworkProxy ProxyResolver::forUrl(const QUrl& url) {
    QUrl query = url;
    const QString scheme = url.scheme().toLower();
    if (scheme == QLatin1String("ws")) query.setScheme(QStringLiteral("http"));
    else if (scheme == QLatin1String("wss")) query.setScheme(QStringLiteral("https"));
    const QList<QNetworkProxy> candidates = QNetworkProxyFactory::proxyForQuery(QNetworkProxyQuery(query));
    for (const QNetworkProxy& proxy : candidates) {
        const bool tunnelable = proxy.type() == QNetworkProxy::HttpProxy || proxy.type() == QNetworkProxy::Socks5Proxy;
        if (tunnelable && proxy.capabilities().testFlag(QNetworkProxy::TunnelingCapability)) return proxy;
    }
    return QNetworkProxy(QNetworkProxy::NoProxy);
}

}
