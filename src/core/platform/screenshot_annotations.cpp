#include "platform/screenshot_annotations.h"

#include "platform/theme_manager.h"
#include "models/text_fold.h"

#include <QFont>
#include <QFontMetricsF>
#include <QLineF>
#include <QPainter>
#include <QPen>
#include <QVariant>
#include <QVariantList>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace Zalos::Core::Platform {

namespace {

constexpr int kMaxTextChars = 200;
constexpr qreal kMinShapePx = 4.0;
constexpr qreal kMinStrokePx = 3.0;
constexpr qreal kMaxStrokePx = 14.0;
constexpr qreal kStrokeDivisor = 220.0;
constexpr qreal kArrowHeadScale = 4.0;
constexpr qreal kMinArrowHeadPx = 12.0;
constexpr int kMinFontPx = 16;
constexpr int kMaxFontPx = 60;
constexpr int kFontDivisor = 30;

QColor annotationAccent() {
    if (ThemeManager::s_instance) return ThemeManager::s_instance->accentColor();
    return QColor(0x00, 0x68, 0xFF);
}

bool parseKind(const QString& name, ScreenshotAnnotationModel::Kind& out) {
    if (name == QLatin1String("pen")) {
        out = ScreenshotAnnotationModel::Kind::Pen;
    } else if (name == QLatin1String("rect")) {
        out = ScreenshotAnnotationModel::Kind::Rect;
    } else if (name == QLatin1String("arrow")) {
        out = ScreenshotAnnotationModel::Kind::Arrow;
    } else if (name == QLatin1String("text")) {
        out = ScreenshotAnnotationModel::Kind::Text;
    } else {
        return false;
    }
    return true;
}

QString kindName(ScreenshotAnnotationModel::Kind kind) {
    switch (kind) {
    case ScreenshotAnnotationModel::Kind::Pen:
        return QStringLiteral("pen");
    case ScreenshotAnnotationModel::Kind::Rect:
        return QStringLiteral("rect");
    case ScreenshotAnnotationModel::Kind::Arrow:
        return QStringLiteral("arrow");
    case ScreenshotAnnotationModel::Kind::Text:
        return QStringLiteral("text");
    }
    return {};
}

QPolygonF rectOutline(const QPointF& a, const QPointF& b) {
    const QRectF r = QRectF(a, b).normalized();
    return QPolygonF() << r.topLeft() << r.topRight() << r.bottomRight() << r.bottomLeft() << r.topLeft();
}

QPolygonF arrowOutline(const QPointF& tail, const QPointF& tip, qreal headLength) {
    if (QLineF(tail, tip).length() < 1.0) return {};
    const qreal angle = std::atan2(tail.y() - tip.y(), tail.x() - tip.x());
    constexpr qreal spread = std::numbers::pi_v<qreal> / 6.0;
    const QPointF left(tip.x() + headLength * std::cos(angle + spread),
                       tip.y() + headLength * std::sin(angle + spread));
    const QPointF right(tip.x() + headLength * std::cos(angle - spread),
                        tip.y() + headLength * std::sin(angle - spread));
    return QPolygonF() << tail << tip << left << tip << right;
}

}

ScreenshotAnnotationModel::ScreenshotAnnotationModel(QObject* parent) : QAbstractListModel(parent) {}

quint64 ScreenshotAnnotationModel::nextStamp() {
    static quint64 last = 0;
    return ++last;
}

int ScreenshotAnnotationModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : count();
}

QVariant ScreenshotAnnotationModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= count()) return {};
    const Shape& shape = m_shapes.at(index.row());
    switch (role) {
    case KindRole:
        return kindName(shape.kind);
    case ColorRole:
        return shape.color;
    case TextRole:
        return shape.text;
    case PointsRole: {
        const QPolygonF outline = outlineFor(shape);
        QVariantList points;
        points.reserve(outline.size());
        for (const QPointF& p : outline) points.append(QVariant::fromValue(p));
        return points;
    }
    case AnchorRole:
        if (shape.points.isEmpty()) return QVariant::fromValue(QPointF());
        return QVariant::fromValue(toRendered(shape.points.constFirst()));
    default:
        return {};
    }
}

QHash<int, QByteArray> ScreenshotAnnotationModel::roleNames() const {
    return {
        {KindRole, "kind"},
        {ColorRole, "shapeColor"},
        {TextRole, "shapeText"},
        {PointsRole, "shapePoints"},
        {AnchorRole, "shapeAnchor"},
    };
}

qreal ScreenshotAnnotationModel::strokeWidth() const {
    const qreal longest = std::max<qreal>(m_renderedSize.width(), m_renderedSize.height());
    return std::clamp(longest / kStrokeDivisor, kMinStrokePx, kMaxStrokePx);
}

int ScreenshotAnnotationModel::fontPixelSize() const {
    return std::clamp(m_renderedSize.height() / kFontDivisor, kMinFontPx, kMaxFontPx);
}

void ScreenshotAnnotationModel::setPlacement(const QRectF& contentNorm, const QRectF& contentInBase, const QSize& renderedSize) {
    m_contentNorm = contentNorm;
    m_contentInBase = contentInBase;
    m_renderedSize = renderedSize;
    if (count() > 0) emit dataChanged(index(0), index(count() - 1), {PointsRole, AnchorRole});
    emit placementChanged();
}

QPointF ScreenshotAnnotationModel::toRendered(const QPointF& base) const {
    const qreal bw = m_contentInBase.width() > 0.0 ? m_contentInBase.width() : 1.0;
    const qreal bh = m_contentInBase.height() > 0.0 ? m_contentInBase.height() : 1.0;
    const qreal u = (base.x() - m_contentInBase.x()) / bw;
    const qreal v = (base.y() - m_contentInBase.y()) / bh;
    const qreal nx = m_contentNorm.x() + u * m_contentNorm.width();
    const qreal ny = m_contentNorm.y() + v * m_contentNorm.height();
    return QPointF(nx * m_renderedSize.width(), ny * m_renderedSize.height());
}

QPointF ScreenshotAnnotationModel::toBase(const QPointF& rendered) const {
    const qreal cw = m_contentNorm.width() > 0.0 ? m_contentNorm.width() : 1.0;
    const qreal ch = m_contentNorm.height() > 0.0 ? m_contentNorm.height() : 1.0;
    const qreal u = std::clamp((rendered.x() - m_contentNorm.x()) / cw, 0.0, 1.0);
    const qreal v = std::clamp((rendered.y() - m_contentNorm.y()) / ch, 0.0, 1.0);
    return QPointF(m_contentInBase.x() + u * m_contentInBase.width(),
                   m_contentInBase.y() + v * m_contentInBase.height());
}

QPolygonF ScreenshotAnnotationModel::outlineFor(const Shape& shape) const {
    switch (shape.kind) {
    case Kind::Pen: {
        QPolygonF out;
        out.reserve(static_cast<int>(shape.points.size()));
        for (const QPointF& p : shape.points) out << toRendered(p);
        return out;
    }
    case Kind::Rect:
        if (shape.points.size() < 2) return {};
        return rectOutline(toRendered(shape.points.at(0)), toRendered(shape.points.at(1)));
    case Kind::Arrow:
        if (shape.points.size() < 2) return {};
        return arrowOutline(toRendered(shape.points.at(0)), toRendered(shape.points.at(1)),
                            std::max(kMinArrowHeadPx, strokeWidth() * kArrowHeadScale));
    case Kind::Text:
        return {};
    }
    return {};
}

bool ScreenshotAnnotationModel::keepsShape(const Shape& shape) const {
    switch (shape.kind) {
    case Kind::Pen:
        return shape.points.size() >= 2;
    case Kind::Text:
        return !shape.text.isEmpty();
    case Kind::Rect:
    case Kind::Arrow: {
        if (shape.points.size() < 2) return false;
        const QPointF a = toRendered(shape.points.at(0));
        const QPointF b = toRendered(shape.points.at(1));
        if (shape.kind == Kind::Arrow) return QLineF(a, b).length() >= kMinShapePx;
        const QRectF r = QRectF(a, b).normalized();
        return r.width() >= kMinShapePx && r.height() >= kMinShapePx;
    }
    }
    return false;
}

void ScreenshotAnnotationModel::removeLastShape() {
    const int row = count() - 1;
    beginRemoveRows(QModelIndex(), row, row);
    m_shapes.removeLast();
    endRemoveRows();
}

void ScreenshotAnnotationModel::discardDraft() {
    if (!m_drafting) return;
    m_drafting = false;
    if (count() > 0) removeLastShape();
    emit stateChanged();
}

void ScreenshotAnnotationModel::beginShape(const QString& kind, qreal nx, qreal ny) {
    Kind parsed = Kind::Pen;
    if (!parseKind(kind, parsed)) return;
    if (m_drafting) endShape(QString());

    const QPointF p = toBase(QPointF(nx, ny));
    Shape shape;
    shape.kind = parsed;
    shape.color = annotationAccent();
    if (parsed == Kind::Rect || parsed == Kind::Arrow) {
        shape.points = {p, p};
    } else {
        shape.points = {p};
    }
    const int row = count();
    beginInsertRows(QModelIndex(), row, row);
    m_shapes.append(shape);
    endInsertRows();
    m_drafting = true;
    emit stateChanged();
}

void ScreenshotAnnotationModel::extendShape(qreal nx, qreal ny) {
    if (!m_drafting || count() == 0) return;
    Shape& shape = m_shapes.last();
    const QPointF p = toBase(QPointF(nx, ny));
    if (shape.kind == Kind::Pen) {
        if (shape.points.isEmpty() || shape.points.constLast() != p) shape.points.append(p);
    } else if ((shape.kind == Kind::Rect || shape.kind == Kind::Arrow) && shape.points.size() == 2) {
        shape.points[1] = p;
    } else {
        return;
    }
    const QModelIndex idx = index(count() - 1);
    emit dataChanged(idx, idx, {PointsRole, AnchorRole});
}

void ScreenshotAnnotationModel::endShape(const QString& text) {
    if (!m_drafting) return;
    m_drafting = false;
    if (count() == 0) {
        emit stateChanged();
        return;
    }
    Shape& shape = m_shapes.last();
    if (shape.kind == Kind::Text) shape.text = Models::leftWhole(text.trimmed(), kMaxTextChars);
    if (!keepsShape(shape)) {
        removeLastShape();
        emit stateChanged();
        return;
    }
    m_undo.append(UndoOp{UndoOp::Type::Added, nextStamp(), {}});
    const QModelIndex idx = index(count() - 1);
    emit dataChanged(idx, idx);
    emit stateChanged();
}

void ScreenshotAnnotationModel::undo() {
    if (!canUndo()) return;
    const UndoOp op = m_undo.takeLast();
    if (op.type == UndoOp::Type::Added) {
        if (count() > 0) removeLastShape();
    } else if (!op.removed.isEmpty()) {
        const int first = count();
        beginInsertRows(QModelIndex(), first, first + static_cast<int>(op.removed.size()) - 1);
        m_shapes.append(op.removed);
        endInsertRows();
    }
    emit stateChanged();
}

void ScreenshotAnnotationModel::clear() {
    discardDraft();
    if (count() == 0) return;
    UndoOp op;
    op.type = UndoOp::Type::Cleared;
    op.stamp = nextStamp();
    op.removed = m_shapes;
    beginRemoveRows(QModelIndex(), 0, count() - 1);
    m_shapes.clear();
    endRemoveRows();
    m_undo.append(op);
    emit stateChanged();
}

void ScreenshotAnnotationModel::reset() {
    m_drafting = false;
    if (count() > 0) {
        beginRemoveRows(QModelIndex(), 0, count() - 1);
        m_shapes.clear();
        endRemoveRows();
    }
    m_undo.clear();
    emit stateChanged();
}

void ScreenshotAnnotationModel::paintOnto(QPainter& painter) const {
    const qreal width = strokeWidth();
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setBrush(Qt::NoBrush);
    const int committed = committedCount();
    for (int i = 0; i < committed; ++i) {
        const Shape& shape = m_shapes.at(i);
        if (shape.kind == Kind::Text) {
            if (shape.text.isEmpty() || shape.points.isEmpty()) continue;
            QFont font;
            font.setPixelSize(fontPixelSize());
            font.setBold(true);
            const QPointF anchor = toRendered(shape.points.constFirst());
            painter.setFont(font);
            painter.setPen(shape.color);
            painter.drawText(QPointF(anchor.x(), anchor.y() + QFontMetricsF(font).ascent()), shape.text);
            continue;
        }
        painter.setPen(QPen(shape.color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const QPolygonF outline = outlineFor(shape);
        if (outline.size() >= 2) painter.drawPolyline(outline);
    }
    painter.restore();
}

}
