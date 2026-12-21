#include "protocol_health_check.h"

#include "safe_network_access_manager.h"
#include "zalo_api_client.h"
#include "zalo_session.h"

#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTextStream>
#include <QUrl>

namespace Zalos::Core::Network::ProtocolHealth {

namespace {

enum ExitCode { Accepted = 0, NoSession = 2, Rejected = 3, Unreachable = 4 };

constexpr int kTransferTimeoutMs = 15000;

}

int run() {
    QTextStream out(stdout);
    SafeNetworkAccessManager nam;
    auto* jar = new SessionCookieJar(&nam);
    QString imei;
    QString userAgent;
    if (!ZaloSession::loadCredentials(ZaloApiClient::credentialsPath(), jar, &imei, &userAgent)) {
        out << "api-check: no saved session, sign in with the app first" << Qt::endl;
        return NoSession;
    }
    nam.setCookieJar(jar);

    QNetworkRequest request(QUrl(QStringLiteral("https://id.zalo.me/account/checksession?continue=https%3A%2F%2Fchat.zalo.me%2Findex.html")));
    request.setHeader(QNetworkRequest::UserAgentHeader, userAgent.isEmpty() ? ZaloSession::defaultUserAgent() : userAgent);
    request.setRawHeader("Referer", "https://chat.zalo.me/");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(kTransferTimeoutMs);
    QNetworkReply* reply = nam.get(request);
    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    const QNetworkReply::NetworkError error = reply->error();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    reply->deleteLater();
    if (error == QNetworkReply::NoError || error == QNetworkReply::UnknownContentError) {
        out << "api-check: session accepted by Zalo (HTTP " << status << ")" << Qt::endl;
        return Accepted;
    }
    if (status >= 400 && status < 500) {
        out << "api-check: session rejected by Zalo (HTTP " << status << "), sign in again" << Qt::endl;
        return Rejected;
    }
    out << "api-check: Zalo servers unreachable (network error " << int(error) << ")" << Qt::endl;
    return Unreachable;
}

}
