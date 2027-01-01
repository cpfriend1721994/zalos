#include "z_video_frame.h"

#include "video_frame_image.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>
#include <vector>

namespace Zalos::Core::Media {

namespace {

constexpr size_t kMaxPooledBuffers = 8;
constexpr quint64 kPooledBufferLifetime = 64;

int alignEven(int v) { return (v + 1) & ~1; }

void copyRows(uchar* dst, int dstStride, const uchar* src, int srcStride, int rowBytes, int rows) {
    if (!dst || !src || rowBytes <= 0 || rows <= 0) return;
    const int n = std::min({dstStride, srcStride, rowBytes});
    for (int r = 0; r < rows; ++r) {
        std::memcpy(dst + qsizetype(r) * dstStride, src + qsizetype(r) * srcStride, size_t(n));
    }
}

}

struct ZVideoFrame::Pool {
    struct Entry {
        std::shared_ptr<Buffer> buffer;
        quint64 usedAt{0};
    };

    std::shared_ptr<Buffer> take(const QSize& size, PixelFormat format) {
        const std::lock_guard lock(mutex);
        ++clock;
        std::erase_if(entries, [this](const Entry& entry) {
            return clock - entry.usedAt > kPooledBufferLifetime && entry.buffer.use_count() == 1;
        });
        for (Entry& entry : entries) {
            if (entry.buffer->size != size || entry.buffer->format != format || entry.buffer.use_count() != 1) continue;
            std::atomic_thread_fence(std::memory_order_acquire);
            entry.usedAt = clock;
            return entry.buffer;
        }
        return {};
    }

    void add(const std::shared_ptr<Buffer>& buffer) {
        const std::lock_guard lock(mutex);
        if (entries.size() >= kMaxPooledBuffers) {
            entries.erase(std::min_element(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
                return a.usedAt < b.usedAt;
            }));
        }
        entries.push_back({buffer, clock});
    }

    std::mutex mutex;
    std::vector<Entry> entries;
    quint64 clock{0};
};

ZVideoFrame::Pool& ZVideoFrame::pool() {
    static Pool instance;
    return instance;
}

void ZVideoFrame::releasePool() {
    Pool& shared = pool();
    std::vector<Pool::Entry> dropped;
    const std::lock_guard lock(shared.mutex);
    dropped.swap(shared.entries);
}

qsizetype ZVideoFrame::pooledBufferCount() {
    Pool& shared = pool();
    const std::lock_guard lock(shared.mutex);
    return qsizetype(shared.entries.size());
}

ZVideoFrame::ZVideoFrame(const QSize& size, PixelFormat format, ColorSpace colorSpace, ColorRange colorRange) {
    if (size.isEmpty() || format == PixelFormat::Invalid) return;
    const bool pooled = format != PixelFormat::RGB32 && format != PixelFormat::ARGB32;
    if (pooled) m_buffer = pool().take(size, format);
    if (m_buffer) {
        m_buffer->colorSpace = colorSpace;
        m_buffer->colorRange = colorRange;
        return;
    }
    auto buf = std::make_shared<Buffer>();
    buf->size = size;
    buf->format = format;
    buf->colorSpace = colorSpace;
    buf->colorRange = colorRange;
    const int w = size.width();
    const int h = size.height();
    switch (format) {
    case PixelFormat::YUV420P: {
        const int cw = alignEven(w) / 2;
        const int ch = alignEven(h) / 2;
        buf->strides[0] = w;
        buf->strides[1] = cw;
        buf->strides[2] = cw;
        buf->planes[0].resize(qsizetype(w) * h);
        buf->planes[1].resize(qsizetype(cw) * ch);
        buf->planes[2].resize(qsizetype(cw) * ch);
        break;
    }
    case PixelFormat::NV12: {
        const int cw = alignEven(w);
        const int ch = alignEven(h) / 2;
        buf->strides[0] = w;
        buf->strides[1] = cw;
        buf->planes[0].resize(qsizetype(w) * h);
        buf->planes[1].resize(qsizetype(cw) * ch);
        break;
    }
    case PixelFormat::YUYV:
    case PixelFormat::UYVY:
        buf->strides[0] = w * 2;
        buf->planes[0].resize(qsizetype(buf->strides[0]) * h);
        break;
    case PixelFormat::RGB32:
        buf->image = QImage(size, QImage::Format_RGB32);
        buf->strides[0] = int(buf->image.bytesPerLine());
        break;
    case PixelFormat::ARGB32:
        buf->image = QImage(size, QImage::Format_ARGB32);
        buf->strides[0] = int(buf->image.bytesPerLine());
        break;
    case PixelFormat::Invalid:
        return;
    }
    if (pooled) pool().add(buf);
    m_buffer = std::move(buf);
}

ZVideoFrame ZVideoFrame::fromImage(const QImage& image) {
    if (image.isNull()) return {};
    ZVideoFrame frame;
    auto buf = std::make_shared<Buffer>();
    buf->size = image.size();
    QImage normalized = image;
    if (normalized.format() == QImage::Format_ARGB32_Premultiplied || normalized.format() == QImage::Format_ARGB32) {
        buf->format = PixelFormat::ARGB32;
    } else if (normalized.format() == QImage::Format_RGB32) {
        buf->format = PixelFormat::RGB32;
    } else {
        normalized = image.convertToFormat(QImage::Format_ARGB32);
        buf->format = PixelFormat::ARGB32;
    }
    buf->image = std::move(normalized);
    buf->strides[0] = int(buf->image.bytesPerLine());
    frame.m_buffer = std::move(buf);
    return frame;
}

ZVideoFrame ZVideoFrame::fromYuv420p(const QSize& size, const uchar* y, int yStride,
                                     const uchar* u, int uStride, const uchar* v, int vStride,
                                     ColorSpace colorSpace, ColorRange colorRange) {
    if (size.isEmpty() || !y || !u || !v) return {};
    ZVideoFrame frame(size, PixelFormat::YUV420P, colorSpace, colorRange);
    const int cw = alignEven(size.width()) / 2;
    const int ch = alignEven(size.height()) / 2;
    copyRows(frame.writableBits(0), frame.bytesPerLine(0), y, yStride, size.width(), size.height());
    copyRows(frame.writableBits(1), frame.bytesPerLine(1), u, uStride, cw, ch);
    copyRows(frame.writableBits(2), frame.bytesPerLine(2), v, vStride, cw, ch);
    return frame;
}

ZVideoFrame ZVideoFrame::fromNv12(const QSize& size, const uchar* y, int yStride,
                                  const uchar* uv, int uvStride,
                                  ColorSpace colorSpace, ColorRange colorRange) {
    if (size.isEmpty() || !y || !uv) return {};
    ZVideoFrame frame(size, PixelFormat::NV12, colorSpace, colorRange);
    const int cw = alignEven(size.width());
    const int ch = alignEven(size.height()) / 2;
    copyRows(frame.writableBits(0), frame.bytesPerLine(0), y, yStride, size.width(), size.height());
    copyRows(frame.writableBits(1), frame.bytesPerLine(1), uv, uvStride, cw, ch);
    return frame;
}

ZVideoFrame ZVideoFrame::fromPacked(const QSize& size, PixelFormat format, const uchar* data, int stride,
                                    ColorSpace colorSpace, ColorRange colorRange) {
    if (size.isEmpty() || !data || (format != PixelFormat::YUYV && format != PixelFormat::UYVY)) return {};
    ZVideoFrame frame(size, format, colorSpace, colorRange);
    copyRows(frame.writableBits(0), frame.bytesPerLine(0), data, stride, size.width() * 2, size.height());
    return frame;
}

const uchar* ZVideoFrame::bits(int plane) const {
    if (!m_buffer || plane < 0 || plane > 2) return nullptr;
    if (!m_buffer->image.isNull()) return plane == 0 ? m_buffer->image.constBits() : nullptr;
    if (m_buffer->planes[plane].isEmpty()) return nullptr;
    return reinterpret_cast<const uchar*>(m_buffer->planes[plane].constData());
}

uchar* ZVideoFrame::writableBits(int plane) {
    if (!m_buffer || plane < 0 || plane > 2) return nullptr;
    if (!m_buffer->image.isNull()) return plane == 0 ? m_buffer->image.bits() : nullptr;
    if (m_buffer->planes[plane].isEmpty()) return nullptr;
    return reinterpret_cast<uchar*>(m_buffer->planes[plane].data());
}

int ZVideoFrame::bytesPerLine(int plane) const {
    if (!m_buffer || plane < 0 || plane > 2) return 0;
    return m_buffer->strides[plane];
}

QImage ZVideoFrame::toImage() const {
    if (!m_buffer) return {};
    if (!m_buffer->image.isNull()) return m_buffer->image;
    return convertVideoFrame(*this);
}

ZVideoSink::ZVideoSink(QObject* parent) : QObject(parent) {}

void ZVideoSink::setVideoFrame(const ZVideoFrame& frame) {
    m_lastFrame = frame;
    emit videoFrameChanged(frame);
}

}
