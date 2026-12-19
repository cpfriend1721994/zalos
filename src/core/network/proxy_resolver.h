#pragma once

#include <QNetworkProxy>
#include <QUrl>

namespace Zalos::Core::Network {

class ProxyResolver {
public:
    static QNetworkProxy forUrl(const QUrl& url);
};

}
