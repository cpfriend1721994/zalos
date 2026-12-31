#include "curl_reply.h"

#include "proxy_resolver.h"

#include <QHash>
#include <QMutex>
#include <QMutexLocker>
#include <QNetworkCookie>
#include <QNetworkCookieJar>
#include <QNetworkProxy>
#include <QThreadPool>
#include <QUrl>

#include <atomic>
#include <cstring>

namespace Zalos::Core::Network {

namespace {

QByteArray curlProxyUrl(const QUrl& target) {
    const QNetworkProxy proxy = ProxyResolver::forUrl(target);
    if (proxy.hostName().isEmpty()) return {};
    QUrl out;
    if (proxy.type() == QNetworkProxy::HttpProxy) out.setScheme(QStringLiteral("http"));
    else if (proxy.type() == QNetworkProxy::Socks5Proxy) out.setScheme(QStringLiteral("socks5h"));
    else return {};
    out.setHost(proxy.hostName());
    out.setPort(proxy.port());
    if (!proxy.user().isEmpty()) {
        out.setUserName(proxy.user());
        out.setPassword(proxy.password());
    }
    return out.toEncoded();
}

constexpr int kMaxTransferThreads = 8;
constexpr int kDefaultConnectTimeoutMs = 60000;

std::atomic<bool> g_shuttingDown{false};

struct TransferPool {
    TransferPool() {
        pool.setMaxThreadCount(kMaxTransferThreads);
        pool.setExpiryTimeout(30000);
        pool.setObjectName(QStringLiteral("zalos-curl"));
    }
    ~TransferPool() {
        g_shuttingDown.store(true);
        pool.waitForDone(3000);
    }
    QThreadPool pool;
};

Q_GLOBAL_STATIC(TransferPool, s_transferPool)

bool parseStatusLine(const QByteArray& line, int* status, QByteArray* reason) {
    if (!line.startsWith("HTTP/")) return false;
    const int first = line.indexOf(' ');
    if (first < 0) return false;
    const int second = line.indexOf(' ', first + 1);
    const QByteArray code = second < 0 ? line.mid(first + 1) : line.mid(first + 1, second - first - 1);
    bool ok = false;
    *status = code.trimmed().toInt(&ok);
    *reason = second < 0 ? QByteArray() : line.mid(second + 1).trimmed();
    return ok;
}

bool isRedirectStatus(int status) {
    return status == 301 || status == 302 || status == 303 || status == 307 || status == 308;
}

QByteArray headerValue(const QList<QPair<QByteArray, QByteArray>>& headers, const QByteArray& lowerName) {
    for (const auto& h : headers) {
        if (h.first.toLower() == lowerName) return h.second;
    }
    return {};
}

}

struct CurlReplyShared {
    QMutex mutex;
    CurlReply* target{nullptr};
    std::atomic<bool> cancelled{false};
    QList<QByteArray> pendingChunks;
    int pendingHop{-1};
    bool flushQueued{false};

    void post(std::function<void(CurlReply*)> fn) {
        QMutexLocker lock(&mutex);
        if (!target) return;
        CurlReply* reply = target;
        QMetaObject::invokeMethod(reply, [reply, fn = std::move(fn)]() { fn(reply); }, Qt::QueuedConnection);
    }

    void postChunk(int hop, QByteArray chunk) {
        QMutexLocker lock(&mutex);
        if (!target || chunk.isEmpty()) return;
        if (pendingHop != hop) {
            pendingChunks.clear();
            pendingHop = hop;
        }
        pendingChunks.append(std::move(chunk));
        if (flushQueued) return;
        flushQueued = true;
        CurlReply* reply = target;
        auto self = this;
        QMetaObject::invokeMethod(reply, [reply, self]() {
            QList<QByteArray> batch;
            int batchHop = -1;
            {
                QMutexLocker inner(&self->mutex);
                self->flushQueued = false;
                if (!self->target) return;
                batchHop = self->pendingHop;
                batch.swap(self->pendingChunks);
            }
            if (!batch.isEmpty()) reply->handleDataBatch(batchHop, batch);
        }, Qt::QueuedConnection);
    }
};

struct CurlReplyWorker {
    static void run(const std::shared_ptr<CurlReplyShared>& shared, const Curl::Transfer& transfer, int hop) {
        if (shared->cancelled.load() || g_shuttingDown.load()) return;
        CurlReply::Head head;
        Curl::Callbacks callbacks;
        callbacks.cancelled = [&shared]() { return shared->cancelled.load() || g_shuttingDown.load(); };
        callbacks.headerLine = [&](const QByteArray& raw) {
            const QByteArray line = raw.trimmed();
            int status = 0;
            QByteArray reason;
            if (parseStatusLine(line, &status, &reason)) {
                head = CurlReply::Head{status, reason, {}};
                return;
            }
            if (line.isEmpty()) {
                if (head.status >= 100 && head.status < 200) {
                    head = CurlReply::Head{};
                    return;
                }
                const CurlReply::Head ready = head;
                shared->post([hop, ready](CurlReply* reply) { reply->handleHead(hop, ready); });
                return;
            }
            const qsizetype colon = line.indexOf(':');
            if (colon > 0) head.headers.append({line.left(colon).trimmed(), line.mid(colon + 1).trimmed()});
        };
        callbacks.data = [&shared, hop](const char* data, qsizetype size) {
            shared->postChunk(hop, QByteArray(data, size));
            return true;
        };
        const Curl::Result result = Curl::perform(transfer, callbacks);
        shared->post([hop, result](CurlReply* reply) { reply->handleDone(hop, result); });
    }
};

CurlReply::CurlReply(QNetworkAccessManager::Operation op, const QNetworkRequest& request, QNetworkCookieJar* jar,
                     int managerTransferTimeoutMs, UrlCheck allowUrl, QObject* parent)
    : QNetworkReply(parent), m_shared(std::make_shared<CurlReplyShared>()), m_jar(jar), m_allowUrl(std::move(allowUrl)) {
    m_shared->target = this;
    setRequest(request);
    setOperation(op);
    setUrl(request.url());
    open(QIODevice::ReadOnly | QIODevice::Unbuffered);
    m_redirectsLeft = request.maximumRedirectsAllowed();
    const int requestTimeout = request.transferTimeout();
    m_stallTimeoutMs = requestTimeout > 0 ? requestTimeout : qMax(0, managerTransferTimeoutMs);
    connect(this, &QNetworkReply::redirectAllowed, this, [this]() { continueApprovedRedirect(); });
    startHop(request.url());
}

CurlReply::~CurlReply() {
    {
        QMutexLocker lock(&m_shared->mutex);
        m_shared->target = nullptr;
    }
    m_shared->cancelled.store(true);
}

void CurlReply::abort() {
    if (m_done) return;
    m_shared->cancelled.store(true);
    m_chunks.clear();
    m_chunkOffset = 0;
    m_bufferedBytes = 0;
    fail(OperationCanceledError, QStringLiteral("Operation canceled"));
}

qint64 CurlReply::bytesAvailable() const {
    return m_bufferedBytes + QNetworkReply::bytesAvailable();
}

qint64 CurlReply::readData(char* data, qint64 maxSize) {
    if (m_bufferedBytes == 0) return m_done ? -1 : 0;
    qint64 copied = 0;
    while (copied < maxSize && !m_chunks.empty()) {
        const QByteArray& front = m_chunks.front();
        const qsizetype avail = front.size() - m_chunkOffset;
        const qint64 take = qMin<qint64>(maxSize - copied, avail);
        std::memcpy(data + copied, front.constData() + m_chunkOffset, size_t(take));
        copied += take;
        m_chunkOffset += qsizetype(take);
        m_bufferedBytes -= take;
        if (m_chunkOffset >= front.size()) {
            m_chunks.pop_front();
            m_chunkOffset = 0;
        }
    }
    return copied;
}

int CurlReply::redirectPolicy() const {
    const QVariant policy = request().attribute(QNetworkRequest::RedirectPolicyAttribute);
    if (policy.isValid()) return policy.toInt();
    if (const QNetworkAccessManager* nam = manager()) return int(nam->redirectPolicy());
    return int(QNetworkRequest::NoLessSafeRedirectPolicy);
}

QByteArray CurlReply::cookieHeaderFor(const QUrl& url) const {
    if (!m_jar) return {};
    if (request().attribute(QNetworkRequest::CookieLoadControlAttribute).toInt() == QNetworkRequest::Manual) return {};
    QByteArray header;
    for (const QNetworkCookie& cookie : m_jar->cookiesForUrl(url)) {
        if (!header.isEmpty()) header += "; ";
        header += cookie.toRawForm(QNetworkCookie::NameAndValueOnly);
    }
    return header;
}

void CurlReply::saveCookies(const QList<QPair<QByteArray, QByteArray>>& headers, const QUrl& url) {
    if (!m_jar) return;
    if (request().attribute(QNetworkRequest::CookieSaveControlAttribute).toInt() == QNetworkRequest::Manual) return;
    for (const auto& h : headers) {
        if (h.first.toLower() == "set-cookie") m_jar->setCookiesFromUrl(QNetworkCookie::parseCookies(h.second), url);
    }
}

void CurlReply::startHop(const QUrl& target) {
    ++m_hop;
    m_redirecting = false;
    setUrl(target);

    Curl::Transfer transfer;
    transfer.url = target.toEncoded();
    transfer.proxy = curlProxyUrl(target);
    transfer.headOnly = operation() == QNetworkAccessManager::HeadOperation;
    const QNetworkRequest req = request();
    bool hasAgent = false;
    bool hasEncoding = false;
    bool hasCookie = false;
    for (const QByteArray& name : req.rawHeaderList()) {
        const QByteArray lower = name.toLower();
        if (lower == "host" || lower == "content-length") continue;
        if (lower == "user-agent") hasAgent = true;
        if (lower == "accept-encoding") hasEncoding = true;
        if (lower == "cookie") hasCookie = true;
        transfer.headers << (name + ": " + req.rawHeader(name));
    }
    if (!hasAgent) transfer.headers << QByteArrayLiteral("User-Agent: Mozilla/5.0");
    if (!hasCookie) {
        const QByteArray cookies = cookieHeaderFor(target);
        if (!cookies.isEmpty()) transfer.headers << ("Cookie: " + cookies);
    }
    transfer.decodeContent = !hasEncoding;
    transfer.connectTimeoutMs = m_stallTimeoutMs > 0 ? m_stallTimeoutMs : kDefaultConnectTimeoutMs;
    transfer.stallTimeoutMs = m_stallTimeoutMs;

    const int hop = m_hop;
    const std::shared_ptr<CurlReplyShared> shared = m_shared;
    s_transferPool()->pool.start([shared, transfer, hop]() { CurlReplyWorker::run(shared, transfer, hop); });
}

void CurlReply::handleHead(int hop, const Head& head) {
    if (hop != m_hop || m_done) return;
    saveCookies(head.headers, url());
    const QByteArray location = headerValue(head.headers, "location");
    const bool redirect = isRedirectStatus(head.status) && !location.isEmpty();
    if (redirect && redirectPolicy() != QNetworkRequest::ManualRedirectPolicy) {
        m_redirecting = true;
        m_pendingRedirect = url().resolved(QUrl::fromEncoded(location));
        return;
    }

    setAttribute(QNetworkRequest::HttpStatusCodeAttribute, head.status);
    setAttribute(QNetworkRequest::HttpReasonPhraseAttribute, head.reason);
    setAttribute(QNetworkRequest::ConnectionEncryptedAttribute, url().scheme().compare(QLatin1String("https"), Qt::CaseInsensitive) == 0);
    if (redirect) setAttribute(QNetworkRequest::RedirectionTargetAttribute, QUrl::fromEncoded(location));

    QList<QByteArray> order;
    QHash<QByteArray, QByteArray> merged;
    QHash<QByteArray, QByteArray> names;
    for (const auto& h : head.headers) {
        const QByteArray lower = h.first.toLower();
        if (!merged.contains(lower)) {
            order << lower;
            names.insert(lower, h.first);
            merged.insert(lower, h.second);
        } else {
            merged[lower] += (lower == "set-cookie" ? QByteArrayLiteral("\n") : QByteArrayLiteral(", ")) + h.second;
        }
    }
    for (const QByteArray& lower : std::as_const(order)) setRawHeader(names.value(lower), merged.value(lower));

    const bool decoded = !request().hasRawHeader("Accept-Encoding") && !merged.value("content-encoding").isEmpty();
    bool lengthOk = false;
    const qint64 length = merged.value("content-length").toLongLong(&lengthOk);
    m_total = (lengthOk && !decoded) ? length : -1;
    emit metaDataChanged();
}

void CurlReply::handleDataBatch(int hop, const QList<QByteArray>& chunks) {
    if (hop != m_hop || m_done || m_redirecting || chunks.isEmpty()) return;
    qint64 added = 0;
    for (const QByteArray& chunk : chunks) {
        if (chunk.isEmpty()) continue;
        m_chunks.push_back(chunk);
        added += chunk.size();
    }
    if (added == 0) return;
    m_bufferedBytes += added;
    m_received += added;
    emit readyRead();
    if (m_done) return;
    emit downloadProgress(m_received, m_total);
}

void CurlReply::handleDone(int hop, const Curl::Result& result) {
    if (hop != m_hop || m_done) return;
    if (result.code == Curl::Ok && m_redirecting) {
        followRedirect();
        return;
    }
    if (result.code != Curl::Ok) {
        fail(errorForCurl(result.code), result.message);
        return;
    }
    const int status = attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status >= 400) {
        const QByteArray reason = attribute(QNetworkRequest::HttpReasonPhraseAttribute).toByteArray();
        setError(errorForHttp(status), QStringLiteral("Error transferring %1 - server replied: %2")
                                           .arg(url().toString(QUrl::RemoveUserInfo), QString::fromUtf8(reason)));
        emit errorOccurred(error());
        if (m_done) return;
    }
    complete();
}

void CurlReply::followRedirect() {
    const QUrl next = m_pendingRedirect;
    if (m_redirectsLeft <= 0) {
        fail(TooManyRedirectsError, QStringLiteral("Too many redirects"));
        return;
    }
    --m_redirectsLeft;
    const QString scheme = next.scheme().toLower();
    if (scheme != QLatin1String("http") && scheme != QLatin1String("https")) {
        fail(ProtocolUnknownError, QStringLiteral("Unsupported redirect target"));
        return;
    }
    const int policy = redirectPolicy();
    const bool fromHttps = url().scheme().compare(QLatin1String("https"), Qt::CaseInsensitive) == 0;
    if (policy == QNetworkRequest::NoLessSafeRedirectPolicy && fromHttps && scheme == QLatin1String("http")) {
        fail(InsecureRedirectError, QStringLiteral("Insecure redirect"));
        return;
    }
    if (policy == QNetworkRequest::SameOriginRedirectPolicy
        && (next.scheme().toLower() != url().scheme().toLower() || next.host().toLower() != url().host().toLower()
            || next.port(scheme == QLatin1String("https") ? 443 : 80)
                   != url().port(fromHttps ? 443 : 80))) {
        fail(InsecureRedirectError, QStringLiteral("Insecure redirect"));
        return;
    }
    if (m_allowUrl && !m_allowUrl(next)) {
        fail(ContentAccessDenied, QStringLiteral("blocked_remote_address"));
        return;
    }
    if (policy == QNetworkRequest::UserVerifiedRedirectPolicy) {
        m_awaitingApproval = true;
        emit redirected(next);
        return;
    }
    emit redirected(next);
    if (m_done) return;
    startHop(next);
}

void CurlReply::continueApprovedRedirect() {
    if (!m_awaitingApproval || m_done) return;
    m_awaitingApproval = false;
    startHop(m_pendingRedirect);
}

void CurlReply::fail(NetworkError code, const QString& message) {
    if (m_done) return;
    m_done = true;
    setError(code, message);
    setFinished(true);
    emit errorOccurred(code);
    emit readChannelFinished();
    emit finished();
}

void CurlReply::complete() {
    if (m_done) return;
    m_done = true;
    setFinished(true);
    emit readChannelFinished();
    emit finished();
}

QNetworkReply::NetworkError CurlReply::errorForCurl(int curlCode) {
    switch (curlCode) {
    case Curl::CouldntResolveHost: return HostNotFoundError;
    case Curl::CouldntResolveProxy: return ProxyNotFoundError;
    case Curl::CouldntConnect: return ConnectionRefusedError;
    case Curl::OperationTimedOut: return TimeoutError;
    case Curl::AbortedByCallback:
    case Curl::WriteError: return OperationCanceledError;
    case Curl::TooManyRedirects: return TooManyRedirectsError;
    case Curl::UnsupportedProtocol:
    case Curl::UrlMalformat: return ProtocolUnknownError;
    case Curl::BadContentEncoding: return ProtocolFailure;
    case Curl::SslConnectError:
    case Curl::SslEngineNotFound:
    case Curl::SslCertProblem:
    case Curl::SslCipher:
    case Curl::PeerFailedVerification:
    case Curl::SslCacertBadFile:
    case Curl::SslShutdownFailed:
    case Curl::SslCrlBadFile:
    case Curl::SslIssuerError:
    case Curl::SslPinnedPubKeyNotMatch:
    case Curl::SslInvalidCertStatus: return SslHandshakeFailedError;
    case Curl::Http2:
    case Curl::Http2Stream:
    case Curl::PartialFile:
    case Curl::GotNothing:
    case Curl::SendError:
    case Curl::RecvError: return RemoteHostClosedError;
    default: return UnknownNetworkError;
    }
}

QNetworkReply::NetworkError CurlReply::errorForHttp(int status) {
    switch (status) {
    case 401: return AuthenticationRequiredError;
    case 403: return ContentAccessDenied;
    case 404: return ContentNotFoundError;
    case 405: return ContentOperationNotPermittedError;
    case 407: return ProxyAuthenticationRequiredError;
    case 409: return ContentConflictError;
    case 410: return ContentGoneError;
    case 500: return InternalServerError;
    case 501: return OperationNotImplementedError;
    case 503: return ServiceUnavailableError;
    default: break;
    }
    if (status >= 500) return UnknownServerError;
    if (status >= 400) return UnknownContentError;
    return NoError;
}

}
