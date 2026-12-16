#pragma once

#include "views/media_views.h"

#include <QColor>
#include <QFont>
#include <QImage>
#include <QPointF>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QVector>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Network {
class SafeNetworkAccessManager;
}

namespace Zalos::Core::Platform {

class AnnotationCanvasItem : public QQuickPaintedItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(AnnotationCanvasItem)
    Q_PROPERTY(Zalos::Core::Views::AnnotationStrokes* strokes READ strokes WRITE setStrokes NOTIFY strokesChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::AnnotationStroke* activeStroke READ activeStroke WRITE setActiveStroke NOTIFY activeStrokeChanged FINAL)
    Q_PROPERTY(bool exporting READ exporting NOTIFY exportingChanged FINAL)

public:
    struct StrokeData {
        enum class Kind { Invalid, Pen, Rect, Arrow, Text };
        Kind kind{Kind::Invalid};
        QColor color;
        QString text;
        QVector<QPointF> points;
        QRectF rect;
        QPointF p1;
        QPointF p2;
        QFont textFont;
    };

    explicit AnnotationCanvasItem(QQuickItem* parent = nullptr);
    ~AnnotationCanvasItem() override;

    Zalos::Core::Views::AnnotationStrokes* strokes() const { return m_strokes.data(); }
    void setStrokes(Zalos::Core::Views::AnnotationStrokes* strokes);

    Zalos::Core::Views::AnnotationStroke* activeStroke() const { return m_activeStroke.data(); }
    void setActiveStroke(Zalos::Core::Views::AnnotationStroke* stroke);

    bool exporting() const { return m_inFlightExports > 0; }

    void paint(QPainter* painter) override;

    Q_INVOKABLE void exportAnnotatedImage(const QString& action,
                                            const QString& sourceUrl,
                                            const QString& outputPath,
                                            const QString& destinationUrl = QString(),
                                            qreal rotationAngle = 0.0);
    Q_INVOKABLE void cancelPendingExports();

signals:
    void strokesChanged();
    void activeStrokeChanged();
    void exportingChanged();
    void exportFinished(const QString& action, const QString& filePath, const QString& destinationUrl, bool ok);

protected:
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    QVector<StrokeData> snapshotStrokes() const;
    void rebuildBackingImage(const QSize& pixelSize, const QSizeF& logicalSize, qreal dpr);
    void beginExport();
    void completeExport();
    void fetchRemoteAndExport(quint64 gen,
                              const QString& action,
                              const QString& sourceUrl,
                              const QString& outputPath,
                              const QString& destinationUrl,
                              const QVector<StrokeData>& snapshot,
                              const QSizeF& itemSize,
                              qreal rotationAngle);

    QPointer<Zalos::Core::Views::AnnotationStrokes> m_strokes;
    QPointer<Zalos::Core::Views::AnnotationStroke> m_activeStroke;
    QImage m_backingImage;
    QSizeF m_backingLogicalSize;
    qreal m_backingDpr{1.0};
    bool m_backingDirty{true};
    QFont m_textFont;
    quint64 m_cancelGen{0};
    int m_inFlightExports{0};
    Network::SafeNetworkAccessManager* m_nam{nullptr};
};

}
