#include "core/network/realtime_socket.h"

#include "core/network/ws_frame_codec.h"
#include "core/network/ws_handshake.h"

#include <QPointer>
#include <QRandomGenerator>
#include <QSslSocket>
#include <QTimer>

#include <memory>

namespace Zalos::Core::Network {

namespace {

constexpr int kDefaultHandshakeTimeoutMs = 15000;
constexpr int kDefaultCloseTimeoutMs = 2000;
constexpr quint16 kDefaultSecurePort = 443;
constexpr quint16 kDefaultPlainPort = 80;

}

struct RealtimeSocket::Impl final : WsFrameSink {
    enum class Phase { Idle, Connecting, Handshaking, Open, Closing };

    Impl(RealtimeSocket* owner, const QString& originText)
        : q(owner), origin(originText.toUtf8()), socket(new QSslSocket(owner)) {
        handshakeTimer.setSingleShot(true);
        closeTimer.setSingleShot(true);
        QObject::connect(&handshakeTimer, &QTimer::timeout, q, [this]() {
            failConnection(QAbstractSocket::SocketTimeoutError, QStringLiteral("Realtime handshake timed out."));
        });
        QObject::connect(&closeTimer, &QTimer::timeout, q, [this]() {
            if (phase == Phase::Closing) abortNow();
        });
        QObject::connect(socket, &QAbstractSocket::connected, q, [this]() {
            if (!secure) onTransportReady();
        });
        QObject::connect(socket, &QSslSocket::encrypted, q, [this]() { onTransportReady(); });
        QObject::connect(socket, &QIODevice::readyRead, q, [this]() { onReadyRead(); });
        QObject::connect(socket, &QAbstractSocket::disconnected, q, [this]() { onSocketDisconnected(); });
        QObject::connect(socket, &QAbstractSocket::errorOccurred, q,
                         [this](QAbstractSocket::SocketError err) { onSocketError(err); });
    }

    void open(const QNetworkRequest& request) {
        if (phase != Phase::Idle) return;
        closeCode = WsClose::Normal;
        closeReason.clear();
        errorText.clear();
        announcePending = true;

        const QUrl url = request.url();
        const QString scheme = url.scheme().toLower();
        if (scheme != QLatin1String("ws") && scheme != QLatin1String("wss")) {
            deferFailure(QStringLiteral("Realtime address must use a websocket scheme."));
            return;
        }
        WsHandshake::Headers headers;
        for (const QByteArray& name : request.rawHeaderList()) headers.append({name, request.rawHeader(name)});

        key = WsHandshake::makeKey();
        const std::optional<QByteArray> built = WsHandshake::buildRequest(url, headers, origin, key);
        if (!built) {
            deferFailure(QStringLiteral("Realtime handshake request has an invalid header."));
            return;
        }
        handshakeRequest = *built;
        secure = scheme == QLatin1String("wss");
        phase = Phase::Connecting;
        handshakeTimer.start(handshakeTimeoutMs);
        if (secure) socket->connectToHostEncrypted(url.host(), url.port(kDefaultSecurePort));
        else socket->connectToHost(url.host(), url.port(kDefaultPlainPort));
    }

    void close(quint16 code, const QString& reason) {
        switch (phase) {
        case Phase::Idle:
        case Phase::Closing:
            return;
        case Phase::Connecting:
        case Phase::Handshaking:
            closeCode = code;
            closeReason = reason;
            abortNow();
            return;
        case Phase::Open:
            closeCode = code;
            closeReason = reason;
            socket->write(WsFrameEncoder::encodeClose(code, reason.toUtf8(), maskKey()));
            beginClosing(true);
            return;
        }
    }

    qint64 sendBinary(const QByteArray& data) {
        if (phase != Phase::Open) return 0;
        socket->write(WsFrameEncoder::encode(WsOpcode::Binary, data, true, maskKey()));
        return data.size();
    }

    QAbstractSocket::SocketState state() const {
        switch (phase) {
        case Phase::Idle:
            return QAbstractSocket::UnconnectedState;
        case Phase::Connecting:
        case Phase::Handshaking:
            return QAbstractSocket::ConnectingState;
        case Phase::Open:
            return QAbstractSocket::ConnectedState;
        case Phase::Closing:
            return QAbstractSocket::ClosingState;
        }
        return QAbstractSocket::UnconnectedState;
    }

    void onMessage(WsOpcode opcode, QByteArray payload) override {
        if (phase != Phase::Open) return;
        if (opcode == WsOpcode::Text) emit q->textMessageReceived(QString::fromUtf8(payload));
        else emit q->binaryMessageReceived(payload);
    }

    void onPing(QByteArray payload) override {
        if (phase != Phase::Open) return;
        socket->write(WsFrameEncoder::encode(WsOpcode::Pong, payload, true, maskKey()));
    }

    void onPong(QByteArray payload) override {
        if (phase != Phase::Open) return;
        emit q->pong(0, payload);
    }

    void onClose(quint16 code, QString reason) override {
        if (phase == Phase::Open) {
            closeCode = code;
            closeReason = reason;
            socket->write(WsFrameEncoder::encodeClose(code, reason.toUtf8(), maskKey()));
            beginClosing(false);
        } else if (phase == Phase::Closing) {
            socket->disconnectFromHost();
        }
    }

    void onProtocolError(quint16 code, QString why) override {
        if (phase != Phase::Open) return;
        errorText = why;
        closeCode = code;
        closeReason.clear();
        socket->write(WsFrameEncoder::encodeClose(code, {}, maskKey()));
        beginClosing(false);
    }

    void onTransportReady() {
        if (phase != Phase::Connecting) return;
        phase = Phase::Handshaking;
        socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);
        socket->setSocketOption(QAbstractSocket::KeepAliveOption, 1);
        socket->write(handshakeRequest);
    }

    void onReadyRead() {
        if (phase == Phase::Handshaking) {
            handshakeBuffer += socket->readAll();
            onHandshakeData();
            return;
        }
        if (phase == Phase::Open || phase == Phase::Closing) {
            const QByteArray data = socket->readAll();
            if (decoder) decoder->feed(data);
        }
    }

    void onHandshakeData() {
        const WsHandshake::Result result = WsHandshake::parseResponse(handshakeBuffer, key);
        switch (result.status) {
        case WsHandshake::Status::Incomplete:
            return;
        case WsHandshake::Status::Rejected:
            failConnection(QAbstractSocket::ConnectionRefusedError, result.error);
            return;
        case WsHandshake::Status::Invalid:
            failConnection(QAbstractSocket::UnknownSocketError, result.error);
            return;
        case WsHandshake::Status::Ok:
            break;
        }
        const QByteArray rest = handshakeBuffer.sliced(result.consumed);
        handshakeBuffer.clear();
        handshakeTimer.stop();
        phase = Phase::Open;
        decoder = std::make_unique<WsFrameDecoder>(*this);
        if (!rest.isEmpty()) decoder->feed(rest);
    }

    void onSocketError(QAbstractSocket::SocketError err) {
        errorText = socket->errorString();
        const QPointer<RealtimeSocket> self(q);
        emit q->errorOccurred(err);
        if (!self) return;
        if (phase == Phase::Connecting || phase == Phase::Handshaking) abortNow();
    }

    void onSocketDisconnected() {
        handshakeTimer.stop();
        closeTimer.stop();
        handshakeBuffer.clear();
        phase = Phase::Idle;
        announceDisconnected();
    }

    void beginClosing(bool waitForPeer) {
        phase = Phase::Closing;
        closeTimer.start(closeTimeoutMs);
        if (!waitForPeer) socket->disconnectFromHost();
    }

    void failConnection(QAbstractSocket::SocketError err, const QString& text) {
        if (phase == Phase::Idle) return;
        errorText = text;
        emit q->errorOccurred(err);
        abortNow();
    }

    void deferFailure(const QString& text) {
        phase = Phase::Connecting;
        QTimer::singleShot(0, q, [this, text]() { failConnection(QAbstractSocket::UnknownSocketError, text); });
    }

    void abortNow() {
        handshakeTimer.stop();
        closeTimer.stop();
        phase = Phase::Idle;
        socket->abort();
        announceDisconnected();
    }

    void announceDisconnected() {
        if (!announcePending) return;
        announcePending = false;
        emit q->disconnected();
    }

    static quint32 maskKey() {
        return QRandomGenerator::system()->generate();
    }

    RealtimeSocket* q;
    QByteArray origin;
    QSslSocket* socket;
    QTimer handshakeTimer;
    QTimer closeTimer;
    Phase phase{Phase::Idle};
    bool secure{false};
    bool announcePending{false};
    int handshakeTimeoutMs{kDefaultHandshakeTimeoutMs};
    int closeTimeoutMs{kDefaultCloseTimeoutMs};
    QByteArray key;
    QByteArray handshakeRequest;
    QByteArray handshakeBuffer;
    std::unique_ptr<WsFrameDecoder> decoder;
    quint16 closeCode{WsClose::Normal};
    QString closeReason;
    QString errorText;
};

RealtimeSocket::RealtimeSocket(const QString& origin, QObject* parent)
    : QObject(parent), m_impl(new Impl(this, origin)) {}

RealtimeSocket::~RealtimeSocket() {
    m_impl->socket->disconnect();
    m_impl->socket->abort();
    delete m_impl;
}

void RealtimeSocket::open(const QNetworkRequest& request) {
    m_impl->open(request);
}

void RealtimeSocket::setProxy(const QNetworkProxy& proxy) {
    m_impl->socket->setProxy(proxy);
}

QAbstractSocket::SocketState RealtimeSocket::state() const {
    return m_impl->state();
}

qint64 RealtimeSocket::sendBinaryMessage(const QByteArray& data) {
    return m_impl->sendBinary(data);
}

void RealtimeSocket::close(quint16 code, const QString& reason) {
    m_impl->close(code, reason);
}

quint16 RealtimeSocket::closeCode() const {
    return m_impl->closeCode;
}

QString RealtimeSocket::closeReason() const {
    return m_impl->closeReason;
}

QString RealtimeSocket::errorString() const {
    return m_impl->errorText;
}

void RealtimeSocket::setSslConfigurationForTesting(const QSslConfiguration& configuration) {
    m_impl->socket->setSslConfiguration(configuration);
}

void RealtimeSocket::setHandshakeTimeoutForTesting(int ms) {
    m_impl->handshakeTimeoutMs = ms;
}

void RealtimeSocket::setCloseTimeoutForTesting(int ms) {
    m_impl->closeTimeoutMs = ms;
}

}
