#include "video_frame_image.h"

#include <QVideoFrameFormat>

#include <algorithm>

namespace Zalos::Core::Media {

namespace {

using Format = QVideoFrameFormat;

constexpr int kShift = 16;
constexpr int kHalf = 1 << (kShift - 1);

struct Matrix {
    int yOffset;
    int y;
    int rv;
    int gu;
    int gv;
    int bu;
};

constexpr int fixed(double value) { return int(value * (1 << kShift) + 0.5); }

constexpr Matrix matrixOf(double kr, double kb, bool full) {
    const double yScale = full ? 1.0 : 255.0 / 219.0;
    const double cScale = full ? 1.0 : 255.0 / 224.0;
    const double kg = 1.0 - kr - kb;
    return {full ? 0 : 16, fixed(yScale), fixed(2.0 * (1.0 - kr) * cScale), fixed(2.0 * (1.0 - kb) * kb / kg * cScale),
            fixed(2.0 * (1.0 - kr) * kr / kg * cScale), fixed(2.0 * (1.0 - kb) * cScale)};
}

Matrix matrixFor(const Format& format) {
    const bool full = format.colorRange() == Format::ColorRange_Full;
    return format.colorSpace() == Format::ColorSpace_BT709 ? matrixOf(0.2126, 0.0722, full) : matrixOf(0.299, 0.114, full);
}

bool isPlainYuvSpace(Format::ColorSpace space) {
    return space == Format::ColorSpace_Undefined || space == Format::ColorSpace_BT601 || space == Format::ColorSpace_BT709;
}

struct Chroma {
    int r;
    int g;
    int b;
};

inline uint channel(int value) { return uint(std::clamp(value >> kShift, 0, 255)); }

inline QRgb pixel(const Matrix& m, int luma, const Chroma& c) {
    const int y = (luma - m.yOffset) * m.y + kHalf;
    return 0xff000000u | (channel(y + c.r) << 16) | (channel(y + c.g) << 8) | channel(y + c.b);
}

template <int LumaStep, int ChromaStep>
void convertRow(const Matrix& m, QRgb* out, int width, const uchar* luma, const uchar* u, const uchar* v) {
    const auto chromaAt = [&](int pair) {
        const int cu = u[pair * ChromaStep] - 128;
        const int cv = v[pair * ChromaStep] - 128;
        return Chroma{m.rv * cv, -m.gu * cu - m.gv * cv, m.bu * cu};
    };
    const int pairs = width / 2;
    for (int i = 0; i < pairs; ++i) {
        const Chroma c = chromaAt(i);
        out[2 * i] = pixel(m, luma[2 * i * LumaStep], c);
        out[2 * i + 1] = pixel(m, luma[(2 * i + 1) * LumaStep], c);
    }
    if (width % 2 != 0) out[width - 1] = pixel(m, luma[(width - 1) * LumaStep], chromaAt(pairs));
}

bool isYuv(Format::PixelFormat format) {
    return format == Format::Format_YUV420P || format == Format::Format_NV12 || format == Format::Format_YUYV
           || format == Format::Format_UYVY;
}

bool convertYuv(const QVideoFrame& frame, QImage& image) {
    const Matrix m = matrixFor(frame.surfaceFormat());
    const auto format = frame.pixelFormat();
    const bool planar = format == Format::Format_YUV420P;
    const bool packed = format == Format::Format_YUYV || format == Format::Format_UYVY;
    const uchar* base = frame.bits(0);
    if (!base || (!packed && !frame.bits(1)) || (planar && !frame.bits(2))) return false;
    const int width = image.width();
    for (int row = 0; row < image.height(); ++row) {
        auto* out = reinterpret_cast<QRgb*>(image.scanLine(row));
        const uchar* line = base + qsizetype(row) * frame.bytesPerLine(0);
        const qsizetype half = row / 2;
        if (planar) {
            convertRow<1, 1>(m, out, width, line, frame.bits(1) + half * frame.bytesPerLine(1),
                       frame.bits(2) + half * frame.bytesPerLine(2));
        } else if (!packed) {
            const uchar* chroma = frame.bits(1) + half * frame.bytesPerLine(1);
            convertRow<1, 2>(m, out, width, line, chroma, chroma + 1);
        } else if (format == Format::Format_YUYV) {
            convertRow<2, 4>(m, out, width, line, line + 1, line + 3);
        } else {
            convertRow<2, 4>(m, out, width, line + 1, line, line + 2);
        }
    }
    return true;
}

bool isUpright(const QVideoFrame& frame) {
    const Format format = frame.surfaceFormat();
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
    const bool rotated = frame.rotation() != QtVideo::Rotation::None || format.rotation() != QtVideo::Rotation::None;
#else
    const bool rotated = frame.rotationAngle() != QVideoFrame::Rotation0;
#endif
    return !rotated && !frame.mirrored() && !format.isMirrored() && format.scanLineDirection() == Format::TopToBottom;
}

}

bool canConvertVideoFrame(const QVideoFrame& frame) {
    if (!frame.isValid() || frame.handleType() != QVideoFrame::NoHandle || !isUpright(frame)) return false;
    if (isYuv(frame.pixelFormat())) return isPlainYuvSpace(frame.surfaceFormat().colorSpace());
    return Format::imageFormatFromPixelFormat(frame.pixelFormat()) != QImage::Format_Invalid;
}

QImage convertVideoFrame(QVideoFrame frame) {
    if (!frame.map(QVideoFrame::ReadOnly)) return {};
    QImage image;
    if (isYuv(frame.pixelFormat())) {
        image = QImage(frame.size(), QImage::Format_RGB32);
        if (!image.isNull() && !convertYuv(frame, image)) image = QImage();
    } else {
        image = QImage(frame.bits(0), frame.width(), frame.height(), frame.bytesPerLine(0),
                       Format::imageFormatFromPixelFormat(frame.pixelFormat())).copy();
    }
    frame.unmap();
    return image;
}

}
