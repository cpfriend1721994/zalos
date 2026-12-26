#include "h264_codec.h"

#include <QImage>
#include <QScopeGuard>
#include <QVarLengthArray>
#include <QVector>
#include <cstring>
#include <dlfcn.h>

#ifdef ZALOS_HAVE_OPENH264
#include <wels/codec_api.h>
#endif

namespace Zalos::Core::Call {

namespace {
constexpr int kMaxI420Side = 4096;
}

#ifdef ZALOS_HAVE_OPENH264
namespace {

struct LayerBSInfo24 {
    unsigned char uiTemporalId;
    unsigned char uiSpatialId;
    unsigned char uiQualityId;
    EVideoFrameType eFrameType;
    unsigned char uiLayerType;
    int iSubSeqId;
    int iNalCount;
    int* pNalLengthInByte;
    unsigned char* pBsBuf;
};
struct FrameBSInfo24 {
    int iLayerNum;
    LayerBSInfo24 sLayerInfo[MAX_LAYER_NUM_OF_FRAME];
    EVideoFrameType eFrameType;
    int iFrameSizeInBytes;
    long long uiTimeStamp;
};
struct LayerBSInfo26 {
    unsigned char uiTemporalId;
    unsigned char uiSpatialId;
    unsigned char uiQualityId;
    EVideoFrameType eFrameType;
    unsigned char uiLayerType;
    int iSubSeqId;
    int iNalCount;
    int* pNalLengthInByte;
    unsigned char* pBsBuf;
    float rPsnr[3];
};
struct FrameBSInfo26 {
    int iLayerNum;
    LayerBSInfo26 sLayerInfo[MAX_LAYER_NUM_OF_FRAME];
    EVideoFrameType eFrameType;
    int iFrameSizeInBytes;
    long long uiTimeStamp;
};

static_assert(sizeof(SFrameBSInfo) == sizeof(FrameBSInfo24) || sizeof(SFrameBSInfo) == sizeof(FrameBSInfo26),
              "unknown OpenH264 SFrameBSInfo layout");

constexpr size_t kTailSlack = 256;

bool g_layout26 = false;

template <typename Frame>
QByteArray collectNals(const Frame& info) {
    QByteArray out;
    for (int i = 0; i < info.iLayerNum && i < MAX_LAYER_NUM_OF_FRAME; ++i) {
        const auto& layer = info.sLayerInfo[i];
        int size = 0;
        for (int n = 0; n < layer.iNalCount; ++n) size += layer.pNalLengthInByte[n];
        out.append(reinterpret_cast<const char*>(layer.pBsBuf), size);
    }
    return out;
}

}
#endif

OpenH264& OpenH264::instance() {
    static OpenH264 lib;
    return lib;
}

OpenH264::OpenH264() {
#ifndef ZALOS_HAVE_OPENH264
    m_error = QStringLiteral("built without OpenH264 headers");
#else
    QStringList names;
    const QByteArray overridePath = qgetenv("ZALOS_OPENH264");
    if (!overridePath.isEmpty()) names << QString::fromLocal8Bit(overridePath);
    names << "libopenh264.so.8" << "libopenh264.so.7" << "libopenh264.so.6" << "libopenh264.so";
    for (const QString& name : std::as_const(names)) {
        m_handle = dlopen(name.toLocal8Bit().constData(), RTLD_NOW | RTLD_LOCAL);
        if (m_handle) break;
    }
    if (!m_handle) {
        m_error = QStringLiteral("libopenh264 not found");
        return;
    }
    auto createDecoder = reinterpret_cast<CreateDecoderFn>(dlsym(m_handle, "WelsCreateDecoder"));
    auto destroyDecoder = reinterpret_cast<DestroyDecoderFn>(dlsym(m_handle, "WelsDestroyDecoder"));
    auto createEncoder = reinterpret_cast<CreateEncoderFn>(dlsym(m_handle, "WelsCreateSVCEncoder"));
    auto destroyEncoder = reinterpret_cast<DestroyEncoderFn>(dlsym(m_handle, "WelsDestroySVCEncoder"));
    using VersionFn = void (*)(OpenH264Version*);
    auto versionEx = reinterpret_cast<VersionFn>(dlsym(m_handle, "WelsGetCodecVersionEx"));
    if (!createDecoder || !destroyDecoder || !createEncoder || !destroyEncoder || !versionEx) {
        m_error = QStringLiteral("libopenh264 lacks the expected symbols");
        dlclose(m_handle);
        m_handle = nullptr;
        return;
    }
    OpenH264Version v{};
    versionEx(&v);
    m_version = QStringLiteral("%1.%2.%3").arg(v.uMajor).arg(v.uMinor).arg(v.uRevision);
    if (v.uMajor < 1 || v.uMajor > 2) {
        m_error = QStringLiteral("unsupported libopenh264 %1").arg(m_version);
        dlclose(m_handle);
        m_handle = nullptr;
        return;
    }
    g_layout26 = v.uMajor > 2 || (v.uMajor == 2 && v.uMinor >= 6);
    m_createDecoder = createDecoder;
    m_destroyDecoder = destroyDecoder;
    m_createEncoder = createEncoder;
    m_destroyEncoder = destroyEncoder;
#endif
}

ISVCDecoder* OpenH264::createDecoder() const {
    ISVCDecoder* decoder = nullptr;
    if (m_createDecoder && m_createDecoder(&decoder) != 0) decoder = nullptr;
    return decoder;
}

void OpenH264::destroyDecoder(ISVCDecoder* decoder) const {
    if (decoder && m_destroyDecoder) m_destroyDecoder(decoder);
}

ISVCEncoder* OpenH264::createEncoder() const {
    ISVCEncoder* encoder = nullptr;
    if (m_createEncoder && m_createEncoder(&encoder) != 0) encoder = nullptr;
    return encoder;
}

void OpenH264::destroyEncoder(ISVCEncoder* encoder) const {
    if (encoder && m_destroyEncoder) m_destroyEncoder(encoder);
}

H264Decoder::H264Decoder() {
#ifdef ZALOS_HAVE_OPENH264
    const OpenH264& lib = OpenH264::instance();
    m_decoder = lib.createDecoder();
    if (!m_decoder) return;
    SDecodingParam param{};
    param.sVideoProperty.size = sizeof(param.sVideoProperty);
    param.sVideoProperty.eVideoBsType = VIDEO_BITSTREAM_AVC;
    param.eEcActiveIdc = ERROR_CON_SLICE_MV_COPY_CROSS_IDR_FREEZE_RES_CHANGE;
    if (m_decoder->Initialize(&param) != 0) {
        lib.destroyDecoder(m_decoder);
        m_decoder = nullptr;
    }
#endif
}

H264Decoder::~H264Decoder() {
#ifdef ZALOS_HAVE_OPENH264
    if (m_decoder) {
        m_decoder->Uninitialize();
        OpenH264::instance().destroyDecoder(m_decoder);
    }
#endif
}

QVideoFrame H264Decoder::decode(const QByteArray& accessUnit, bool* damaged) {
    if (damaged) *damaged = false;
#ifdef ZALOS_HAVE_OPENH264
    if (!m_decoder || accessUnit.isEmpty()) return {};
    unsigned char* planes[3] = {nullptr, nullptr, nullptr};
    SBufferInfo info{};
    const DECODING_STATE state = m_decoder->DecodeFrameNoDelay(
        reinterpret_cast<const unsigned char*>(accessUnit.constData()), int(accessUnit.size()), planes, &info);
    if (damaged) *damaged = state != dsErrorFree;
    if (info.iBufferStatus != 1 || !planes[0] || !planes[1] || !planes[2]) return {};

    const int w = info.UsrData.sSystemBuffer.iWidth;
    const int h = info.UsrData.sSystemBuffer.iHeight;
    const int strideY = info.UsrData.sSystemBuffer.iStride[0];
    const int strideUV = info.UsrData.sSystemBuffer.iStride[1];
    if (w <= 0 || h <= 0) return {};

    QVideoFrame frame(QVideoFrameFormat(QSize(w, h), QVideoFrameFormat::Format_YUV420P));
    if (!frame.map(QVideoFrame::WriteOnly)) return {};
    auto copyPlane = [&](int plane, const unsigned char* src, int srcStride, int rows, int cols) {
        uchar* dst = frame.bits(plane);
        const int dstStride = frame.bytesPerLine(plane);
        const int dstBytes = frame.mappedBytes(plane);
        if (!dst || dstStride <= 0 || dstBytes <= 0) return;
        const int dstRows = qMin(rows, dstBytes / dstStride);
        const int dstCols = qMin(cols, dstStride);
        for (int y = 0; y < dstRows; ++y) std::memcpy(dst + y * dstStride, src + y * srcStride, size_t(dstCols));
    };
    copyPlane(0, planes[0], strideY, h, w);
    copyPlane(1, planes[1], strideUV, (h + 1) / 2, (w + 1) / 2);
    copyPlane(2, planes[2], strideUV, (h + 1) / 2, (w + 1) / 2);
    frame.unmap();
    return frame;
#else
    Q_UNUSED(accessUnit);
    return {};
#endif
}

H264Encoder::~H264Encoder() { close(); }

bool H264Encoder::open(QSize size, int fps, int bitrate, bool screenContent) {
    close();
#ifdef ZALOS_HAVE_OPENH264
    if (size.width() < 16 || size.height() < 16 || (size.width() | size.height()) & 1) return false;
    const OpenH264& lib = OpenH264::instance();
    m_encoder = lib.createEncoder();
    if (!m_encoder) return false;

    QByteArray storage(int(sizeof(SEncParamExt) + kTailSlack), '\0');
    auto* p = reinterpret_cast<SEncParamExt*>(storage.data());
    m_encoder->GetDefaultParams(p);
    p->iUsageType = screenContent ? SCREEN_CONTENT_REAL_TIME : CAMERA_VIDEO_REAL_TIME;
    p->iPicWidth = size.width();
    p->iPicHeight = size.height();
    p->iTargetBitrate = bitrate;
    p->iMaxBitrate = bitrate * 3 / 2;
    p->iRCMode = RC_BITRATE_MODE;
    p->fMaxFrameRate = float(fps);
    p->iSpatialLayerNum = 1;
    p->iTemporalLayerNum = 1;
    p->uiIntraPeriod = 0;
    p->iEntropyCodingModeFlag = 0;
    p->bEnableFrameSkip = true;
    if (screenContent) {
        p->bEnableAdaptiveQuant = false;
        p->bEnableBackgroundDetection = false;
    }
    p->iMultipleThreadIdc = 1;
    p->eSpsPpsIdStrategy = CONSTANT_ID;
    p->bPrefixNalAddingCtrl = false;
    p->bSimulcastAVC = false;
    SSpatialLayerConfig& layer = p->sSpatialLayers[0];
    layer.iVideoWidth = size.width();
    layer.iVideoHeight = size.height();
    layer.fFrameRate = float(fps);
    layer.iSpatialBitrate = bitrate;
    layer.iMaxSpatialBitrate = bitrate * 3 / 2;
    layer.uiProfileIdc = PRO_BASELINE;
    layer.uiLevelIdc = qMax(size.width(), size.height()) <= 640 ? LEVEL_3_0 : LEVEL_4_0;
    layer.sSliceArgument.uiSliceMode = SM_SINGLE_SLICE;
    if (m_encoder->InitializeExt(p) != 0) {
        lib.destroyEncoder(m_encoder);
        m_encoder = nullptr;
        return false;
    }
    int videoFormat = videoFormatI420;
    if (m_encoder->SetOption(ENCODER_OPTION_DATAFORMAT, &videoFormat) != 0) {
        close();
        return false;
    }
    m_size = size;
    m_bitrate = bitrate;
    return true;
#else
    Q_UNUSED(size);
    Q_UNUSED(fps);
    Q_UNUSED(bitrate);
    Q_UNUSED(screenContent);
    return false;
#endif
}

bool H264Encoder::retune(int fps, int bitrate) {
#ifdef ZALOS_HAVE_OPENH264
    if (!m_encoder || fps <= 0 || bitrate <= 0) return false;
    SBitrateInfo ceiling{};
    ceiling.iLayer = SPATIAL_LAYER_0;
    ceiling.iBitrate = bitrate * 3 / 2;
    SBitrateInfo target{};
    target.iLayer = SPATIAL_LAYER_0;
    target.iBitrate = bitrate;
    if (bitrate >= m_bitrate) {
        if (m_encoder->SetOption(ENCODER_OPTION_MAX_BITRATE, &ceiling) != 0) return false;
        if (m_encoder->SetOption(ENCODER_OPTION_BITRATE, &target) != 0) return false;
    } else {
        if (m_encoder->SetOption(ENCODER_OPTION_BITRATE, &target) != 0) return false;
        if (m_encoder->SetOption(ENCODER_OPTION_MAX_BITRATE, &ceiling) != 0) return false;
    }
    m_bitrate = bitrate;
    float frameRate = float(fps);
    return m_encoder->SetOption(ENCODER_OPTION_FRAME_RATE, &frameRate) == 0;
#else
    Q_UNUSED(fps);
    Q_UNUSED(bitrate);
    return false;
#endif
}

void H264Encoder::close() {
#ifdef ZALOS_HAVE_OPENH264
    if (m_encoder) {
        m_encoder->Uninitialize();
        OpenH264::instance().destroyEncoder(m_encoder);
    }
#endif
    m_encoder = nullptr;
    m_size = {};
    m_bitrate = 0;
    m_picStorage.clear();
    m_infoStorage.clear();
}

QByteArray H264Encoder::encodeI420(const QByteArray& i420, qint64 timestampMs, bool forceKey, bool* isKey) {
    if (isKey) *isKey = false;
#ifdef ZALOS_HAVE_OPENH264
    const int w = m_size.width();
    const int h = m_size.height();
    if (!m_encoder || i420.size() < w * h * 3 / 2) return {};
    if (forceKey) m_encoder->ForceIntraFrame(true);

    const int picSize = int(sizeof(SSourcePicture) + kTailSlack);
    if (m_picStorage.size() != picSize) m_picStorage.resize(picSize);
    std::memset(m_picStorage.data(), 0, size_t(picSize));
    auto* pic = reinterpret_cast<SSourcePicture*>(m_picStorage.data());
    auto* base = reinterpret_cast<unsigned char*>(const_cast<char*>(i420.constData()));
    pic->iColorFormat = videoFormatI420;
    pic->iPicWidth = w;
    pic->iPicHeight = h;
    pic->iStride[0] = w;
    pic->iStride[1] = w / 2;
    pic->iStride[2] = w / 2;
    pic->pData[0] = base;
    pic->pData[1] = base + w * h;
    pic->pData[2] = base + w * h + (w / 2) * (h / 2);
    pic->uiTimeStamp = timestampMs;

    const int infoSize = int(qMax(sizeof(FrameBSInfo24), sizeof(FrameBSInfo26)) + kTailSlack);
    if (m_infoStorage.size() != infoSize) m_infoStorage.resize(infoSize);
    std::memset(m_infoStorage.data(), 0, size_t(infoSize));
    if (m_encoder->EncodeFrame(pic, reinterpret_cast<SFrameBSInfo*>(m_infoStorage.data())) != cmResultSuccess) return {};
    EVideoFrameType type;
    QByteArray out;
    if (g_layout26) {
        const auto& info = *reinterpret_cast<const FrameBSInfo26*>(m_infoStorage.constData());
        type = info.eFrameType;
        if (type != videoFrameTypeSkip && type != videoFrameTypeInvalid) out = collectNals(info);
    } else {
        const auto& info = *reinterpret_cast<const FrameBSInfo24*>(m_infoStorage.constData());
        type = info.eFrameType;
        if (type != videoFrameTypeSkip && type != videoFrameTypeInvalid) out = collectNals(info);
    }
    if (isKey) *isKey = type == videoFrameTypeIDR;
    return out;
#else
    Q_UNUSED(i420);
    Q_UNUSED(timestampMs);
    Q_UNUSED(forceKey);
    return {};
#endif
}

namespace {

struct Crop {
    int x{0};
    int y{0};
    int w{0};
    int h{0};

    Crop halved() const { return {x / 2, y / 2, w / 2, h / 2}; }
};

struct I420Planes {
    uchar* y;
    uchar* u;
    uchar* v;
    int w;
    int h;
};

bool fitsI420(QSize source, int w, int h) {
    return w > 0 && h > 0 && w <= kMaxI420Side && h <= kMaxI420Side && source.width() > 0 && source.height() > 0;
}

Crop cropToAspect(QSize source, int w, int h) {
    Crop crop{0, 0, source.width(), source.height()};
    const qreal target = qreal(w) / h;
    const qreal aspect = qreal(crop.w) / crop.h;
    if (aspect > target + 0.01) {
        crop.w = qMax(2, int(crop.h * target) & ~1);
        crop.x = ((source.width() - crop.w) / 2) & ~1;
    } else if (aspect < target - 0.01) {
        crop.h = qMax(2, int(crop.w / target) & ~1);
        crop.y = ((source.height() - crop.h) / 2) & ~1;
    }
    return crop;
}

I420Planes planesOf(QByteArray& out, int w, int h) {
    const int need = w * h * 3 / 2;
    if (out.size() != need) out.resize(need);
    auto* y = reinterpret_cast<uchar*>(out.data());
    uchar* u = y + w * h;
    return {y, u, u + (w / 2) * (h / 2), w, h};
}

void scalePlane(uchar* dst, int w, int h, const uchar* src, int stride, int step, const Crop& crop) {
    if (crop.w == w && crop.h == h) {
        for (int row = 0; row < h; ++row) {
            const uchar* line = src + (crop.y + row) * stride + crop.x * step;
            uchar* out = dst + row * w;
            if (step == 1) {
                std::memcpy(out, line, size_t(w));
            } else {
                for (int col = 0; col < w; ++col) out[col] = line[col * step];
            }
        }
        return;
    }
    QVarLengthArray<int, 1280> columns(w);
    for (int col = 0; col < w; ++col) columns[col] = (crop.x + int((qint64(col) * crop.w) / w)) * step;
    for (int row = 0; row < h; ++row) {
        const uchar* line = src + (crop.y + int((qint64(row) * crop.h) / h)) * stride;
        uchar* out = dst + row * w;
        for (int col = 0; col < w; ++col) out[col] = line[columns[col]];
    }
}

bool planarToI420(const QVideoFrame& mapped, const Crop& crop, int w, int h, QByteArray& out) {
    const bool interleaved = mapped.pixelFormat() == QVideoFrameFormat::Format_NV12;
    const uchar* srcY = mapped.bits(0);
    const uchar* srcU = mapped.bits(1);
    const uchar* srcV = interleaved ? srcU : mapped.bits(2);
    if (!srcY || !srcU || !srcV) return false;
    if (interleaved) ++srcV;

    const I420Planes to = planesOf(out, w, h);
    const Crop chroma = crop.halved();
    const int step = interleaved ? 2 : 1;
    scalePlane(to.y, w, h, srcY, mapped.bytesPerLine(0), 1, crop);
    scalePlane(to.u, w / 2, h / 2, srcU, mapped.bytesPerLine(1), step, chroma);
    scalePlane(to.v, w / 2, h / 2, srcV, mapped.bytesPerLine(interleaved ? 1 : 2), step, chroma);
    return true;
}

bool packedToI420(const QVideoFrame& mapped, const Crop& crop, int w, int h, QByteArray& out) {
    const uchar* src = mapped.bits(0);
    const int stride = mapped.bytesPerLine(0);
    if (!src || stride <= 0) return false;

    const bool lumaFirst = mapped.pixelFormat() == QVideoFrameFormat::Format_YUYV;
    const int uOff = lumaFirst ? 1 : 0;
    const int vOff = lumaFirst ? 3 : 2;
    const I420Planes to = planesOf(out, w, h);
    scalePlane(to.y, w, h, src + (lumaFirst ? 0 : 1), stride, 2, crop);

    const int cw = w / 2;
    QVarLengthArray<int, 640> pairs(cw);
    for (int col = 0; col < cw; ++col) pairs[col] = ((crop.x + int((qint64(col * 2) * crop.w) / w)) & ~1) * 2;
    for (int row = 0; row < h / 2; ++row) {
        const int sy0 = crop.y + int((qint64(row * 2) * crop.h) / h);
        const int sy1 = qMin(mapped.height() - 1, crop.y + int((qint64(row * 2 + 1) * crop.h) / h));
        const uchar* line0 = src + sy0 * stride;
        const uchar* line1 = src + sy1 * stride;
        uchar* outU = to.u + row * cw;
        uchar* outV = to.v + row * cw;
        for (int col = 0; col < cw; ++col) {
            const int pair = pairs[col];
            outU[col] = uchar((int(line0[pair + uOff]) + int(line1[pair + uOff]) + 1) >> 1);
            outV[col] = uchar((int(line0[pair + vOff]) + int(line1[pair + vOff]) + 1) >> 1);
        }
    }
    return true;
}

}

bool imageToI420Into(const QImage& source, QSize size, QByteArray& out) {
    const int w = size.width() & ~1;
    const int h = size.height() & ~1;
    if (!fitsI420(source.size(), w, h)) return false;
    const Crop crop = cropToAspect(source.size(), w, h);

    QImage image = source;
    if (image.format() != QImage::Format_RGB32 && image.format() != QImage::Format_ARGB32
        && image.format() != QImage::Format_ARGB32_Premultiplied) {
        image = image.convertToFormat(QImage::Format_RGB32);
    }

    const I420Planes to = planesOf(out, w, h);
    QVarLengthArray<int, 1280> sxTable(w);
    for (int col = 0; col < w; ++col) {
        sxTable[col] = crop.x + int((qint64(col) * crop.w) / w);
    }
    const int cw = w >> 1;
    for (int row = 0; row < h; row += 2) {
        const int sy0 = crop.y + int((qint64(row) * crop.h) / h);
        const int sy1 = qMin(source.height() - 1, crop.y + int((qint64(row + 1) * crop.h) / h));
        const auto* line0 = reinterpret_cast<const QRgb*>(image.constScanLine(sy0));
        const auto* line1 = reinterpret_cast<const QRgb*>(image.constScanLine(sy1));
        uchar* yRow0 = to.y + row * w;
        uchar* yRow1 = yRow0 + w;
        uchar* uRow = to.u + (row >> 1) * cw;
        uchar* vRow = to.v + (row >> 1) * cw;
        for (int col = 0; col < w; col += 2) {
            const int sx0 = sxTable[col];
            const int sx1 = sxTable[col + 1];
            const QRgb p00 = line0[sx0];
            const QRgb p01 = line0[sx1];
            const QRgb p10 = line1[sx0];
            const QRgb p11 = line1[sx1];

            const int r00 = qRed(p00), g00 = qGreen(p00), b00 = qBlue(p00);
            const int r01 = qRed(p01), g01 = qGreen(p01), b01 = qBlue(p01);
            const int r10 = qRed(p10), g10 = qGreen(p10), b10 = qBlue(p10);
            const int r11 = qRed(p11), g11 = qGreen(p11), b11 = qBlue(p11);

            yRow0[col] = uchar(((66 * r00 + 129 * g00 + 25 * b00 + 128) >> 8) + 16);
            yRow0[col + 1] = uchar(((66 * r01 + 129 * g01 + 25 * b01 + 128) >> 8) + 16);
            yRow1[col] = uchar(((66 * r10 + 129 * g10 + 25 * b10 + 128) >> 8) + 16);
            yRow1[col + 1] = uchar(((66 * r11 + 129 * g11 + 25 * b11 + 128) >> 8) + 16);

            const int rAvg = (r00 + r01 + r10 + r11 + 2) >> 2;
            const int gAvg = (g00 + g01 + g10 + g11 + 2) >> 2;
            const int bAvg = (b00 + b01 + b10 + b11 + 2) >> 2;
            const int ci = col >> 1;
            uRow[ci] = uchar(((-38 * rAvg - 74 * gAvg + 112 * bAvg + 128) >> 8) + 128);
            vRow[ci] = uchar(((112 * rAvg - 94 * gAvg - 18 * bAvg + 128) >> 8) + 128);
        }
    }
    return true;
}

QByteArray imageToI420(const QImage& source, QSize size) {
    QByteArray out;
    if (!imageToI420Into(source, size, out)) return {};
    return out;
}

bool frameToI420Into(const QVideoFrame& source, QSize size, QByteArray& out) {
    const int w = size.width() & ~1;
    const int h = size.height() & ~1;
    if (!source.isValid() || !fitsI420(source.size(), w, h)) return false;

    const auto format = source.pixelFormat();
    const bool planar = format == QVideoFrameFormat::Format_YUV420P || format == QVideoFrameFormat::Format_NV12;
    const bool packed = format == QVideoFrameFormat::Format_YUYV || format == QVideoFrameFormat::Format_UYVY;
    if (planar || packed) {
        QVideoFrame mapped(source);
        if (mapped.map(QVideoFrame::ReadOnly)) {
            const auto unmap = qScopeGuard([&mapped]() { mapped.unmap(); });
            const Crop crop = cropToAspect(source.size(), w, h);
            if (planar ? planarToI420(mapped, crop, w, h, out) : packedToI420(mapped, crop, w, h, out)) return true;
        }
    }
    return imageToI420Into(source.toImage(), size, out);
}

QByteArray frameToI420(const QVideoFrame& source, QSize size) {
    QByteArray out;
    if (!frameToI420Into(source, size, out)) return {};
    return out;
}

}
