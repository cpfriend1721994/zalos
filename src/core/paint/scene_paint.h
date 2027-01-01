#pragma once

#include "platform/type_scale.h"

#include <QColor>
#include <QFont>
#include <QGlyphRun>
#include <QImage>
#include <QList>
#include <QRectF>
#include <QString>
#include <QTextLayout>

#include <functional>

class QQuickItem;
class QQuickWindow;
class QSGImageNode;
class QSGNode;
class QSGTextNode;

namespace Zalos::Core::Paint {

using Platform::TextRole;

}

namespace Zalos::Core::Paint::ScenePaint {

struct BoxStyle {
    QColor fill;
    qreal radius{0.0};
    QColor border{Qt::transparent};
    qreal borderWidth{0.0};
    bool squareTop{false};
    bool sliceSmall{false};
};

struct Cut {
    QPointF center;
    qreal radius{0.0};
};

struct GlyphRunSpan {
    QGlyphRun run;
    QPointF position;
    QColor color;
};

class TextLine {
public:
    TextLine(const QString& text, const QFont& font, qreal maxWidth = -1.0, Qt::TextElideMode elide = Qt::ElideRight);

    qreal width() const { return m_width; }
    qreal height() const { return m_height; }
    qreal naturalWidth() const { return m_naturalWidth; }
    bool elided() const { return m_elided; }
    QTextLayout* layout() const { return &m_layout; }

private:
    qreal shape(const QString& text);

    mutable QTextLayout m_layout;
    qreal m_width{0.0};
    qreal m_height{0.0};
    qreal m_naturalWidth{0.0};
    bool m_elided{false};
};

qreal uiScale();
int dp(int px);
int textPx(Platform::TextSize size);
int textPx(Platform::TextRole role);
QFont uiFont(int pixelSize, QFont::Weight weight = QFont::Normal);
QFont textFont(Platform::TextRole role, QFont::Weight weight = QFont::Normal);
void setFontProbeForTesting(std::function<void(const QFont&)> probe);
qreal lineHeight(const QFont& font);
qreal pixelRatio(const QQuickItem* item);
QPointF snapPosition(const QPointF& position, qreal dpr);
QPointF snapPosition(QQuickWindow* window, const QPointF& position);
bool nativeText();
bool usesSoftwareImageText(QQuickWindow* window);
void addGlyphRuns(QSGNode* parent, QQuickWindow* window, QList<GlyphRunSpan> runs, const QRectF& bounds);
QPointF centered(const QRectF& area, const QSizeF& size);
QColor blend(const QColor& from, const QColor& to, qreal progress);

QImage iconImage(const QString& name, const QColor& color, bool filled, int sizePx);
QImage dotImage(const QColor& ring, const QColor& fill, int innerPermille, int sizePx);
QImage boxImage(const QSizeF& size, const BoxStyle& style, qreal dpr);
QImage cutImage(const QImage& image, const QList<Cut>& cuts, const QRectF& area);
void clearCaches();
int cachedBoxKiB();
qsizetype liveTextureCountForTesting(QQuickWindow* window);
void clearWindowTexturesForTesting(QQuickWindow* window);

QSGImageNode* addImage(QSGNode* parent, QQuickWindow* window, const QImage& image, const QRectF& rect);
QSGImageNode* addCachedTexture(QSGNode* parent, QQuickWindow* window, qint64 imageCacheKey, const QSize& imageSize, const QRectF& rect);
QSGNode* addFill(QSGNode* parent, QQuickWindow* window, const QRectF& rect, const QColor& color);
void addBox(QSGNode* parent, QQuickWindow* window, const QRectF& rect, const BoxStyle& style, qreal dpr);
void addFadedBox(QSGNode* parent, QQuickWindow* window, const QRectF& rect, const BoxStyle& style, qreal dpr, qreal opacity);
void addIcon(QSGNode* parent, QQuickWindow* window, const QString& name, const QColor& color, const QRectF& rect, qreal dpr, bool filled = true);
QSGTextNode* createTextNode(QQuickWindow* window, const QColor& color);
void addText(QSGNode* parent, QQuickWindow* window, const TextLine& line, const QPointF& position, const QColor& color);
void addCenteredText(QSGNode* parent, QQuickWindow* window, const TextLine& line, const QRectF& area, const QColor& color);
void addPickMark(QSGNode* parent, QQuickWindow* window, const QRectF& mark, bool picked, qreal dpr);

}
