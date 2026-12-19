#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QString>
#include <QtGlobal>

namespace Zalos::Core::Network {

enum class WsOpcode : quint8 {
    Continuation = 0x0,
    Text = 0x1,
    Binary = 0x2,
    Close = 0x8,
    Ping = 0x9,
    Pong = 0xA,
};

constexpr quint64 kWsMaxFrameBytes = 16ull * 1024 * 1024;
constexpr quint64 kWsMaxMessageBytes = 64ull * 1024 * 1024;

class WsFrameEncoder {
public:
    static QByteArray encode(WsOpcode opcode, QByteArrayView payload, bool fin, quint32 maskKey);
    static QByteArray encodeClose(quint16 code, QByteArrayView reason, quint32 maskKey);
    static bool isSendableCloseCode(quint16 code);
};

class WsFrameSink {
public:
    virtual ~WsFrameSink() = default;
    virtual void onMessage(WsOpcode opcode, QByteArray payload) = 0;
    virtual void onPing(QByteArray payload) = 0;
    virtual void onPong(QByteArray payload) = 0;
    virtual void onClose(quint16 code, QString reason) = 0;
    virtual void onProtocolError(quint16 closeCode, QString why) = 0;
};

class WsFrameDecoder {
public:
    explicit WsFrameDecoder(WsFrameSink& sink, quint64 maxFrameBytes = kWsMaxFrameBytes,
                            quint64 maxMessageBytes = kWsMaxMessageBytes);

    void feed(QByteArrayView data);
    bool poisoned() const { return m_poisoned; }
    qsizetype bufferedBytes() const { return m_buffer.size() - m_offset; }

private:
    void drain();
    bool handleFrame(WsOpcode opcode, bool fin, QByteArrayView payload);
    bool handleClose(QByteArrayView payload);
    bool appendFragment(WsOpcode opcode, bool fin, QByteArrayView payload);
    bool fail(quint16 closeCode, const char* why);

    WsFrameSink& m_sink;
    quint64 m_maxFrameBytes;
    quint64 m_maxMessageBytes;
    QByteArray m_buffer;
    qsizetype m_offset{0};
    QByteArray m_message;
    WsOpcode m_messageOpcode{WsOpcode::Binary};
    bool m_inMessage{false};
    bool m_poisoned{false};
};

}
