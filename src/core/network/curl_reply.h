#pragma once

#include "curl_runtime.h"

#include <QList>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPair>
#include <QPointer>
#include <QUrl>

#include <deque>
#include <functional>
#include <memory>

class QNetworkCookieJar;

namespace Zalos::Core::Network {

struct CurlReplyShared;
struct CurlReplyWorker;

class CurlReply : public QNetworkReply {
public:
    using UrlCheck = std::function<bool(const QUrl& url)>;

    CurlReply(QNetworkAccessManager::Operation op, const QNetworkRequest& request, QNetworkCookieJar* jar,
              int managerTransferTimeoutMs, UrlCheck allowUrl, QObject* parent);
    ~CurlReply() override;

    void abort() override;
    qint64 bytesAvailable() const override;
    bool isSequential() const override { return true; }

    static NetworkError errorForCurl(int curlCode);
    static NetworkError errorForHttp(int status);

protected:
    qint64 readData(char* data, qint64 maxSize) override;
    qint64 writeData(const char*, qint64) override { return -1; }

private:
    friend struct CurlReplyShared;
    friend struct CurlReplyWorker;

    struct Head {
        int status{0};
        QByteArray reason;
        QList<QPair<QByteArray, QByteArray>> headers;
    };

    void startHop(const QUrl& url);
    void handleHead(int hop, const Head& head);
    void handleDataBatch(int hop, const QList<QByteArray>& chunks);
    void handleDone(int hop, const Curl::Result& result);
    void followRedirect();
    void continueApprovedRedirect();
    void fail(NetworkError code, const QString& message);
    void complete();
    int redirectPolicy() const;
    QByteArray cookieHeaderFor(const QUrl& url) const;
    void saveCookies(const QList<QPair<QByteArray, QByteArray>>& headers, const QUrl& url);

    std::shared_ptr<CurlReplyShared> m_shared;
    QPointer<QNetworkCookieJar> m_jar;
    UrlCheck m_allowUrl;
    std::deque<QByteArray> m_chunks;
    qsizetype m_chunkOffset{0};
    qint64 m_bufferedBytes{0};
    QUrl m_pendingRedirect;
    int m_hop{0};
    int m_redirectsLeft{50};
    int m_stallTimeoutMs{0};
    qint64 m_received{0};
    qint64 m_total{-1};
    bool m_redirecting{false};
    bool m_awaitingApproval{false};
    bool m_done{false};
};

}
