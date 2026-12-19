#pragma once

#include <QByteArray>
#include <QHash>
#include <QHostAddress>
#include <QList>
#include <QPointer>
#include <QSslConfiguration>
#include <QSslSocket>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>
#include <QtEndian>

#include "network/ws_handshake.h"

#include <functional>
#include <utility>

namespace TestSupport::Ws {

struct ClientFrame {
    bool fin{false};
    quint8 opcode{0};
    quint32 maskKey{0};
    QByteArray payload;
};

inline QByteArray serverFrame(quint8 first, const QByteArray& payload)
{
    QByteArray out;
    out.append(char(first));
    const qsizetype n = payload.size();
    if (n < 126) {
        out.append(char(n));
    } else if (n <= 0xFFFF) {
        out.append(char(126));
        out.append(char((n >> 8) & 0xFF));
        out.append(char(n & 0xFF));
    } else {
        out.append(char(127));
        for (int shift = 56; shift >= 0; shift -= 8) out.append(char((quint64(n) >> shift) & 0xFF));
    }
    return out + payload;
}

inline QByteArray closePayload(quint16 code, const QByteArray& reason = {})
{
    QByteArray out(2, Qt::Uninitialized);
    out[0] = char(code >> 8);
    out[1] = char(code & 0xFF);
    return out + reason;
}

inline QByteArray acceptResponse(const QByteArray& request, const QByteArray& extraHeaders = {})
{
    const QByteArray marker = "Sec-WebSocket-Key: ";
    const qsizetype at = request.indexOf(marker) + marker.size();
    const QByteArray key = request.mid(at, request.indexOf("\r\n", at) - at);
    return "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
           "Sec-WebSocket-Accept: " + Zalos::Core::Network::WsHandshake::acceptKeyFor(key) + "\r\n"
           + extraHeaders + "\r\n";
}

inline QList<ClientFrame> takeClientFrames(QByteArray& buffer)
{
    QList<ClientFrame> out;
    while (buffer.size() >= 2) {
        const auto* p = reinterpret_cast<const uchar*>(buffer.constData());
        if (!(p[1] & 0x80)) break;
        quint64 length = p[1] & 0x7F;
        qsizetype pos = 2;
        if (length == 126) {
            if (buffer.size() < 4) break;
            length = qFromBigEndian<quint16>(p + 2);
            pos = 4;
        } else if (length == 127) {
            if (buffer.size() < 10) break;
            length = qFromBigEndian<quint64>(p + 2);
            pos = 10;
        }
        if (buffer.size() < pos + 4 + qsizetype(length)) break;
        ClientFrame frame;
        frame.fin = p[0] & 0x80;
        frame.opcode = p[0] & 0x0F;
        frame.maskKey = qFromBigEndian<quint32>(p + pos);
        pos += 4;
        const uchar mask[4] = {uchar(frame.maskKey >> 24), uchar(frame.maskKey >> 16), uchar(frame.maskKey >> 8),
                               uchar(frame.maskKey)};
        frame.payload.resize(qsizetype(length));
        for (quint64 i = 0; i < length; ++i) frame.payload[qsizetype(i)] = char(p[pos + qsizetype(i)] ^ mask[i & 3]);
        out.append(frame);
        buffer.remove(0, pos + qsizetype(length));
    }
    return out;
}

class PeerServer final : public QTcpServer {
public:
    PeerServer(bool tls, const QSslConfiguration& configuration)
        : m_tls(tls), m_configuration(configuration) {}

protected:
    void incomingConnection(qintptr handle) override
    {
        if (!m_tls) {
            QTcpServer::incomingConnection(handle);
            return;
        }
        auto* socket = new QSslSocket(this);
        socket->setSslConfiguration(m_configuration);
        socket->setSocketDescriptor(handle, QAbstractSocket::ConnectedState);
        addPendingConnection(socket);
    }

private:
    bool m_tls;
    QSslConfiguration m_configuration;
};

class RawWsPeer {
public:
    using Script = std::function<void(RawWsPeer&, const QByteArray& request)>;

    explicit RawWsPeer(Script script = {}, const QSslConfiguration& tls = {}, bool useTls = false)
        : m_script(std::move(script)), m_server(useTls, tls), m_tls(useTls) {
        m_server.listen(QHostAddress::LocalHost, 0);
        QObject::connect(&m_server, &QTcpServer::newConnection, &m_server, [this]() {
            while (QTcpSocket* socket = m_server.nextPendingConnection()) {
                socket->setParent(&m_server);
                if (auto* secure = qobject_cast<QSslSocket*>(socket)) secure->startServerEncryption();
                QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket]() { onReadyRead(socket); });
                QObject::connect(socket, &QTcpSocket::disconnected, socket, [this, socket]() {
                    m_connections.remove(socket);
                    socket->deleteLater();
                });
                ++m_accepted;
            }
        });
    }

    ~RawWsPeer() {
        for (QTcpSocket* socket : m_server.findChildren<QTcpSocket*>()) socket->disconnect();
    }

    RawWsPeer(const RawWsPeer&) = delete;
    RawWsPeer& operator=(const RawWsPeer&) = delete;

    bool listening() const { return m_server.isListening(); }
    quint16 port() const { return m_server.serverPort(); }
    int accepted() const { return m_accepted; }
    bool clientConnected() const { return m_current && m_current->state() == QAbstractSocket::ConnectedState; }

    QUrl url(const QString& path = QStringLiteral("/?t=1")) const {
        return QUrl(QStringLiteral("%1://127.0.0.1:%2%3").arg(m_tls ? "wss" : "ws").arg(m_server.serverPort()).arg(path));
    }

    const QByteArray& lastRequest() const { return m_request; }
    const QList<ClientFrame>& frames() const { return m_frames; }

    bool hasFrame(quint8 opcode, const QByteArray& payload) const {
        for (const ClientFrame& frame : m_frames) {
            if (frame.opcode == opcode && frame.payload == payload) return true;
        }
        return false;
    }

    void write(const QByteArray& bytes) {
        if (m_current) m_current->write(bytes);
    }

    void dropClient() {
        if (m_current) m_current->abort();
    }

    void closeClient() {
        if (m_current) m_current->disconnectFromHost();
    }

private:
    struct Connection {
        QByteArray inbound;
        bool shaken{false};
    };

    void onReadyRead(QTcpSocket* socket) {
        m_current = socket;
        m_connections[socket].inbound += socket->readAll();
        if (!m_connections[socket].shaken) {
            const qsizetype end = m_connections[socket].inbound.indexOf("\r\n\r\n");
            if (end < 0) return;
            m_request = m_connections[socket].inbound.left(end + 4);
            m_connections[socket].inbound.remove(0, end + 4);
            m_connections[socket].shaken = true;
            if (m_script) m_script(*this, m_request);
        }
        if (!m_connections.contains(socket)) return;
        m_frames.append(takeClientFrames(m_connections[socket].inbound));
    }

    Script m_script;
    PeerServer m_server;
    bool m_tls;
    QPointer<QTcpSocket> m_current;
    QHash<QTcpSocket*, Connection> m_connections;
    QByteArray m_request;
    QList<ClientFrame> m_frames;
    int m_accepted{0};
};

}
