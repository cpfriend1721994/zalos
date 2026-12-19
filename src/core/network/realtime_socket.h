#pragma once

#include <QAbstractSocket>
#include <QByteArray>
#include <QNetworkProxy>
#include <QNetworkRequest>
#include <QObject>
#include <QSslConfiguration>
#include <QString>

namespace Zalos::Core::Network {

namespace WsClose {
constexpr quint16 Normal = 1000;
constexpr quint16 NoStatus = 1005;
constexpr quint16 Abnormal = 1006;
constexpr quint16 ProtocolError = 1002;
constexpr quint16 InvalidPayload = 1007;
constexpr quint16 TooBig = 1009;
}

class RealtimeSocket : public QObject {
    Q_OBJECT

public:
    explicit RealtimeSocket(const QString& origin, QObject* parent = nullptr);
    ~RealtimeSocket() override;

    void open(const QNetworkRequest& request);
    void setProxy(const QNetworkProxy& proxy);
    QAbstractSocket::SocketState state() const;
    qint64 sendBinaryMessage(const QByteArray& data);
    void close(quint16 code = WsClose::Normal, const QString& reason = {});

    quint16 closeCode() const;
    QString closeReason() const;
    QString errorString() const;

    void setSslConfigurationForTesting(const QSslConfiguration& configuration);
    void setHandshakeTimeoutForTesting(int ms);
    void setCloseTimeoutForTesting(int ms);

signals:
    void binaryMessageReceived(const QByteArray& message);
    void textMessageReceived(const QString& message);
    void pong(quint64 elapsedMs, const QByteArray& payload);
    void errorOccurred(QAbstractSocket::SocketError error);
    void disconnected();

private:
    struct Impl;
    Impl* m_impl;
};

}
