#include "core/network/ws_frame_codec.h"

#include <cstring>
#include <utility>

namespace Zalos::Core::Network {

namespace {

constexpr qsizetype kMaxClosePayloadBytes = 125;
constexpr qsizetype kMaxCloseReasonBytes = kMaxClosePayloadBytes - 2;

bool isKnownOpcode(quint8 opcode) {
    return opcode == 0x0 || opcode == 0x1 || opcode == 0x2 || opcode == 0x8 || opcode == 0x9 || opcode == 0xA;
}

bool isValidReceivedCloseCode(quint16 code) {
    return (code >= 1000 && code <= 1003) || (code >= 1007 && code <= 1014) || (code >= 3000 && code <= 4999);
}

bool isValidUtf8(QByteArrayView bytes) {
    const auto* p = reinterpret_cast<const quint8*>(bytes.data());
    const qsizetype n = bytes.size();
    qsizetype i = 0;
    while (i < n) {
        const quint8 lead = p[i];
        if (lead < 0x80) {
            ++i;
            continue;
        }
        qsizetype len = 0;
        quint8 lo = 0x80;
        quint8 hi = 0xBF;
        if (lead >= 0xC2 && lead <= 0xDF) {
            len = 2;
        } else if (lead >= 0xE0 && lead <= 0xEF) {
            len = 3;
            if (lead == 0xE0) lo = 0xA0;
            if (lead == 0xED) hi = 0x9F;
        } else if (lead >= 0xF0 && lead <= 0xF4) {
            len = 4;
            if (lead == 0xF0) lo = 0x90;
            if (lead == 0xF4) hi = 0x8F;
        } else {
            return false;
        }
        if (i + len > n) return false;
        if (p[i + 1] < lo || p[i + 1] > hi) return false;
        for (qsizetype k = 2; k < len; ++k) {
            if (p[i + k] < 0x80 || p[i + k] > 0xBF) return false;
        }
        i += len;
    }
    return true;
}

}

bool WsFrameEncoder::isSendableCloseCode(quint16 code) {
    return isValidReceivedCloseCode(code);
}

QByteArray WsFrameEncoder::encode(WsOpcode opcode, QByteArrayView payload, bool fin, quint32 maskKey) {
    const qsizetype n = payload.size();
    qsizetype headerSize = 2 + 4;
    if (n > 0xFFFF) headerSize += 8;
    else if (n >= 126) headerSize += 2;

    QByteArray out(headerSize + n, Qt::Uninitialized);
    auto* d = reinterpret_cast<uchar*>(out.data());
    d[0] = uchar((fin ? 0x80 : 0x00) | (uchar(opcode) & 0x0F));
    qsizetype pos = 1;
    if (n < 126) {
        d[pos++] = uchar(0x80 | n);
    } else if (n <= 0xFFFF) {
        d[pos++] = uchar(0x80 | 126);
        qToBigEndian<quint16>(quint16(n), d + pos);
        pos += 2;
    } else {
        d[pos++] = uchar(0x80 | 127);
        qToBigEndian<quint64>(quint64(n), d + pos);
        pos += 8;
    }
    uchar mask[4];
    qToBigEndian<quint32>(maskKey, mask);
    std::memcpy(d + pos, mask, 4);
    pos += 4;
    const auto* src = reinterpret_cast<const uchar*>(payload.data());
    for (qsizetype i = 0; i < n; ++i) d[pos + i] = uchar(src[i] ^ mask[i & 3]);
    return out;
}

QByteArray WsFrameEncoder::encodeClose(quint16 code, QByteArrayView reason, quint32 maskKey) {
    QByteArray payload;
    if (isSendableCloseCode(code)) {
        payload.resize(2);
        qToBigEndian<quint16>(code, reinterpret_cast<uchar*>(payload.data()));
        QByteArray bytes(reason.data(), reason.size());
        if (bytes.size() > kMaxCloseReasonBytes) {
            qsizetype cut = kMaxCloseReasonBytes;
            while (cut > 0 && (uchar(bytes[cut]) & 0xC0) == 0x80) --cut;
            bytes.truncate(cut);
        }
        payload += bytes;
    }
    return encode(WsOpcode::Close, payload, true, maskKey);
}

WsFrameDecoder::WsFrameDecoder(WsFrameSink& sink, quint64 maxFrameBytes, quint64 maxMessageBytes)
    : m_sink(sink), m_maxFrameBytes(maxFrameBytes), m_maxMessageBytes(maxMessageBytes) {}

void WsFrameDecoder::feed(QByteArrayView data) {
    if (m_poisoned || data.isEmpty()) return;
    m_buffer.append(data.data(), data.size());
    drain();
}

void WsFrameDecoder::drain() {
    while (!m_poisoned) {
        const qsizetype avail = m_buffer.size() - m_offset;
        if (avail < 2) break;
        const auto* p = reinterpret_cast<const uchar*>(m_buffer.constData()) + m_offset;
        const uchar b0 = p[0];
        const uchar b1 = p[1];
        if (b0 & 0x70) {
            fail(1002, "reserved bits set without a negotiated extension");
            break;
        }
        if (b1 & 0x80) {
            fail(1002, "server frame is masked");
            break;
        }
        const quint8 opcode = b0 & 0x0F;
        if (!isKnownOpcode(opcode)) {
            fail(1002, "unknown opcode");
            break;
        }
        const bool fin = b0 & 0x80;
        const bool control = opcode >= 0x8;
        qsizetype headerSize = 2;
        quint64 length = b1 & 0x7F;
        if (length == 126) headerSize = 4;
        else if (length == 127) headerSize = 10;
        if (avail < headerSize) break;
        if (length == 126) {
            length = qFromBigEndian<quint16>(p + 2);
        } else if (length == 127) {
            length = qFromBigEndian<quint64>(p + 2);
            if (length >> 63) {
                fail(1002, "64-bit length has the most significant bit set");
                break;
            }
        }
        if (control && (!fin || length > 125)) {
            fail(1002, "invalid control frame");
            break;
        }
        if (length > m_maxFrameBytes) {
            fail(1009, "frame exceeds the per-frame limit");
            break;
        }
        if (quint64(avail - headerSize) < length) break;
        const QByteArrayView payload(reinterpret_cast<const char*>(p + headerSize), qsizetype(length));
        m_offset += headerSize + qsizetype(length);
        if (!handleFrame(WsOpcode(opcode), fin, payload)) break;
    }
    if (m_offset == m_buffer.size()) {
        m_buffer.clear();
        m_offset = 0;
    } else if (m_offset > m_buffer.size() / 2) {
        m_buffer.remove(0, m_offset);
        m_offset = 0;
    }
}

bool WsFrameDecoder::handleFrame(WsOpcode opcode, bool fin, QByteArrayView payload) {
    switch (opcode) {
    case WsOpcode::Ping:
        m_sink.onPing(QByteArray(payload.data(), payload.size()));
        return true;
    case WsOpcode::Pong:
        m_sink.onPong(QByteArray(payload.data(), payload.size()));
        return true;
    case WsOpcode::Close:
        return handleClose(payload);
    case WsOpcode::Continuation:
    case WsOpcode::Text:
    case WsOpcode::Binary:
        return appendFragment(opcode, fin, payload);
    }
    return fail(1002, "unknown opcode");
}

bool WsFrameDecoder::handleClose(QByteArrayView payload) {
    if (payload.isEmpty()) {
        m_poisoned = true;
        m_sink.onClose(1005, QString());
        return false;
    }
    if (payload.size() == 1) return fail(1002, "close payload is one byte");
    const auto code = qFromBigEndian<quint16>(reinterpret_cast<const uchar*>(payload.data()));
    if (!isValidReceivedCloseCode(code)) return fail(1002, "invalid close code");
    const QByteArrayView reasonBytes = payload.sliced(2);
    if (!isValidUtf8(reasonBytes)) return fail(1007, "close reason is not UTF-8");
    m_poisoned = true;
    m_sink.onClose(code, QString::fromUtf8(reasonBytes));
    return false;
}

bool WsFrameDecoder::appendFragment(WsOpcode opcode, bool fin, QByteArrayView payload) {
    if (opcode == WsOpcode::Continuation) {
        if (!m_inMessage) return fail(1002, "continuation without a started message");
    } else {
        if (m_inMessage) return fail(1002, "new data frame inside a fragmented message");
        m_messageOpcode = opcode;
    }

    if (!m_inMessage && fin) {
        if (quint64(payload.size()) > m_maxMessageBytes) return fail(1009, "message exceeds the size limit");
        if (opcode == WsOpcode::Text && !isValidUtf8(payload)) return fail(1007, "text message is not UTF-8");
        m_sink.onMessage(opcode, QByteArray(payload.data(), payload.size()));
        return true;
    }

    if (quint64(m_message.size()) + quint64(payload.size()) > m_maxMessageBytes) {
        return fail(1009, "message exceeds the size limit");
    }
    m_message.append(payload.data(), payload.size());
    m_inMessage = !fin;
    if (!fin) return true;

    QByteArray message = std::move(m_message);
    m_message.clear();
    if (m_messageOpcode == WsOpcode::Text && !isValidUtf8(message)) return fail(1007, "text message is not UTF-8");
    m_sink.onMessage(m_messageOpcode, std::move(message));
    return true;
}

bool WsFrameDecoder::fail(quint16 closeCode, const char* why) {
    m_poisoned = true;
    m_sink.onProtocolError(closeCode, QString::fromLatin1(why));
    return false;
}

}
