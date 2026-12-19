#include <QtTest>

#include <QRandomGenerator>
#include <stdexcept>
#include <QVector>

#include <zstd.h>

#include "crypto/db_cross.h"
#include "network/url_policy.h"
#include "network/ws_frame_codec.h"
#include "sync/v2/sync_v2_crypto.h"
#include "sync/v2/sync_v2_frames.h"

using namespace Zalos::Core::Sync::V2;
using Zalos::Core::Crypto::DbCross;
using Zalos::Core::Network::UrlPolicy;
using Zalos::Core::Network::WsFrameDecoder;
using Zalos::Core::Network::WsFrameSink;
using Zalos::Core::Network::WsOpcode;
using Zalos::Core::Network::kWsMaxFrameBytes;

namespace {

constexpr int kIterations = 3000;
constexpr int kMaxZstdOutput = 16 * 1024 * 1024;
constexpr int kWsIterations = 200000;

QByteArray randomBytes(QRandomGenerator& rng, int maxLen) {
    QByteArray out(rng.bounded(maxLen + 1), Qt::Uninitialized);
    for (char& c : out) c = char(rng.bounded(256));
    return out;
}

QByteArray mutate(QByteArray data, QRandomGenerator& rng) {
    const int ops = 1 + rng.bounded(4);
    for (int i = 0; i < ops; ++i) {
        switch (rng.bounded(4)) {
        case 0:
            if (!data.isEmpty()) data[rng.bounded(data.size())] = char(rng.bounded(256));
            break;
        case 1:
            if (!data.isEmpty()) data.truncate(rng.bounded(data.size()));
            break;
        case 2:
            data.append(char(rng.bounded(256)));
            break;
        default:
            if (!data.isEmpty()) data.remove(rng.bounded(data.size()), 1);
            break;
        }
    }
    return data;
}

QByteArray frame(const QByteArray& payload) {
    const quint32 n = quint32(payload.size());
    QByteArray out(4, Qt::Uninitialized);
    out[0] = char(n & 0xff);
    out[1] = char((n >> 8) & 0xff);
    out[2] = char((n >> 16) & 0xff);
    out[3] = char((n >> 24) & 0xff);
    return out + payload;
}

template <typename Fn>
void guardedDecode(const char* step, int iteration, Fn&& fn) {
    try {
        fn();
    } catch (const std::runtime_error&) {
    } catch (const std::invalid_argument&) {
    } catch (const std::exception& e) {
        QFAIL(qPrintable(QStringLiteral("%1 threw an undocumented exception at iteration %2: %3")
                             .arg(QString::fromLatin1(step)).arg(iteration).arg(QString::fromUtf8(e.what()))));
    }
}

QByteArray wsFrame(quint8 first, const QByteArray& payload) {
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

class CountingSink final : public WsFrameSink {
public:
    void onMessage(WsOpcode, QByteArray payload) override { delivered += payload.size(); }
    void onPing(QByteArray) override { ++delivered; }
    void onPong(QByteArray) override { ++delivered; }
    void onClose(quint16, QString) override { ++delivered; }
    void onProtocolError(quint16, QString) override { ++delivered; }
    qsizetype delivered{0};
};

bool withinBuffer(QByteArrayView view, const QByteArray& buffer) {
    const char* begin = buffer.constData();
    const char* end = begin + buffer.size();
    return view.data() >= begin && view.data() + view.size() <= end;
}

}

class TestFuzz : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QVERIFY(ZSTD_versionNumber() > 0);
    }

    void syncFramesHoldBoundsUnderMutation() {
        const QByteArray seed = frame(QByteArrayLiteral("first")) + frame(QByteArrayLiteral("second payload"))
            + frame(QByteArrayLiteral("3"));
        QVector<QByteArrayView> frames;
        QVERIFY(splitFrames(seed, &frames));
        QCOMPARE(frames.size(), 3);

        QRandomGenerator rng(0x5eed0001u);
        for (int i = 0; i < kIterations; ++i) {
            const QByteArray input = i % 3 == 0 ? randomBytes(rng, 256) : mutate(seed, rng);
            QVector<QByteArrayView> out;
            if (!splitFrames(input, &out)) continue;
            for (const QByteArrayView& view : std::as_const(out)) {
                QVERIFY2(withinBuffer(view, input), qPrintable(QStringLiteral("frame escapes buffer at iteration %1").arg(i)));
            }
        }
    }

    void protobufParserHoldsBoundsUnderMutation() {
        const QByteArray seed = QByteArray::fromHex("089601120361626c");
        const auto valid = parseProto(seed);
        QVERIFY(valid.has_value());
        QCOMPARE(valid->size(), 2);

        QRandomGenerator rng(0x5eed0002u);
        for (int i = 0; i < kIterations; ++i) {
            const QByteArray input = i % 3 == 0 ? randomBytes(rng, 128) : mutate(seed, rng);
            const auto fields = parseProto(input);
            if (!fields) continue;
            for (const ProtoField& field : std::as_const(*fields)) {
                QVERIFY2(field.bytes.isEmpty() || withinBuffer(field.bytes, input), qPrintable(QStringLiteral("field escapes buffer at iteration %1: %2 (view size %3, data null %4)").arg(i).arg(QString::fromLatin1(input.toHex())).arg(field.bytes.size()).arg(field.bytes.data() == nullptr)));
            }
        }
    }

    void syncChunkParsersSurviveRandomAndMutatedInput() {
        const QByteArray seed = frame(QByteArray::fromHex("089601120361626c"));
        QRandomGenerator rng(0x5eed0003u);
        for (int i = 0; i < kIterations; ++i) {
            const QByteArray input = i % 2 == 0 ? randomBytes(rng, 512) : mutate(seed, rng);
            QVector<ParsedSyncV2Partition> partitions;
            QVector<ParsedSyncV2Conversation> conversations;
            (void)parseSyncV2Chunk(input, &partitions);
            (void)parseSyncV2ConversationChunk(input, &conversations);
        }
    }

    void zstdDecompressSurvivesMutation() {
        const QByteArray text = QByteArray("zalos fuzz fixture ").repeated(120);
        QByteArray compressed(ZSTD_compressBound(text.size()), Qt::Uninitialized);
        const size_t written = ZSTD_compress(compressed.data(), size_t(compressed.size()), text.constData(), size_t(text.size()), 3);
        QVERIFY(!ZSTD_isError(written));
        compressed.truncate(int(written));

        QByteArray out;
        QByteArray detail;
        QCOMPARE(zstdDecompress(compressed, &out, &detail), ZstdStatus::Ok);
        QCOMPARE(out, text);

        QRandomGenerator rng(0x5eed0004u);
        for (int i = 0; i < kIterations; ++i) {
            const QByteArray input = i % 3 == 0 ? randomBytes(rng, 512) : mutate(compressed, rng);
            QByteArray result;
            QByteArray info;
            (void)zstdDecompress(input, &result, &info);
            QVERIFY2(result.size() <= kMaxZstdOutput, qPrintable(QStringLiteral("unbounded output at iteration %1").arg(i)));
        }
    }

    void binNetAndZdbDecodersSurviveRandomInput() {
        QRandomGenerator rng(0x5eed0005u);
        for (int i = 0; i < kIterations; ++i) {
            const QByteArray raw = randomBytes(rng, 192);
            const std::vector<uint8_t> blob(raw.cbegin(), raw.cend());
            const std::vector<uint8_t> key(32, uint8_t(rng.bounded(256)));
            const std::vector<uint8_t> iv(16, uint8_t(rng.bounded(256)));
            std::vector<uint8_t> plain;
            guardedDecode("parseBinNet", i, [&] {
                (void)DbCross::parseBinNet(reinterpret_cast<const uint8_t*>(raw.constData()), size_t(raw.size()));
            });
            guardedDecode("decompressLzma", i, [&] { (void)DbCross::decompressLzma(blob); });
            guardedDecode("decryptAes256Cbc", i, [&] { (void)DbCross::decryptAes256Cbc(blob, key, iv); });
            guardedDecode("decryptAes256CbcChunkedResetIv", i, [&] { (void)DbCross::decryptAes256CbcChunkedResetIv(blob, key, plain); });
        }
    }

    void fuzzWsDecoder() {
        const QByteArray seed = wsFrame(0x82, QByteArrayLiteral("hello")) + wsFrame(0x89, QByteArrayLiteral("p"))
            + wsFrame(0x01, QByteArrayLiteral("te")) + wsFrame(0x80, QByteArrayLiteral("xt"))
            + wsFrame(0x88, QByteArray("\x03\xe8", 2) + QByteArrayLiteral("bye"));
        QRandomGenerator rng(0x5eed0007u);
        for (int i = 0; i < kWsIterations; ++i) {
            const QByteArray input = (i % 2 == 0) ? randomBytes(rng, 256) : mutate(seed, rng);
            CountingSink sink;
            WsFrameDecoder decoder(sink);
            qsizetype cursor = 0;
            while (cursor < input.size()) {
                const qsizetype n = qMin(qsizetype(1 + rng.bounded(9)), input.size() - cursor);
                decoder.feed(QByteArrayView(input).sliced(cursor, n));
                cursor += n;
                QVERIFY2(decoder.bufferedBytes() <= qsizetype(kWsMaxFrameBytes) + 14,
                         qPrintable(QStringLiteral("buffer grew past the frame cap at iteration %1").arg(i)));
            }
        }
    }

    void sanitizedRemoteReferencesNeverPointAtLocalResources() {
        static const QStringList atoms{QStringLiteral("/"), QStringLiteral("\\"), QStringLiteral("~"), QStringLiteral("."),
                                       QStringLiteral(":"), QStringLiteral("file"), QStringLiteral("qrc"), QStringLiteral("image"),
                                       QStringLiteral("https"), QStringLiteral("http"), QStringLiteral("//"), QStringLiteral("c"),
                                       QStringLiteral(" "), QStringLiteral("zalo.me"), QStringLiteral("x"), QStringLiteral("%2F")};
        QRandomGenerator rng(0x5eed0006u);
        for (int i = 0; i < kIterations; ++i) {
            QString input;
            const int parts = 1 + rng.bounded(6);
            for (int p = 0; p < parts; ++p) input += atoms.at(rng.bounded(atoms.size()));

            const QString out = UrlPolicy::sanitizeRemoteReference(input);
            if (out.isEmpty()) continue;
            const QUrl url(out);
            const QString scheme = url.scheme().toLower();
            const QString message = QStringLiteral("input '%1' produced '%2'").arg(input, out);
            QVERIFY2(!out.startsWith(QLatin1Char('/')) && !out.startsWith(QLatin1Char('\\'))
                         && !out.startsWith(QLatin1Char('~')) && !out.startsWith(QLatin1Char('.')), qPrintable(message));
            QVERIFY2(scheme != QLatin1String("file") && scheme != QLatin1String("qrc") && scheme != QLatin1String("image"),
                     qPrintable(message));
            QVERIFY2(scheme.size() != 1, qPrintable(message));
            QVERIFY2(!url.isLocalFile(), qPrintable(message));
        }
    }
};

QTEST_APPLESS_MAIN(TestFuzz)
#include "test_fuzz.moc"
