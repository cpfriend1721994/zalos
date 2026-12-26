#include <QTest>

#include "network/ws_frame_codec.h"
#include "network/ws_handshake.h"

#include <QRandomGenerator>
#include <QStringDecoder>
#include <utility>

using namespace Zalos::Core;
using namespace Zalos::Core::Network;
using namespace Zalos::Core::Network::WsHandshake;

namespace {

constexpr quint32 kMaskKey = 0x37fa213du;
constexpr qsizetype kSmallFrameCap = 1024;
constexpr qsizetype kSmallMessageCap = 4096;

struct ParsedClientFrame {
    bool valid{false};
    bool fin{false};
    bool masked{false};
    quint8 opcode{0};
    QByteArray payload;
};

ParsedClientFrame parseClientFrame(const QByteArray& frame)
{
    ParsedClientFrame out;
    if (frame.size() < 2) return out;
    const auto* p = reinterpret_cast<const uchar*>(frame.constData());
    out.fin = p[0] & 0x80;
    out.opcode = p[0] & 0x0F;
    out.masked = p[1] & 0x80;
    quint64 length = p[1] & 0x7F;
    qsizetype pos = 2;
    if (length == 126) {
        if (frame.size() < 4) return out;
        length = qFromBigEndian<quint16>(p + 2);
        pos = 4;
    } else if (length == 127) {
        if (frame.size() < 10) return out;
        length = qFromBigEndian<quint64>(p + 2);
        pos = 10;
    }
    if (!out.masked || frame.size() != pos + 4 + qsizetype(length)) return out;
    const uchar mask[4] = {p[pos], p[pos + 1], p[pos + 2], p[pos + 3]};
    pos += 4;
    out.payload.resize(qsizetype(length));
    for (qsizetype i = 0; i < qsizetype(length); ++i) out.payload[i] = char(p[pos + i] ^ mask[i & 3]);
    out.valid = true;
    return out;
}

QByteArray serverFrame(quint8 first, const QByteArray& payload)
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

QByteArray closePayload(quint16 code, const QByteArray& reason = {})
{
    QByteArray out(2, Qt::Uninitialized);
    out[0] = char(code >> 8);
    out[1] = char(code & 0xFF);
    return out + reason;
}

class RecordingSink final : public WsFrameSink {
public:
    void onMessage(WsOpcode opcode, QByteArray payload) override { messages.append({opcode, std::move(payload)}); }
    void onPing(QByteArray payload) override { pings.append(std::move(payload)); }
    void onPong(QByteArray payload) override { pongs.append(std::move(payload)); }
    void onClose(quint16 code, QString reason) override { closes.append({code, std::move(reason)}); }
    void onProtocolError(quint16 closeCode, QString why) override { errors.append({closeCode, std::move(why)}); }

    QList<std::pair<WsOpcode, QByteArray>> messages;
    QList<QByteArray> pings;
    QList<QByteArray> pongs;
    QList<std::pair<quint16, QString>> closes;
    QList<std::pair<quint16, QString>> errors;
};

enum class Feed { All, Bytewise, Random };

void feedAs(WsFrameDecoder& decoder, const QByteArray& stream, Feed mode, QRandomGenerator& rng)
{
    switch (mode) {
    case Feed::All:
        decoder.feed(stream);
        break;
    case Feed::Bytewise:
        for (qsizetype i = 0; i < stream.size(); ++i) decoder.feed(QByteArrayView(stream.constData() + i, 1));
        break;
    case Feed::Random: {
        qsizetype pos = 0;
        while (pos < stream.size()) {
            const qsizetype n = qMin(qsizetype(1 + rng.bounded(7)), stream.size() - pos);
            decoder.feed(QByteArrayView(stream).sliced(pos, n));
            pos += n;
        }
        break;
    }
    }
}

void expectProtocolError(const QByteArray& stream, quint16 code, qsizetype maxFrame = qsizetype(kWsMaxFrameBytes),
                         qsizetype maxMessage = qsizetype(kWsMaxMessageBytes))
{
    for (const Feed mode : {Feed::All, Feed::Bytewise, Feed::Random}) {
        RecordingSink sink;
        WsFrameDecoder decoder(sink, quint64(maxFrame), quint64(maxMessage));
        QRandomGenerator rng(0x5eed1u);
        feedAs(decoder, stream, mode, rng);
        QCOMPARE(sink.errors.size(), 1);
        QCOMPARE(sink.errors.first().first, code);
        QVERIFY(decoder.poisoned());
        QVERIFY(sink.closes.isEmpty());
    }
}

QByteArray textBytes()
{
    return QStringLiteral("Tiếng Việt 🇻🇳").toUtf8();
}

}

class TestWsCodec : public QObject {
    Q_OBJECT

private slots:
    void encoderHeaderFormsRoundTrip();
    void encoderGoldenVector();
    void encoderLengthFormsAndMaskBit();
    void encoderCloseFrames();
    void decoderDeliversSingleAndCoalescedFrames();
    void decoderSplitAtEveryBoundary();
    void decoderFragmentedMessageWithInterleavedPing();
    void decoderTextSplitInsideMultibyteSequence();
    void decoderEmptyBinaryMessage();
    void decoderRejectsMaskedServerFrame();
    void decoderRejectsReservedBits();
    void decoderRejectsUnknownOpcodes();
    void decoderRejectsInvalidControlFrames();
    void decoderRejectsContinuationAndInterruptedMessages();
    void decoderRejectsHugeLengths();
    void decoderEnforcesFrameAndMessageCaps();
    void decoderValidatesUtf8OverWholeMessage();
    void decoderCloseFramePayloadRules();
    void decoderPeerCloseReportsCodeAndReason();
    void decoderPoisonedAfterError();
    void handshakeRequestByteExact();
    void handshakeRequestDefaultAndExplicitPorts();
    void handshakeRejectsHeaderInjection();
    void handshakeAcceptKeyMatchesRfcSample();
    void handshakeResponseOutcomes();
    void handshakeResponseIncompleteUntilTerminator();
    void handshakeResponseLeavesFrameBytesForDecoder();
    void handshakeResponseRejectsOversizedHeaders();
    void handshakeResponseRejectsNegotiatedExtensions();
};

void TestWsCodec::encoderHeaderFormsRoundTrip()
{
    const QList<qsizetype> lengths{0, 1, 125, 126, 127, 65535, 65536, 1024 * 1024};
    QRandomGenerator rng(0xc0deu);
    for (const qsizetype n : lengths) {
        QByteArray payload(n, Qt::Uninitialized);
        for (char& c : payload) c = char(rng.bounded(256));
        const QByteArray frame = WsFrameEncoder::encode(WsOpcode::Binary, payload, true, kMaskKey);
        const ParsedClientFrame parsed = parseClientFrame(frame);
        QVERIFY2(parsed.valid, qPrintable(QStringLiteral("length %1").arg(n)));
        QVERIFY(parsed.fin);
        QCOMPARE(parsed.opcode, quint8(WsOpcode::Binary));
        QCOMPARE(parsed.payload, payload);
    }
}

void TestWsCodec::encoderGoldenVector()
{
    const QByteArray frame = WsFrameEncoder::encode(WsOpcode::Text, QByteArrayLiteral("Hello"), true, kMaskKey);
    QCOMPARE(frame.toHex(), QByteArrayLiteral("818537fa213d7f9f4d5158"));
    const QByteArray unfin = WsFrameEncoder::encode(WsOpcode::Continuation, QByteArrayLiteral("Hello"), false, kMaskKey);
    QCOMPARE(unfin.toHex(), QByteArrayLiteral("008537fa213d7f9f4d5158"));
}

void TestWsCodec::encoderLengthFormsAndMaskBit()
{
    const QByteArray small = WsFrameEncoder::encode(WsOpcode::Binary, QByteArray(125, 'a'), true, kMaskKey);
    QCOMPARE(uchar(small[1]), uchar(0x80 | 125));
    QCOMPARE(small.size(), qsizetype(2 + 4 + 125));

    const QByteArray mid = WsFrameEncoder::encode(WsOpcode::Binary, QByteArray(200, 'a'), true, kMaskKey);
    QCOMPARE(uchar(mid[1]), uchar(0x80 | 126));
    QCOMPARE(uchar(mid[2]), uchar(0x00));
    QCOMPARE(uchar(mid[3]), uchar(0xC8));
    QCOMPARE(mid.size(), qsizetype(4 + 4 + 200));

    const QByteArray big = WsFrameEncoder::encode(WsOpcode::Binary, QByteArray(70000, 'a'), true, kMaskKey);
    QCOMPARE(uchar(big[1]), uchar(0x80 | 127));
    QCOMPARE(qFromBigEndian<quint64>(reinterpret_cast<const uchar*>(big.constData()) + 2), quint64(70000));
    QCOMPARE(big.size(), qsizetype(10 + 4 + 70000));
    QCOMPARE(uchar(big[0]), uchar(0x82));
}

void TestWsCodec::encoderCloseFrames()
{
    const ParsedClientFrame plain = parseClientFrame(WsFrameEncoder::encodeClose(3000, {}, kMaskKey));
    QVERIFY(plain.valid);
    QCOMPARE(plain.opcode, quint8(WsOpcode::Close));
    QCOMPARE(plain.payload.toHex(), QByteArrayLiteral("0bb8"));

    const ParsedClientFrame noStatus = parseClientFrame(WsFrameEncoder::encodeClose(1005, {}, kMaskKey));
    QVERIFY(noStatus.valid);
    QVERIFY(noStatus.payload.isEmpty());

    const ParsedClientFrame truncated = parseClientFrame(
        WsFrameEncoder::encodeClose(1000, QByteArray(200, 'r'), kMaskKey));
    QVERIFY(truncated.valid);
    QCOMPARE(truncated.payload.size(), qsizetype(125));
    QCOMPARE(truncated.payload.left(2).toHex(), QByteArrayLiteral("03e8"));
}

void TestWsCodec::decoderDeliversSingleAndCoalescedFrames()
{
    const QByteArray stream = serverFrame(0x82, "a") + serverFrame(0x82, "bc") + serverFrame(0x82, QByteArray());
    for (const Feed mode : {Feed::All, Feed::Bytewise, Feed::Random}) {
        RecordingSink sink;
        WsFrameDecoder decoder(sink);
        QRandomGenerator rng(0x1234u);
        feedAs(decoder, stream, mode, rng);
        QCOMPARE(sink.messages.size(), 3);
        QCOMPARE(sink.messages.at(0).second, QByteArrayLiteral("a"));
        QCOMPARE(sink.messages.at(1).second, QByteArrayLiteral("bc"));
        QVERIFY(sink.messages.at(2).second.isEmpty());
        QCOMPARE(decoder.bufferedBytes(), qsizetype(0));
    }
}

void TestWsCodec::decoderSplitAtEveryBoundary()
{
    const QByteArray payload(130, 'q');
    const QByteArray stream = serverFrame(0x82, payload);
    for (qsizetype cut = 1; cut < stream.size(); ++cut) {
        RecordingSink sink;
        WsFrameDecoder decoder(sink);
        decoder.feed(QByteArrayView(stream).first(cut));
        QVERIFY(sink.messages.isEmpty());
        decoder.feed(QByteArrayView(stream).sliced(cut));
        QCOMPARE(sink.messages.size(), 1);
        QCOMPARE(sink.messages.first().second, payload);
    }
}

void TestWsCodec::decoderFragmentedMessageWithInterleavedPing()
{
    const QByteArray text = textBytes();
    const qsizetype cut = text.indexOf(QByteArray("\xE1\xBA\xBF")) + 2;
    const QByteArray stream = serverFrame(0x01, text.first(cut)) + serverFrame(0x89, "p")
        + serverFrame(0x80, text.sliced(cut));
    for (const Feed mode : {Feed::All, Feed::Bytewise, Feed::Random}) {
        RecordingSink sink;
        WsFrameDecoder decoder(sink);
        QRandomGenerator rng(0x77u);
        feedAs(decoder, stream, mode, rng);
        QCOMPARE(sink.messages.size(), 1);
        QCOMPARE(sink.messages.first().first, WsOpcode::Text);
        QCOMPARE(sink.messages.first().second, text);
        QCOMPARE(sink.pings.size(), 1);
        QCOMPARE(sink.pings.first(), QByteArrayLiteral("p"));
        QVERIFY(sink.errors.isEmpty());
    }
}

void TestWsCodec::decoderTextSplitInsideMultibyteSequence()
{
    const QByteArray text = textBytes();
    const qsizetype cut = text.indexOf(QByteArray("\xE1\xBA\xBF")) + 1;
    RecordingSink sink;
    WsFrameDecoder decoder(sink);
    decoder.feed(serverFrame(0x01, text.first(cut)));
    decoder.feed(serverFrame(0x80, text.sliced(cut)));
    QCOMPARE(sink.messages.size(), 1);
    QCOMPARE(sink.messages.first().second, text);
    QVERIFY(sink.errors.isEmpty());
}

void TestWsCodec::decoderEmptyBinaryMessage()
{
    RecordingSink sink;
    WsFrameDecoder decoder(sink);
    decoder.feed(serverFrame(0x82, QByteArray()));
    QCOMPARE(sink.messages.size(), 1);
    QCOMPARE(sink.messages.first().first, WsOpcode::Binary);
    QVERIFY(sink.messages.first().second.isEmpty());
}

void TestWsCodec::decoderRejectsMaskedServerFrame()
{
    QByteArray frame = serverFrame(0x82, "abc");
    frame[1] = char(uchar(frame[1]) | 0x80);
    frame.insert(2, QByteArray(4, '\0'));
    expectProtocolError(frame, 1002);
}

void TestWsCodec::decoderRejectsReservedBits()
{
    expectProtocolError(serverFrame(0xC2, "abc"), 1002);
    expectProtocolError(serverFrame(0xA2, "abc"), 1002);
}

void TestWsCodec::decoderRejectsUnknownOpcodes()
{
    for (const quint8 opcode : {quint8(0x3), quint8(0x7), quint8(0xB), quint8(0xF)}) {
        expectProtocolError(serverFrame(0x80 | opcode, "x"), 1002);
    }
}

void TestWsCodec::decoderRejectsInvalidControlFrames()
{
    expectProtocolError(serverFrame(0x09, "p"), 1002);
    expectProtocolError(serverFrame(0x89, QByteArray(126, 'p')), 1002);
    expectProtocolError(serverFrame(0x8A, QByteArray(126, 'p')), 1002);
}

void TestWsCodec::decoderRejectsContinuationAndInterruptedMessages()
{
    expectProtocolError(serverFrame(0x80, "orphan"), 1002);
    expectProtocolError(serverFrame(0x02, "a") + serverFrame(0x81, "b"), 1002);
    expectProtocolError(serverFrame(0x01, "a") + serverFrame(0x02, "b"), 1002);
}

void TestWsCodec::decoderRejectsHugeLengths()
{
    const QByteArray msbSet = QByteArray("\x82\x7F", 2) + QByteArray("\x80\x00\x00\x00\x00\x00\x00\x00", 8);
    expectProtocolError(msbSet, 1002);
}

void TestWsCodec::decoderEnforcesFrameAndMessageCaps()
{
    expectProtocolError(serverFrame(0x82, QByteArray(2000, 'x')), 1009, kSmallFrameCap);

    const QByteArray oversizeHeader = QByteArray("\x82\x7F", 2)
        + QByteArray("\x00\x00\x00\x00\x01\x00\x00\x01", 8);
    expectProtocolError(oversizeHeader, 1009);

    const QByteArray fragments = serverFrame(0x02, QByteArray(3000, 'a')) + serverFrame(0x80, QByteArray(3000, 'b'));
    expectProtocolError(fragments, 1009, qsizetype(kWsMaxFrameBytes), kSmallMessageCap);

    RecordingSink sink;
    WsFrameDecoder decoder(sink, quint64(kSmallMessageCap), quint64(kSmallMessageCap));
    decoder.feed(serverFrame(0x82, QByteArray(kSmallMessageCap, 'z')));
    QCOMPARE(sink.messages.size(), 1);
    QVERIFY(sink.errors.isEmpty());
}

void TestWsCodec::decoderValidatesUtf8OverWholeMessage()
{
    expectProtocolError(serverFrame(0x81, "abc\xFF"), 1007);

    const QByteArray split = serverFrame(0x01, "ab\xC3") + serverFrame(0x80, "(");
    expectProtocolError(split, 1007);
}

void TestWsCodec::decoderCloseFramePayloadRules()
{
    expectProtocolError(serverFrame(0x88, QByteArray("\x03", 1)), 1002);
    for (const quint16 code : {quint16(0), quint16(999), quint16(1004), quint16(1005), quint16(1006),
                               quint16(1015), quint16(1016), quint16(2999), quint16(5000)}) {
        expectProtocolError(serverFrame(0x88, closePayload(code)), 1002);
    }
    expectProtocolError(serverFrame(0x88, closePayload(4000, "\xFF")), 1007);
}

void TestWsCodec::decoderPeerCloseReportsCodeAndReason()
{
    {
        RecordingSink sink;
        WsFrameDecoder decoder(sink);
        decoder.feed(serverFrame(0x88, closePayload(4000, "x")));
        QCOMPARE(sink.closes.size(), 1);
        QCOMPARE(sink.closes.first().first, quint16(4000));
        QCOMPARE(sink.closes.first().second, QStringLiteral("x"));
        QVERIFY(sink.errors.isEmpty());
        QVERIFY(decoder.poisoned());
    }
    {
        RecordingSink sink;
        WsFrameDecoder decoder(sink);
        decoder.feed(serverFrame(0x88, QByteArray()));
        QCOMPARE(sink.closes.size(), 1);
        QCOMPARE(sink.closes.first().first, quint16(1005));
        QVERIFY(sink.closes.first().second.isEmpty());
    }
}

void TestWsCodec::decoderPoisonedAfterError()
{
    RecordingSink sink;
    WsFrameDecoder decoder(sink);
    decoder.feed(serverFrame(0x82, "ok"));
    decoder.feed(serverFrame(0x80, "orphan"));
    QCOMPARE(sink.messages.size(), 1);
    QCOMPARE(sink.errors.size(), 1);
    decoder.feed(serverFrame(0x82, "late"));
    QCOMPARE(sink.messages.size(), 1);
    QCOMPARE(sink.errors.size(), 1);
}

void TestWsCodec::handshakeRequestByteExact()
{
    const Headers headers{{"User-Agent", "TestAgent/1"}, {"Cookie", "a=1"}};
    const auto request = buildRequest(QUrl(QStringLiteral("wss://ws.example.test/?t=1")), headers,
                                      QByteArrayLiteral("https://chat.example.test"),
                                      QByteArrayLiteral("dGhlIHNhbXBsZSBub25jZQ=="));
    QVERIFY(request.has_value());
    QCOMPARE(*request, QByteArray("GET /?t=1 HTTP/1.1\r\n"
                                  "Host: ws.example.test\r\n"
                                  "Upgrade: websocket\r\n"
                                  "Connection: Upgrade\r\n"
                                  "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
                                  "Origin: https://chat.example.test\r\n"
                                  "Sec-WebSocket-Version: 13\r\n"
                                  "user-agent: TestAgent/1\r\n"
                                  "cookie: a=1\r\n"
                                  "\r\n"));
}

void TestWsCodec::handshakeRequestDefaultAndExplicitPorts()
{
    const QByteArray key = QByteArrayLiteral("dGhlIHNhbXBsZSBub25jZQ==");
    const QByteArray origin = QByteArrayLiteral("https://chat.example.test");
    const auto explicitPort = buildRequest(QUrl(QStringLiteral("wss://ws.example.test:8443/")), {}, origin, key);
    QVERIFY(explicitPort.has_value());
    QVERIFY(explicitPort->contains("\r\nHost: ws.example.test:8443\r\n"));

    const auto defaultPort = buildRequest(QUrl(QStringLiteral("wss://ws.example.test:443/")), {}, origin, key);
    QVERIFY(defaultPort.has_value());
    QVERIFY(defaultPort->contains("\r\nHost: ws.example.test\r\n"));

    const auto plainPort = buildRequest(QUrl(QStringLiteral("ws://127.0.0.1:8080")), {}, origin, key);
    QVERIFY(plainPort.has_value());
    QVERIFY(plainPort->startsWith("GET / HTTP/1.1\r\nHost: 127.0.0.1:8080\r\n"));
}

void TestWsCodec::handshakeRejectsHeaderInjection()
{
    const QByteArray key = QByteArrayLiteral("dGhlIHNhbXBsZSBub25jZQ==");
    const QByteArray origin = QByteArrayLiteral("https://chat.example.test");
    const QUrl url(QStringLiteral("wss://ws.example.test/"));
    QVERIFY(!buildRequest(url, {{"Cookie", "a=1\r\nX-Injected: 1"}}, origin, key).has_value());
    QVERIFY(!buildRequest(url, {{"Cookie", QByteArray("a=1\0b", 5)}}, origin, key).has_value());
    QVERIFY(!buildRequest(url, {{"Bad Name", "v"}}, origin, key).has_value());
    QVERIFY(!buildRequest(url, {{"Bad:Name", "v"}}, origin, key).has_value());
}

void TestWsCodec::handshakeAcceptKeyMatchesRfcSample()
{
    QCOMPARE(acceptKeyFor(QByteArrayLiteral("dGhlIHNhbXBsZSBub25jZQ==")), QByteArrayLiteral("s3pPLMBiTxaQ9kYGzzhZRbK+xOo="));
    QCOMPARE(makeKey().size(), qsizetype(24));
    QVERIFY(makeKey() != makeKey());
}

void TestWsCodec::handshakeResponseOutcomes()
{
    const QByteArray key = QByteArrayLiteral("dGhlIHNhbXBsZSBub25jZQ==");
    const QByteArray accept = acceptKeyFor(key);
    const QByteArray good = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                            "Sec-WebSocket-Accept: " + accept + "\r\n\r\n";
    const Result ok = parseResponse(good, key);
    QCOMPARE(ok.status, Status::Ok);
    QCOMPARE(ok.consumed, good.size());

    const QByteArray mismatch = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                                "Sec-WebSocket-Accept: AAAAAAAAAAAAAAAAAAAAAAAAAAA=\r\n\r\n";
    QCOMPARE(parseResponse(mismatch, key).status, Status::Invalid);

    for (const char* line : {"HTTP/1.1 200 OK", "HTTP/1.1 301 Moved Permanently", "HTTP/1.1 403 Forbidden",
                             "HTTP/1.1 426 Upgrade Required"}) {
        const QByteArray response = QByteArray(line) + "\r\nConnection: close\r\n\r\n";
        const Result rejected = parseResponse(response, key);
        QCOMPARE(rejected.status, Status::Rejected);
        QVERIFY(rejected.error.contains(QStringLiteral("Unhandled http status code")));
    }
    const Result forbidden = parseResponse("HTTP/1.1 403 Forbidden\r\n\r\n", key);
    QCOMPARE(forbidden.error, QStringLiteral("Unhandled http status code: 403 (Forbidden)."));

    const QByteArray noUpgrade = "HTTP/1.1 101 Switching Protocols\r\nConnection: Upgrade\r\n"
                                 "Sec-WebSocket-Accept: " + accept + "\r\n\r\n";
    QCOMPARE(parseResponse(noUpgrade, key).status, Status::Invalid);
}

void TestWsCodec::handshakeResponseIncompleteUntilTerminator()
{
    const QByteArray key = QByteArrayLiteral("dGhlIHNhbXBsZSBub25jZQ==");
    const QByteArray full = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                            "Sec-WebSocket-Accept: " + acceptKeyFor(key) + "\r\n\r\n";
    for (qsizetype cut = 1; cut < full.size() - 1; ++cut) {
        const Result partial = parseResponse(QByteArrayView(full).first(cut), key);
        QVERIFY2(partial.status == Status::Incomplete, qPrintable(QStringLiteral("cut %1").arg(cut)));
    }
    QCOMPARE(parseResponse(full, key).status, Status::Ok);
}

void TestWsCodec::handshakeResponseLeavesFrameBytesForDecoder()
{
    const QByteArray key = QByteArrayLiteral("dGhlIHNhbXBsZSBub25jZQ==");
    const QByteArray head = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                            "Sec-WebSocket-Accept: " + acceptKeyFor(key) + "\r\n\r\n";
    const QByteArray frame = serverFrame(0x82, "early");
    const Result result = parseResponse(head + frame, key);
    QCOMPARE(result.status, Status::Ok);
    QCOMPARE(result.consumed, head.size());

    RecordingSink sink;
    WsFrameDecoder decoder(sink);
    decoder.feed(QByteArrayView(head + frame).sliced(result.consumed));
    QCOMPARE(sink.messages.size(), 1);
    QCOMPARE(sink.messages.first().second, QByteArrayLiteral("early"));
}

void TestWsCodec::handshakeResponseRejectsOversizedHeaders()
{
    const QByteArray key = QByteArrayLiteral("dGhlIHNhbXBsZSBub25jZQ==");
    const QByteArray padding = QByteArray(kMaxResponseHeaderBytes, 'h');
    const QByteArray unterminated = "HTTP/1.1 101 Switching Protocols\r\nX-Pad: " + padding;
    QCOMPARE(parseResponse(unterminated, key).status, Status::Invalid);

    const QByteArray terminated = "HTTP/1.1 101 Switching Protocols\r\nX-Pad: " + padding + "\r\n\r\n";
    QCOMPARE(parseResponse(terminated, key).status, Status::Invalid);
}

void TestWsCodec::handshakeResponseRejectsNegotiatedExtensions()
{
    const QByteArray key = QByteArrayLiteral("dGhlIHNhbXBsZSBub25jZQ==");
    const QByteArray accept = acceptKeyFor(key);
    const QByteArray base = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                            "Sec-WebSocket-Accept: " + accept + "\r\n";
    QCOMPARE(parseResponse(base + "Sec-WebSocket-Extensions: permessage-deflate\r\n\r\n", key).status, Status::Invalid);
    QCOMPARE(parseResponse(base + "Sec-WebSocket-Protocol: chat\r\n\r\n", key).status, Status::Invalid);
}

QTEST_APPLESS_MAIN(TestWsCodec)
#include "test_ws_codec.moc"
