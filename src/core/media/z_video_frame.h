#pragma once

#include <QImage>
#include <QObject>
#include <QSize>
#include <memory>

namespace Zalos::Core::Media {

class ZVideoFrame {
public:
    enum class PixelFormat {
        Invalid,
        YUV420P,
        NV12,
        YUYV,
        UYVY,
        RGB32,
        ARGB32,
    };

    enum class ColorSpace {
        Undefined,
        BT601,
        BT709,
    };

    enum class ColorRange {
        Limited,
        Full,
    };

    ZVideoFrame() = default;
    ZVideoFrame(const QSize& size, PixelFormat format, ColorSpace colorSpace = ColorSpace::Undefined,
                ColorRange colorRange = ColorRange::Limited);

    static ZVideoFrame fromImage(const QImage& image);
    static ZVideoFrame fromYuv420p(const QSize& size, const uchar* y, int yStride,
                                   const uchar* u, int uStride, const uchar* v, int vStride,
                                   ColorSpace colorSpace = ColorSpace::Undefined,
                                   ColorRange colorRange = ColorRange::Limited);
    static ZVideoFrame fromNv12(const QSize& size, const uchar* y, int yStride,
                                const uchar* uv, int uvStride,
                                ColorSpace colorSpace = ColorSpace::Undefined,
                                ColorRange colorRange = ColorRange::Limited);
    static ZVideoFrame fromPacked(const QSize& size, PixelFormat format, const uchar* data, int stride,
                                  ColorSpace colorSpace = ColorSpace::Undefined,
                                  ColorRange colorRange = ColorRange::Limited);

    bool isValid() const { return m_buffer != nullptr; }
    QSize size() const { return m_buffer ? m_buffer->size : QSize(); }
    int width() const { return size().width(); }
    int height() const { return size().height(); }
    PixelFormat pixelFormat() const { return m_buffer ? m_buffer->format : PixelFormat::Invalid; }
    ColorSpace colorSpace() const { return m_buffer ? m_buffer->colorSpace : ColorSpace::Undefined; }
    ColorRange colorRange() const { return m_buffer ? m_buffer->colorRange : ColorRange::Limited; }

    const uchar* bits(int plane) const;
    uchar* writableBits(int plane);
    int bytesPerLine(int plane) const;
    QImage toImage() const;

    static void releasePool();
    static qsizetype pooledBufferCount();

private:
    struct Buffer {
        QSize size;
        PixelFormat format{PixelFormat::Invalid};
        ColorSpace colorSpace{ColorSpace::Undefined};
        ColorRange colorRange{ColorRange::Limited};
        int strides[3]{0, 0, 0};
        QByteArray planes[3];
        QImage image;
    };
    struct Pool;
    static Pool& pool();

    std::shared_ptr<Buffer> m_buffer;
};

class ZVideoSink : public QObject {
    Q_OBJECT

public:
    explicit ZVideoSink(QObject* parent = nullptr);

    Q_INVOKABLE void setVideoFrame(const ZVideoFrame& frame);
    ZVideoFrame videoFrame() const { return m_lastFrame; }

signals:
    void videoFrameChanged(const Zalos::Core::Media::ZVideoFrame& frame);

private:
    ZVideoFrame m_lastFrame;
};

}

Q_DECLARE_METATYPE(Zalos::Core::Media::ZVideoFrame)
