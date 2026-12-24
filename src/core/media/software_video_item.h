#pragma once

#include <QImage>
#include <QMutex>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSize>
#include <QVideoFrame>
#include <QVideoSink>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Media {

class SoftwareVideoItem : public QQuickItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ZSoftwareVideoItem)
    Q_PROPERTY(int fillMode READ fillMode WRITE setFillMode NOTIFY fillModeChanged FINAL)
    Q_PROPERTY(QVideoSink* videoSink READ videoSink CONSTANT FINAL)
    Q_PROPERTY(bool hasFrame READ hasFrame NOTIFY hasFrameChanged FINAL)
    Q_PROPERTY(QSize frameSize READ frameSize NOTIFY frameSizeChanged FINAL)

public:
    explicit SoftwareVideoItem(QQuickItem* parent = nullptr);
    ~SoftwareVideoItem() override;

    int fillMode() const;
    void setFillMode(int mode);
    Q_INVOKABLE QVideoSink* videoSink() const { return m_sink; }
    bool hasFrame() const;
    QSize frameSize() const;
    quint64 conversionCount() const { return m_conversionCount; }
    bool eventFilter(QObject* watched, QEvent* event) override;

    static void computeRects(const QSizeF& itemSize, const QSize& imageSize, int fillMode,
                             QRectF* targetRect, QRectF* sourceRect);

signals:
    void fillModeChanged();
    void hasFrameChanged();
    void frameSizeChanged();

protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private slots:
    void onVideoFrameChanged(const QVideoFrame& frame);

private:
    void watchWindow(QQuickWindow* next);
    bool canBeSeen() const;
    void convertPendingFrame();
    void showImage(const QImage& image);

    QVideoSink* m_sink{nullptr};
    mutable QMutex m_mutex;
    QImage m_image;
    QVideoFrame m_pendingFrame;
    bool m_hasPendingFrame{false};
    bool m_converting{false};
    quint64 m_generation{0};
    int m_fillMode{Qt::KeepAspectRatio};
    bool m_dirty{false};
    bool m_hasFrame{false};
    QSize m_frameSize;
    quint64 m_conversionCount{0};
    QPointer<QQuickWindow> m_window;
    QMetaObject::Connection m_windowConnection;
    QMetaObject::Connection m_visibleConnection;
};

}
