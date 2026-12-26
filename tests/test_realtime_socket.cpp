#include <QTest>

#include "network/realtime_socket.h"
#include "network/ws_frame_codec.h"
#include "test_support_ws.h"

#include <QNetworkProxy>
#include <QNetworkRequest>
#include <QSslCertificate>
#include <QSslKey>
#include <QTcpServer>
#include <QTcpSocket>

#include <optional>

#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

using namespace Zalos::Core;
using namespace Zalos::Core::Network;
using namespace TestSupport::Ws;

namespace {

constexpr int kWaitMs = 4000;
constexpr int kFastTimeoutMs = 200;
constexpr int kTeardownWaitMs = 2500;
const char kOrigin[] = "https://chat.example.test";

QNetworkRequest zaloRequest(const QUrl& url)
{
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("TestAgent/1"));
    req.setRawHeader("Accept-Language", "vi-VN,vi;q=0.9,en-US;q=0.8,en;q=0.7");
    req.setRawHeader("Cache-Control", "no-cache");
    req.setRawHeader("Cookie", "zpw_uin=1; zpw_sek=x");
    return req;
}

struct Recorder {
    explicit Recorder(RealtimeSocket& socket) : m_socket(socket) {
        QObject::connect(&socket, &RealtimeSocket::binaryMessageReceived, &socket, [this](const QByteArray& message) {
            binary.append(message);
            events << QStringLiteral("binary");
        });
        QObject::connect(&socket, &RealtimeSocket::textMessageReceived, &socket, [this](const QString& message) {
            texts.append(message);
            events << QStringLiteral("text");
        });
        QObject::connect(&socket, &RealtimeSocket::pong, &socket, [this](quint64, const QByteArray& payload) {
            pongs.append(payload);
        });
        QObject::connect(&socket, &RealtimeSocket::errorOccurred, &socket, [this](QAbstractSocket::SocketError error) {
            errors.append(error);
            events << QStringLiteral("error");
        });
        QObject::connect(&socket, &RealtimeSocket::disconnected, &socket, [this]() {
            ++disconnects;
            closeCodeAtDisconnect = m_socket.closeCode();
            closeReasonAtDisconnect = m_socket.closeReason();
            events << QStringLiteral("disconnected");
        });
    }

    RealtimeSocket& m_socket;
    QList<QByteArray> binary;
    QStringList texts;
    QList<QByteArray> pongs;
    QList<QAbstractSocket::SocketError> errors;
    QStringList events;
    int disconnects{0};
    quint16 closeCodeAtDisconnect{0};
    QString closeReasonAtDisconnect;
};

class ConnectProxy {
public:
    ConnectProxy() {
        m_server.listen(QHostAddress::LocalHost, 0);
        QObject::connect(&m_server, &QTcpServer::newConnection, &m_server, [this]() {
            while (QTcpSocket* client = m_server.nextPendingConnection()) {
                client->setParent(&m_server);
                QObject::connect(client, &QTcpSocket::readyRead, client, [this, client]() { onClientData(client); });
                QObject::connect(client, &QTcpSocket::disconnected, client, [client]() { client->deleteLater(); });
            }
        });
    }

    ~ConnectProxy() {
        for (QTcpSocket* socket : m_server.findChildren<QTcpSocket*>()) socket->disconnect();
    }

    quint16 port() const { return m_server.serverPort(); }

    QByteArray authority;
    int answerStatus{200};

private:
    void onClientData(QTcpSocket* client) {
        if (m_upstreams.contains(client)) {
            m_upstreams.value(client)->write(client->readAll());
            return;
        }
        m_pending[client] += client->readAll();
        const QByteArray& head = m_pending[client];
        const qsizetype end = head.indexOf("\r\n\r\n");
        if (end < 0) return;
        const QByteArray requestLine = head.left(head.indexOf("\r\n"));
        authority = requestLine.split(' ').value(1);
        const QList<QByteArray> hostPort = authority.split(':');
        const QByteArray rest = head.sliced(end + 4);
        m_pending.remove(client);
        if (answerStatus != 200) {
            client->write("HTTP/1.1 " + QByteArray::number(answerStatus) + " Proxy Authentication Required\r\n"
                          "Content-Length: 0\r\nConnection: close\r\n\r\n");
            client->disconnectFromHost();
            return;
        }
        auto* upstream = new QTcpSocket(client);
        upstream->connectToHost(QString::fromLatin1(hostPort.value(0)), hostPort.value(1).toUShort());
        upstream->waitForConnected(kWaitMs);
        m_upstreams.insert(client, upstream);
        client->write("HTTP/1.1 200 Connection established\r\n\r\n");
        QObject::connect(upstream, &QTcpSocket::readyRead, upstream, [client, upstream]() {
            client->write(upstream->readAll());
        });
        QObject::connect(upstream, &QTcpSocket::disconnected, upstream, [client]() { client->disconnectFromHost(); });
        if (!rest.isEmpty()) upstream->write(rest);
    }

    QTcpServer m_server;
    QHash<QTcpSocket*, QByteArray> m_pending;
    QHash<QTcpSocket*, QTcpSocket*> m_upstreams;
};

struct TestIdentity {
    QSslCertificate certificate;
    QSslKey key;
};

QByteArray readBio(BIO* bio)
{
    char* data = nullptr;
    const long size = BIO_get_mem_data(bio, &data);
    return QByteArray(data, size);
}

std::optional<TestIdentity> makeLoopbackIdentity()
{
    EVP_PKEY* pkey = EVP_EC_gen("P-256");
    X509* x509 = X509_new();
    if (!pkey || !x509) {
        EVP_PKEY_free(pkey);
        X509_free(x509);
        return std::nullopt;
    }
    ASN1_INTEGER_set(X509_get_serialNumber(x509), 1);
    X509_gmtime_adj(X509_getm_notBefore(x509), -3600);
    X509_gmtime_adj(X509_getm_notAfter(x509), 86400);
    X509_set_pubkey(x509, pkey);
    X509_NAME* name = X509_get_subject_name(x509);
    X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC, reinterpret_cast<const unsigned char*>("localhost"), -1, -1, 0);
    X509_set_issuer_name(x509, name);
    X509_EXTENSION* san = X509V3_EXT_conf_nid(nullptr, nullptr, NID_subject_alt_name,
                                              const_cast<char*>("DNS:localhost"));
    if (san) {
        X509_add_ext(x509, san, -1);
        X509_EXTENSION_free(san);
    }
    X509_sign(x509, pkey, EVP_sha256());

    BIO* certBio = BIO_new(BIO_s_mem());
    BIO* keyBio = BIO_new(BIO_s_mem());
    PEM_write_bio_X509(certBio, x509);
    PEM_write_bio_PrivateKey(keyBio, pkey, nullptr, nullptr, 0, nullptr, nullptr);
    const QByteArray certPem = readBio(certBio);
    const QByteArray keyPem = readBio(keyBio);
    BIO_free(certBio);
    BIO_free(keyBio);
    X509_free(x509);
    EVP_PKEY_free(pkey);

    TestIdentity identity{QSslCertificate(certPem, QSsl::Pem), QSslKey(keyPem, QSsl::Ec, QSsl::Pem)};
    if (identity.certificate.isNull() || identity.key.isNull()) return std::nullopt;
    return identity;
}

}

class TestRealtimeSocket : public QObject {
    Q_OBJECT

private slots:
    void handshakeCarriesZaloHeadersInOrder();
    void openedSocketDeliversBinaryAndText();
    void clientFramesAreMaskedWithFreshKeys();
    void sendWhileConnectingWritesNothing();
    void serverPingIsAnsweredWithSamePayload();
    void serverPongIsReported();
    void responseAndFramesInSameSegment();
    void serverByteAtATimeResponse();
    void remoteCloseEchoesCodeAndReason();
    void localCloseWithEchoingPeer();
    void localCloseWithMutePeerTearsDown();
    void protocolErrorClosesWithDecoderCode();
    void oversizeMessageClosesWith1009();
    void tcpAbortKeepsDefaultCloseCode();
    void rejectedHandshakeReportsBeforeDisconnect();
    void wrongAcceptIsRejected();
    void unexpectedExtensionIsRejected();
    void oversizedHandshakeIsRejected();
    void silentPeerTimesOutHandshake();
    void deleteInsideSlotStopsDelivery();
    void sendInsideSlotIsEchoed();
    void tlsHandshakeWithTrustedCertificate();
    void tlsUntrustedCertificateFails();
    void tlsHostnameMismatchFails();
    void proxyTunnelCarriesHandshake();
    void proxyAuthRequiredFails();
};

void TestRealtimeSocket::handshakeCarriesZaloHeadersInOrder()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) { p.write(acceptResponse(request)); });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(socket.state(), QAbstractSocket::ConnectedState, kWaitMs);

    const QByteArray req = peer.lastRequest();
    const QByteArray prefix = "GET /?t=1 HTTP/1.1\r\nHost: 127.0.0.1:" + QByteArray::number(peer.port())
        + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: ";
    QVERIFY(req.startsWith(prefix));
    const qsizetype keyEnd = prefix.size() + 24;
    QCOMPARE(req.mid(prefix.size(), 24).size(), 24);
    QCOMPARE(req.mid(keyEnd), QByteArray("\r\nOrigin: https://chat.example.test\r\nSec-WebSocket-Version: 13\r\n"
                                         "user-agent: TestAgent/1\r\n"
                                         "accept-language: vi-VN,vi;q=0.9,en-US;q=0.8,en;q=0.7\r\n"
                                         "cache-control: no-cache\r\n"
                                         "cookie: zpw_uin=1; zpw_sek=x\r\n\r\n"));
}

void TestRealtimeSocket::openedSocketDeliversBinaryAndText()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) {
        p.write(acceptResponse(request) + serverFrame(0x82, "hello") + serverFrame(0x81, "t\xC3\xA9xt"));
    });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(rec.binary.size(), 1, kWaitMs);
    QTRY_COMPARE_WITH_TIMEOUT(rec.texts.size(), 1, kWaitMs);
    QCOMPARE(rec.binary.first(), QByteArrayLiteral("hello"));
    QCOMPARE(rec.texts.first(), QString::fromUtf8("t\xC3\xA9xt"));
    QCOMPARE(socket.state(), QAbstractSocket::ConnectedState);
    QCOMPARE(rec.disconnects, 0);
}

void TestRealtimeSocket::clientFramesAreMaskedWithFreshKeys()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) { p.write(acceptResponse(request)); });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(socket.state(), QAbstractSocket::ConnectedState, kWaitMs);

    QCOMPARE(socket.sendBinaryMessage(QByteArrayLiteral("abc")), 3);
    QCOMPARE(socket.sendBinaryMessage(QByteArray(200, 'x')), 200);
    QTRY_COMPARE_WITH_TIMEOUT(peer.frames().size(), 2, kWaitMs);
    QCOMPARE(peer.frames().at(0).opcode, quint8(2));
    QVERIFY(peer.frames().at(0).fin);
    QCOMPARE(peer.frames().at(0).payload, QByteArrayLiteral("abc"));
    QCOMPARE(peer.frames().at(1).payload, QByteArray(200, 'x'));
    QVERIFY(peer.frames().at(0).maskKey != peer.frames().at(1).maskKey);
}

void TestRealtimeSocket::sendWhileConnectingWritesNothing()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) { p.write(acceptResponse(request)); });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QCOMPARE(socket.state(), QAbstractSocket::ConnectingState);
    QCOMPARE(socket.sendBinaryMessage(QByteArrayLiteral("early")), 0);
    QTRY_COMPARE_WITH_TIMEOUT(socket.state(), QAbstractSocket::ConnectedState, kWaitMs);
    QTest::qWait(50);
    QVERIFY(peer.frames().isEmpty());
}

void TestRealtimeSocket::serverPingIsAnsweredWithSamePayload()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) { p.write(acceptResponse(request)); });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(socket.state(), QAbstractSocket::ConnectedState, kWaitMs);
    peer.write(serverFrame(0x89, "ping-data"));
    QTRY_VERIFY_WITH_TIMEOUT(peer.hasFrame(0x0A, "ping-data"), kWaitMs);
    QCOMPARE(socket.state(), QAbstractSocket::ConnectedState);
}

void TestRealtimeSocket::serverPongIsReported()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) { p.write(acceptResponse(request)); });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(socket.state(), QAbstractSocket::ConnectedState, kWaitMs);
    peer.write(serverFrame(0x8A, "pong-data"));
    QTRY_COMPARE_WITH_TIMEOUT(rec.pongs.size(), 1, kWaitMs);
    QCOMPARE(rec.pongs.first(), QByteArrayLiteral("pong-data"));
}

void TestRealtimeSocket::responseAndFramesInSameSegment()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) {
        p.write(acceptResponse(request) + serverFrame(0x82, "one") + serverFrame(0x82, "two"));
    });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(rec.binary.size(), 2, kWaitMs);
    QCOMPARE(rec.binary.at(0), QByteArrayLiteral("one"));
    QCOMPARE(rec.binary.at(1), QByteArrayLiteral("two"));
}

void TestRealtimeSocket::serverByteAtATimeResponse()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) {
        const QByteArray response = acceptResponse(request) + serverFrame(0x82, "slow");
        for (qsizetype i = 0; i < response.size(); ++i) p.write(QByteArray(1, response.at(i)));
    });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(rec.binary.size(), 1, kWaitMs);
    QCOMPARE(rec.binary.first(), QByteArrayLiteral("slow"));
    QCOMPARE(socket.state(), QAbstractSocket::ConnectedState);
}

void TestRealtimeSocket::remoteCloseEchoesCodeAndReason()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) { p.write(acceptResponse(request)); });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(socket.state(), QAbstractSocket::ConnectedState, kWaitMs);
    peer.write(serverFrame(0x88, closePayload(4000, "x")));
    QTRY_COMPARE_WITH_TIMEOUT(rec.disconnects, 1, kWaitMs);
    QVERIFY(peer.hasFrame(0x08, closePayload(4000, "x")));
    QCOMPARE(rec.closeCodeAtDisconnect, quint16(4000));
    QCOMPARE(rec.closeReasonAtDisconnect, QStringLiteral("x"));
    QCOMPARE(socket.state(), QAbstractSocket::UnconnectedState);
}

void TestRealtimeSocket::localCloseWithEchoingPeer()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) { p.write(acceptResponse(request)); });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(socket.state(), QAbstractSocket::ConnectedState, kWaitMs);
    socket.close(3000);
    QTRY_VERIFY_WITH_TIMEOUT(peer.hasFrame(0x08, closePayload(3000)), kWaitMs);
    peer.write(serverFrame(0x88, closePayload(3000)));
    peer.closeClient();
    QTRY_COMPARE_WITH_TIMEOUT(rec.disconnects, 1, kWaitMs);
    QCOMPARE(rec.closeCodeAtDisconnect, quint16(3000));
    QVERIFY(rec.closeReasonAtDisconnect.isEmpty());
}

void TestRealtimeSocket::localCloseWithMutePeerTearsDown()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) { p.write(acceptResponse(request)); });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    socket.setCloseTimeoutForTesting(kFastTimeoutMs);
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(socket.state(), QAbstractSocket::ConnectedState, kWaitMs);
    socket.close(3000);
    QTRY_COMPARE_WITH_TIMEOUT(rec.disconnects, 1, kTeardownWaitMs);
    QVERIFY(peer.hasFrame(0x08, closePayload(3000)));
    QCOMPARE(rec.closeCodeAtDisconnect, quint16(3000));
    QCOMPARE(socket.state(), QAbstractSocket::UnconnectedState);
}

void TestRealtimeSocket::protocolErrorClosesWithDecoderCode()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) {
        p.write(acceptResponse(request) + QByteArray("\x81\x80\x00\x00\x00\x00", 6));
    });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(rec.disconnects, 1, kWaitMs);
    QVERIFY(peer.hasFrame(0x08, closePayload(1002)));
    QCOMPARE(rec.closeCodeAtDisconnect, quint16(1002));
    QCOMPARE(rec.disconnects, 1);
}

void TestRealtimeSocket::oversizeMessageClosesWith1009()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) {
        p.write(acceptResponse(request) + QByteArray("\x82\x7F", 2) + QByteArray("\x00\x00\x00\x00\x01\x00\x00\x01", 8));
    });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(rec.disconnects, 1, kWaitMs);
    QVERIFY(peer.hasFrame(0x08, closePayload(1009)));
    QCOMPARE(rec.closeCodeAtDisconnect, quint16(1009));
}

void TestRealtimeSocket::tcpAbortKeepsDefaultCloseCode()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) {
        p.write(acceptResponse(request) + QByteArray("\x82\x7E\x00\x10", 4) + QByteArray(10, 'a'));
    });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(socket.state(), QAbstractSocket::ConnectedState, kWaitMs);
    QTRY_VERIFY_WITH_TIMEOUT(peer.clientConnected(), kWaitMs);
    peer.dropClient();
    QTRY_COMPARE_WITH_TIMEOUT(rec.disconnects, 1, kWaitMs);
    QCOMPARE(rec.closeCodeAtDisconnect, quint16(1000));
    QVERIFY(!rec.errors.isEmpty());
    QVERIFY(rec.events.indexOf(QStringLiteral("error")) < rec.events.indexOf(QStringLiteral("disconnected")));
}

void TestRealtimeSocket::rejectedHandshakeReportsBeforeDisconnect()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray&) {
        p.write("HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(rec.disconnects, 1, kWaitMs);
    QCOMPARE(socket.errorString(), QStringLiteral("Unhandled http status code: 403 (Forbidden)."));
    QCOMPARE(rec.closeCodeAtDisconnect, quint16(1000));
    QCOMPARE(rec.events, QStringList({QStringLiteral("error"), QStringLiteral("disconnected")}));
    QCOMPARE(socket.state(), QAbstractSocket::UnconnectedState);
}

void TestRealtimeSocket::wrongAcceptIsRejected()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray&) {
        p.write("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                "Sec-WebSocket-Accept: AAAAAAAAAAAAAAAAAAAAAAAAAAA=\r\n\r\n");
    });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(rec.disconnects, 1, kWaitMs);
    QVERIFY(!socket.errorString().isEmpty());
    QCOMPARE(rec.closeCodeAtDisconnect, quint16(1000));
    QCOMPARE(rec.events.first(), QStringLiteral("error"));
}

void TestRealtimeSocket::unexpectedExtensionIsRejected()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) {
        p.write(acceptResponse(request, "Sec-WebSocket-Extensions: permessage-deflate\r\n"));
    });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(rec.disconnects, 1, kWaitMs);
    QCOMPARE(socket.state(), QAbstractSocket::UnconnectedState);
    QVERIFY(!socket.errorString().isEmpty());
}

void TestRealtimeSocket::oversizedHandshakeIsRejected()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray&) {
        p.write("HTTP/1.1 101 Switching Protocols\r\nX-Pad: " + QByteArray(20 * 1024, 'h'));
    });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(rec.disconnects, 1, kWaitMs);
    QCOMPARE(rec.events.first(), QStringLiteral("error"));
}

void TestRealtimeSocket::silentPeerTimesOutHandshake()
{
    RawWsPeer peer;
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    socket.setHandshakeTimeoutForTesting(kFastTimeoutMs);
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(rec.disconnects, 1, kTeardownWaitMs);
    QVERIFY(rec.errors.contains(QAbstractSocket::SocketTimeoutError));
    QCOMPARE(socket.errorString(), QStringLiteral("Realtime handshake timed out."));
    QCOMPARE(rec.closeCodeAtDisconnect, quint16(1000));
}

void TestRealtimeSocket::deleteInsideSlotStopsDelivery()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) {
        p.write(acceptResponse(request) + serverFrame(0x82, "a") + serverFrame(0x82, "b") + serverFrame(0x82, "c")
                + serverFrame(0x82, "d"));
    });
    auto* socket = new RealtimeSocket(QString::fromLatin1(kOrigin));
    int seen = 0;
    QObject::connect(socket, &RealtimeSocket::binaryMessageReceived, socket, [&seen, socket](const QByteArray&) {
        ++seen;
        socket->disconnect();
        socket->deleteLater();
    });
    const QPointer<RealtimeSocket> guard(socket);
    socket->open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(seen, 1, kWaitMs);
    QTest::qWait(50);
    QVERIFY(guard.isNull());
    QCOMPARE(seen, 1);
}

void TestRealtimeSocket::sendInsideSlotIsEchoed()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) {
        p.write(acceptResponse(request) + serverFrame(0x82, "ping"));
    });
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    QObject::connect(&socket, &RealtimeSocket::binaryMessageReceived, &socket, [&socket](const QByteArray& message) {
        socket.sendBinaryMessage(message);
    });
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(peer.frames().size(), 1, kWaitMs);
    QCOMPARE(peer.frames().first().payload, QByteArrayLiteral("ping"));
    QCOMPARE(peer.frames().first().opcode, quint8(2));
}

void TestRealtimeSocket::tlsHandshakeWithTrustedCertificate()
{
    const auto identity = makeLoopbackIdentity();
    QVERIFY(identity.has_value());
    QSslConfiguration server = QSslConfiguration::defaultConfiguration();
    server.setLocalCertificateChain({identity->certificate});
    server.setPrivateKey(identity->key);
    server.setPeerVerifyMode(QSslSocket::VerifyNone);
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) {
        p.write(acceptResponse(request) + serverFrame(0x82, "secure"));
    }, server, true);

    QSslConfiguration client = QSslConfiguration::defaultConfiguration();
    client.setCaCertificates({identity->certificate});
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    socket.setSslConfigurationForTesting(client);
    Recorder rec(socket);
    socket.open(zaloRequest(QUrl(QStringLiteral("wss://localhost:%1/?t=1").arg(peer.port()))));
    QTRY_COMPARE_WITH_TIMEOUT(rec.binary.size(), 1, kWaitMs);
    QCOMPARE(rec.binary.first(), QByteArrayLiteral("secure"));
    QCOMPARE(socket.state(), QAbstractSocket::ConnectedState);
    socket.sendBinaryMessage(QByteArrayLiteral("out"));
    QTRY_VERIFY_WITH_TIMEOUT(peer.hasFrame(0x02, "out"), kWaitMs);
}

void TestRealtimeSocket::tlsUntrustedCertificateFails()
{
    const auto identity = makeLoopbackIdentity();
    QVERIFY(identity.has_value());
    QSslConfiguration server = QSslConfiguration::defaultConfiguration();
    server.setLocalCertificateChain({identity->certificate});
    server.setPrivateKey(identity->key);
    server.setPeerVerifyMode(QSslSocket::VerifyNone);
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) { p.write(acceptResponse(request)); }, server, true);

    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    Recorder rec(socket);
    socket.open(zaloRequest(QUrl(QStringLiteral("wss://localhost:%1/?t=1").arg(peer.port()))));
    QTRY_COMPARE_WITH_TIMEOUT(rec.disconnects, 1, kWaitMs);
    QVERIFY(!rec.errors.isEmpty());
    QCOMPARE(socket.state(), QAbstractSocket::UnconnectedState);
}

void TestRealtimeSocket::tlsHostnameMismatchFails()
{
    const auto identity = makeLoopbackIdentity();
    QVERIFY(identity.has_value());
    QSslConfiguration server = QSslConfiguration::defaultConfiguration();
    server.setLocalCertificateChain({identity->certificate});
    server.setPrivateKey(identity->key);
    server.setPeerVerifyMode(QSslSocket::VerifyNone);
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) { p.write(acceptResponse(request)); }, server, true);

    QSslConfiguration client = QSslConfiguration::defaultConfiguration();
    client.setCaCertificates({identity->certificate});
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    socket.setSslConfigurationForTesting(client);
    Recorder rec(socket);
    socket.open(zaloRequest(QUrl(QStringLiteral("wss://127.0.0.1:%1/?t=1").arg(peer.port()))));
    QTRY_COMPARE_WITH_TIMEOUT(rec.disconnects, 1, kWaitMs);
    QVERIFY(!rec.errors.isEmpty());
    QCOMPARE(socket.state(), QAbstractSocket::UnconnectedState);
}

void TestRealtimeSocket::proxyTunnelCarriesHandshake()
{
    RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) { p.write(acceptResponse(request)); });
    ConnectProxy proxy;
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    socket.setProxy(QNetworkProxy(QNetworkProxy::HttpProxy, QStringLiteral("127.0.0.1"), proxy.port()));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(socket.state(), QAbstractSocket::ConnectedState, kWaitMs);
    QCOMPARE(proxy.authority, QByteArray("127.0.0.1:") + QByteArray::number(peer.port()));
    QCOMPARE(rec.disconnects, 0);
}

void TestRealtimeSocket::proxyAuthRequiredFails()
{
    RawWsPeer peer;
    ConnectProxy proxy;
    proxy.answerStatus = 407;
    RealtimeSocket socket(QString::fromLatin1(kOrigin));
    socket.setProxy(QNetworkProxy(QNetworkProxy::HttpProxy, QStringLiteral("127.0.0.1"), proxy.port()));
    Recorder rec(socket);
    socket.open(zaloRequest(peer.url()));
    QTRY_COMPARE_WITH_TIMEOUT(rec.disconnects, 1, kWaitMs);
    QVERIFY(!rec.errors.isEmpty());
    QCOMPARE(socket.state(), QAbstractSocket::UnconnectedState);
}

QTEST_GUILESS_MAIN(TestRealtimeSocket)
#include "test_realtime_socket.moc"
