#include "core/network/ws_handshake.h"

#include <QCryptographicHash>
#include <QRandomGenerator>

#include <cstring>

namespace Zalos::Core::Network::WsHandshake {

namespace {

constexpr QByteArrayView kAcceptGuid("258EAFA5-E914-47DA-95CA-C5AB0DC85B11");
constexpr QByteArrayView kCrlf("\r\n");
constexpr QByteArrayView kHeaderEnd("\r\n\r\n");

bool isSafeName(QByteArrayView name) {
    if (name.isEmpty()) return false;
    for (const char c : name) {
        const uchar u = uchar(c);
        if (u <= 0x20 || u >= 0x7F || c == ':') return false;
    }
    return true;
}

bool isSafeValue(QByteArrayView value) {
    return value.indexOf('\r') < 0 && value.indexOf('\n') < 0 && value.indexOf('\0') < 0;
}

QByteArray trimmed(QByteArrayView view) {
    return QByteArray(view.data(), view.size()).trimmed();
}

bool hasToken(const QByteArray& list, const char* token) {
    for (const QByteArray& part : list.split(',')) {
        if (part.trimmed().toLower() == token) return true;
    }
    return false;
}

struct Field {
    QByteArray name;
    QByteArray value;
};

QList<Field> parseFields(QByteArrayView block) {
    QList<Field> fields;
    for (const QByteArray& line : QByteArray(block.data(), block.size()).split('\n')) {
        QByteArray row = line.endsWith('\r') ? line.chopped(1) : line;
        if (row.isEmpty()) continue;
        if ((row.startsWith(' ') || row.startsWith('\t')) && !fields.isEmpty()) {
            fields.last().value += ' ' + row.trimmed();
            continue;
        }
        const qsizetype colon = row.indexOf(':');
        if (colon <= 0) continue;
        fields.append(Field{row.left(colon).trimmed().toLower(), trimmed(QByteArrayView(row).sliced(colon + 1))});
    }
    return fields;
}

}

QByteArray makeKey() {
    quint32 words[4];
    QRandomGenerator::system()->fillRange(words, 4);
    QByteArray raw(16, Qt::Uninitialized);
    std::memcpy(raw.data(), words, sizeof(words));
    return raw.toBase64();
}

QByteArray acceptKeyFor(QByteArrayView key) {
    QByteArray joined(key.data(), key.size());
    joined.append(kAcceptGuid.data(), kAcceptGuid.size());
    return QCryptographicHash::hash(joined, QCryptographicHash::Sha1).toBase64();
}

std::optional<QByteArray> buildRequest(const QUrl& url, const Headers& headers, QByteArrayView origin,
                                       QByteArrayView key) {
    const bool secure = url.scheme().compare(QLatin1String("wss"), Qt::CaseInsensitive) == 0;
    const int defaultPort = secure ? 443 : 80;
    QString pathText = url.path(QUrl::FullyEncoded);
    if (pathText.isEmpty()) pathText = QStringLiteral("/");
    QByteArray target = pathText.toUtf8();
    if (url.hasQuery()) target += '?' + url.query(QUrl::FullyEncoded).toUtf8();

    QByteArray host = url.host().toUtf8();
    if (host.contains(':')) host = '[' + host + ']';
    if (url.port() != -1 && url.port() != defaultPort) host += ':' + QByteArray::number(url.port());

    if (!isSafeValue(host) || !isSafeValue(origin) || !isSafeValue(key)) return std::nullopt;

    QByteArray out;
    out += "GET " + target + " HTTP/1.1\r\n";
    out += "Host: " + host + "\r\n";
    out += "Upgrade: websocket\r\n";
    out += "Connection: Upgrade\r\n";
    out += "Sec-WebSocket-Key: " + QByteArray(key.data(), key.size()) + "\r\n";
    out += "Origin: " + QByteArray(origin.data(), origin.size()) + "\r\n";
    out += "Sec-WebSocket-Version: 13\r\n";
    for (const auto& [name, value] : headers) {
        if (!isSafeName(name) || !isSafeValue(value)) return std::nullopt;
        out += name.toLower() + ": " + value + "\r\n";
    }
    out += "\r\n";
    return out;
}

Result parseResponse(QByteArrayView buffer, QByteArrayView key) {
    Result result;
    const QByteArrayView view = buffer;
    const qsizetype end = view.indexOf(kHeaderEnd);
    if (end < 0) {
        if (view.size() > kMaxResponseHeaderBytes) {
            result.status = Status::Invalid;
            result.error = QStringLiteral("Handshake response header block is too large.");
        }
        return result;
    }
    const qsizetype consumed = end + kHeaderEnd.size();
    if (consumed > kMaxResponseHeaderBytes) {
        result.status = Status::Invalid;
        result.error = QStringLiteral("Handshake response header block is too large.");
        return result;
    }

    const qsizetype lineEnd = view.indexOf(kCrlf);
    const QByteArray statusLine = QByteArray(view.data(), lineEnd < 0 ? end : lineEnd);
    if (!statusLine.startsWith("HTTP/1.1 ") || statusLine.size() < 12) {
        result.status = Status::Invalid;
        result.error = QStringLiteral("Handshake response has no HTTP status line.");
        return result;
    }
    const int status = statusLine.mid(9, 3).toInt();
    if (status != 101) {
        const QByteArray reason = statusLine.size() > 13 ? statusLine.mid(13).trimmed() : QByteArray();
        result.status = Status::Rejected;
        result.error = QStringLiteral("Unhandled http status code: %1 (%2).")
                           .arg(status)
                           .arg(QString::fromUtf8(reason));
        return result;
    }

    const qsizetype headersStart = (lineEnd < 0 || lineEnd >= end) ? end : lineEnd + kCrlf.size();
    const QList<Field> fields = parseFields(QByteArrayView(view.data() + headersStart, end - headersStart));
    bool upgrade = false;
    bool connection = false;
    bool accept = false;
    const QByteArray expected = acceptKeyFor(key);
    for (const Field& field : fields) {
        if (field.name == "sec-websocket-extensions" || field.name == "sec-websocket-protocol") {
            result.status = Status::Invalid;
            result.error = QStringLiteral("Handshake response negotiated an unrequested extension.");
            return result;
        }
        if (field.name == "upgrade" && hasToken(field.value, "websocket")) upgrade = true;
        if (field.name == "connection" && hasToken(field.value, "upgrade")) connection = true;
        if (field.name == "sec-websocket-accept" && field.value == expected) accept = true;
    }
    if (!upgrade || !connection || !accept) {
        result.status = Status::Invalid;
        result.error = QStringLiteral("Handshake response does not accept the websocket upgrade.");
        return result;
    }
    result.status = Status::Ok;
    result.consumed = consumed;
    return result;
}

}
