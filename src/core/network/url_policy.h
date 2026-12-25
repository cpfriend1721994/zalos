#pragma once

#include <QAbstractSocket>
#include <QHostAddress>
#include <QString>
#include <QUrl>
#include <QVariantMap>

#include <functional>

namespace Zalos::Core::Network {

class UrlPolicy {
public:
    enum class HostCheck { Allowed, Blocked, Unresolved };

    static bool isWebUrl(const QUrl& url);
    static bool isWebUrl(const QString& url);

    static QString sanitizeRemoteReference(const QString& value);

    static bool isLocalReference(const QString& value);

    static void sanitizeRemoteReferences(QString* mediaUrl, QString* href, QVariantMap* extra);

    static QUrl upgradeToHttps(const QUrl& url);
    static QString jpegVariant(const QString& url);

    static bool isPublicAddress(const QHostAddress& address);
    static bool isAllowedRemoteLiteral(const QUrl& url);
    static void verifyRemoteHost(const QUrl& url, std::function<void(HostCheck result)> done);
};

}
