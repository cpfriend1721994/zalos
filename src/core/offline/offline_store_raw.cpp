#include "offline_store.h"

#include "offline_store_internal.h"

#include <QJsonDocument>
#include <QUrl>
#include <QtEndian>

#include <memory>
#include <zstd.h>

namespace Zalos::Core::Offline {

using namespace StoreInternal;

QJsonObject ZaloOfflineStore::recalledRaw(const QJsonObject& raw) {
    static const QLatin1String keys[] = {QLatin1String("msgId"), QLatin1String("cliMsgId"), QLatin1String("globalMsgId"),
                                         QLatin1String("uidFrom"), QLatin1String("idTo"), QLatin1String("ts"),
                                         QLatin1String("msgType")};
    QJsonObject out;
    for (const QLatin1String& key : keys) {
        const QJsonValue value = raw.value(key);
        if (!value.isUndefined() && !value.isNull()) out.insert(key, value);
    }
    return out;
}

namespace {
struct ZstdContexts {
    ZSTD_CCtx* cctx = ZSTD_createCCtx();
    ZSTD_DCtx* dctx = ZSTD_createDCtx();
    ZstdContexts() = default;
    ZstdContexts(const ZstdContexts&) = delete;
    ZstdContexts& operator=(const ZstdContexts&) = delete;
    ~ZstdContexts() {
        ZSTD_freeCCtx(cctx);
        ZSTD_freeDCtx(dctx);
    }
};

ZstdContexts& zstdContexts() {
    thread_local ZstdContexts contexts;
    return contexts;
}
}

QByteArray ZaloOfflineStore::encodeRaw(const QJsonObject& raw) {
    if (raw.isEmpty()) return {};
    const QByteArray json = QJsonDocument(raw).toJson(QJsonDocument::Compact);
    const size_t bound = ZSTD_compressBound(static_cast<size_t>(json.size()));
    QByteArray out(static_cast<qsizetype>(bound), Qt::Uninitialized);
    ZSTD_CCtx* cctx = zstdContexts().cctx;
    if (!cctx) return {};
    const size_t written =
        ZSTD_compressCCtx(cctx, out.data(), bound, json.constData(), static_cast<size_t>(json.size()), 3);
    if (ZSTD_isError(written)) return {};
    out.resize(static_cast<qsizetype>(written));
    return out;
}

QJsonObject ZaloOfflineStore::decodeRaw(const QVariant& stored) {
    if (!stored.isValid() || stored.isNull()) return {};
    QByteArray bytes;
    if (stored.typeId() == QMetaType::QByteArray) {
        bytes = stored.toByteArray();
        if (!bytes.isEmpty() && bytes.at(0) != '{') {
            if (bytes.size() < 4) return {};
            const auto b0 = static_cast<unsigned char>(bytes.at(0));
            const auto b1 = static_cast<unsigned char>(bytes.at(1));
            const auto b2 = static_cast<unsigned char>(bytes.at(2));
            const auto b3 = static_cast<unsigned char>(bytes.at(3));
            if (b0 == 0x28 && b1 == 0xB5 && b2 == 0x2F && b3 == 0xFD) {
                constexpr unsigned long long kMaxRawSize = 16ULL * 1024ULL * 1024ULL;
                const unsigned long long contentSize =
                    ZSTD_getFrameContentSize(bytes.constData(), static_cast<size_t>(bytes.size()));
                if (contentSize == ZSTD_CONTENTSIZE_ERROR) return {};
                if (contentSize != ZSTD_CONTENTSIZE_UNKNOWN) {
                    if (contentSize == 0 || contentSize > kMaxRawSize) return {};
                    QByteArray decompressed(static_cast<qsizetype>(contentSize), Qt::Uninitialized);
                    ZSTD_DCtx* dctx = zstdContexts().dctx;
                    if (!dctx) return {};
                    const size_t res = ZSTD_decompressDCtx(dctx, decompressed.data(), static_cast<size_t>(contentSize),
                                                           bytes.constData(), static_cast<size_t>(bytes.size()));
                    if (ZSTD_isError(res)) return {};
                    decompressed.resize(static_cast<qsizetype>(res));
                    bytes = std::move(decompressed);
                } else {
                    std::unique_ptr<ZSTD_DStream, decltype(&ZSTD_freeDStream)> stream(ZSTD_createDStream(),
                                                                                      &ZSTD_freeDStream);
                    if (!stream) return {};
                    ZSTD_DCtx_setParameter(stream.get(), ZSTD_d_windowLogMax, 24);
                    ZSTD_inBuffer in{bytes.constData(), static_cast<size_t>(bytes.size()), 0};
                    const unsigned long long initial =
                        qMax<unsigned long long>(static_cast<unsigned long long>(bytes.size()) * 4ULL, 4096ULL);
                    QByteArray decompressed(static_cast<qsizetype>(qMin<unsigned long long>(initial, kMaxRawSize)),
                                            Qt::Uninitialized);
                    size_t produced = 0;
                    size_t remaining = 1;
                    while (remaining != 0 || in.pos < in.size) {
                        if (produced == static_cast<size_t>(decompressed.size())) {
                            if (static_cast<unsigned long long>(decompressed.size()) >= kMaxRawSize) return {};
                            decompressed.resize(static_cast<qsizetype>(qMin<unsigned long long>(
                                static_cast<unsigned long long>(decompressed.size()) * 2ULL, kMaxRawSize)));
                        }
                        ZSTD_outBuffer outBuf{decompressed.data(), static_cast<size_t>(decompressed.size()), produced};
                        const size_t inBefore = in.pos;
                        remaining = ZSTD_decompressStream(stream.get(), &outBuf, &in);
                        if (ZSTD_isError(remaining)) return {};
                        const bool progressed = outBuf.pos != produced || in.pos != inBefore;
                        produced = outBuf.pos;
                        if (!progressed &&
                            ((in.pos == in.size && remaining != 0) ||
                             (in.pos < in.size && produced < static_cast<size_t>(decompressed.size())))) {
                            return {};
                        }
                    }
                    decompressed.resize(static_cast<qsizetype>(produced));
                    bytes = std::move(decompressed);
                }
            } else {
                const quint32 expectedSize = qFromBigEndian<quint32>(bytes.constData());
                if (expectedSize > 16u * 1024u * 1024u) return {};
                bytes = qUncompress(bytes);
            }
        }
    } else {
        bytes = stored.toString().toUtf8();
    }
    return bytes.isEmpty() ? QJsonObject() : QJsonDocument::fromJson(bytes).object();
}

bool ZaloOfflineStore::isAnimatedImageHref(const QString& msgType, const QString& href) {
    if (href.isEmpty()) return false;
    if (msgType == QLatin1String("chat.gif")) return true;
    const QUrl hrefUrl(href);
    const QString hrefPath = hrefUrl.path().toLower();
    const QString hrefHost = hrefUrl.host().toLower();
    return hrefPath.endsWith(QLatin1String(".gif")) || hrefPath.endsWith(QLatin1String("_gif"))
           || hrefHost.contains(QLatin1String("zgif")) || hrefHost.contains(QLatin1String("zalo-gif"));
}

qint64 ZaloOfflineStore::expiryOf(const QJsonObject& raw, qint64 ts) {
    static const QSet<QString> broadcast{QStringLiteral("chat.webcontent"), QStringLiteral("chat.webcontent.v2"),
                                         QStringLiteral("chat.list.action"), QStringLiteral("chat.ecard")};
    if (ts <= 0 || broadcast.contains(raw.value("msgType").toString())) return 0;
    const qint64 ttl = raw.value("ttl").toVariant().toLongLong();
    return ttl > 0 ? ts + ttl : 0;
}

}
