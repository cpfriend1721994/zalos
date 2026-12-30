#pragma once

#include "platform/screenshot_service.h"

#include <QColor>
#include <QImage>
#include <QPointF>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QVector>
#include <QtQml/qqmlregistration.h>

#include <optional>

namespace Zalos::Core::Network {
class SafeNetworkAccessManager;
}

namespace Zalos::Core::Views {

class AnnotationCanvasItem : public QQuickPaintedItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(AnnotationCanvasItem)
    Q_PROPERTY(Zalos::Core::Platform::ScreenshotService* screenshot READ screenshot WRITE setScreenshot NOTIFY screenshotChanged FINAL)
    Q_PROPERTY(bool annotating READ annotating WRITE setAnnotating NOTIFY annotatingChanged FINAL)
    Q_PROPERTY(QString tool READ tool WRITE setTool NOTIFY toolChanged FINAL)
    Q_PROPERTY(QString strokeColor READ strokeColor WRITE setStrokeColor NOTIFY strokeColorChanged FINAL)
    Q_PROPERTY(bool drawing READ drawing NOTIFY drawingChanged FINAL)
    Q_PROPERTY(int strokeCount READ strokeCount NOTIFY strokeCountChanged FINAL)

public:
    struct StrokeData {
        enum class Kind { Pen, Rect, Arrow, Text };
        Kind kind{Kind::Pen};
        QColor color;
        QSizeF frame;
        QVector<QPointF> points;
        QString text;
    };

    explicit AnnotationCanvasItem(QQuickItem* parent = nullptr);
    ~AnnotationCanvasItem() override;

    Zalos::Core::Platform::ScreenshotService* screenshot() const { return m_screenshot.data(); }
    void setScreenshot(Zalos::Core::Platform::ScreenshotService* service);

    bool annotating() const { return m_annotating; }
    void setAnnotating(bool value);

    QString tool() const { return m_tool; }
    void setTool(const QString& value);

    QString strokeColor() const { return m_strokeColor; }
    void setStrokeColor(const QString& value);

    bool drawing() const { return m_drawing; }
    int strokeCount() const { return static_cast<int>(m_strokes.size()); }

    void paint(QPainter* painter) override;

    Q_INVOKABLE void addText(const QString& text);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void clearStrokes();
    Q_INVOKABLE void exportAnnotatedImage(const QString& action,
                                            const QString& sourceUrl,
                                            const QString& outputPath,
                                            const QString& destinationUrl = QString(),
                                            qreal rotationAngle = 0.0);
    Q_INVOKABLE void cancelPendingExports();
    Q_INVOKABLE bool copyEdited(const QString& sourceUrl, bool isVideo, const QString& outputPath, qreal rotationAngle);

signals:
    void screenshotChanged();
    void annotatingChanged();
    void toolChanged();
    void strokeColorChanged();
    void drawingChanged();
    void strokeCountChanged();
    void textRequested();
    void exportFinished(const QString& action, const QString& filePath, const QString& destinationUrl, bool ok);

protected:
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;

private:
    enum class Drag { None, Region, Shape, Stroke };

    bool usable() const { return width() > 4.0 && height() > 4.0; }
    QPointF normalized(const QPointF& pos) const { return {pos.x() / width(), pos.y() / height()}; }
    QRectF selection() const { return QRectF(m_regionStart, m_regionEnd).normalized(); }
    void updateDrawing();
    void cancelDrag();
    void extendStroke(const QPointF& pos);
    void finishRegion();
    void strokesEdited();
    void paintSelection(QPainter& painter) const;
    void releaseBackingImage();
    void rebuildBackingImage(const QSize& pixelSize);
    static void finishExport(const QPointer<AnnotationCanvasItem>& self, quint64 gen, const QString& action,
                             const QString& outputPath, const QString& destinationUrl, bool ok);
    void fetchRemoteAndExport(quint64 gen,
                              const QString& action,
                              const QString& sourceUrl,
                              const QString& outputPath,
                              const QString& destinationUrl,
                              const QVector<StrokeData>& snapshot,
                              const QSizeF& itemSize,
                              qreal rotationAngle);

    QPointer<Zalos::Core::Platform::ScreenshotService> m_screenshot;
    QVector<StrokeData> m_strokes;
    std::optional<StrokeData> m_activeStroke;
    QString m_tool{QStringLiteral("pen")};
    QString m_strokeColor{QStringLiteral("#FF3B30")};
    QPointF m_regionStart;
    QPointF m_regionEnd;
    QPointF m_textAnchor;
    QSizeF m_textFrame;
    Drag m_drag{Drag::None};
    bool m_annotating{false};
    bool m_drawing{false};
    QImage m_backingImage;
    bool m_backingDirty{true};
    quint64 m_cancelGen{0};
    Network::SafeNetworkAccessManager* m_nam{nullptr};
};

}
