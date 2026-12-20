#pragma once

#include <QAbstractListModel>
#include <QByteArray>
#include <QColor>
#include <QHash>
#include <QPointF>
#include <QPolygonF>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QVector>
#include <QtQml/qqmlregistration.h>

class QPainter;

namespace Zalos::Core::Platform {

class ScreenshotAnnotationModel : public QAbstractListModel {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY stateChanged FINAL)
    Q_PROPERTY(qreal strokeWidth READ strokeWidth NOTIFY placementChanged FINAL)
    Q_PROPERTY(int fontPixelSize READ fontPixelSize NOTIFY placementChanged FINAL)

public:
    enum class Kind { Pen, Rect, Arrow, Text };

    enum Role {
        KindRole = Qt::UserRole + 1,
        ColorRole,
        TextRole,
        PointsRole,
        AnchorRole,
    };

    explicit ScreenshotAnnotationModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool canUndo() const { return !m_drafting && !m_undo.isEmpty(); }
    bool drafting() const { return m_drafting; }
    bool hasShapes() const { return committedCount() > 0; }
    quint64 topStamp() const { return m_undo.isEmpty() ? 0 : m_undo.constLast().stamp; }
    qreal strokeWidth() const;
    int fontPixelSize() const;

    void setPlacement(const QRectF& contentNorm, const QRectF& contentInBase, const QSize& renderedSize);
    void paintOnto(QPainter& painter) const;
    void reset();

    static quint64 nextStamp();

    Q_INVOKABLE void beginShape(const QString& kind, qreal nx, qreal ny);
    Q_INVOKABLE void extendShape(qreal nx, qreal ny);
    Q_INVOKABLE void endShape(const QString& text = QString());
    Q_INVOKABLE void undo();
    Q_INVOKABLE void clear();

signals:
    void stateChanged();
    void placementChanged();

private:
    struct Shape {
        Kind kind{Kind::Pen};
        QColor color;
        QString text;
        QVector<QPointF> points;
    };

    struct UndoOp {
        enum class Type { Added, Cleared };
        Type type{Type::Added};
        quint64 stamp{0};
        QVector<Shape> removed;
    };

    int count() const { return static_cast<int>(m_shapes.size()); }
    int committedCount() const { return m_drafting ? count() - 1 : count(); }
    QPointF toRendered(const QPointF& base) const;
    QPointF toBase(const QPointF& rendered) const;
    QPolygonF outlineFor(const Shape& shape) const;
    bool keepsShape(const Shape& shape) const;
    void removeLastShape();
    void discardDraft();

    QVector<Shape> m_shapes;
    QVector<UndoOp> m_undo;
    bool m_drafting{false};
    QRectF m_contentNorm{0.0, 0.0, 1.0, 1.0};
    QRectF m_contentInBase{0.0, 0.0, 1.0, 1.0};
    QSize m_renderedSize;
};

}
