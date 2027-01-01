#pragma once

#include "scene_paint.h"

#include <QColor>
#include <QFont>
#include <QPointF>
#include <QString>
#include <QTextLayout>
#include <QVector>

#include <memory>
#include <optional>

class QQuickWindow;
class QSGNode;
class QTextDocument;

namespace Zalos::Core::Paint {

class TextBlock {
public:
    TextBlock();
    ~TextBlock();
    TextBlock(const TextBlock&) = delete;
    TextBlock& operator=(const TextBlock&) = delete;

    void setPlain(const QString& text, const QFont& font, int maxLines = 0);
    void setRich(const QString& html, const QFont& font, const QColor& linkColor = QColor());
    void setLineSpacingRatio(qreal ratio);
    void setCentered(bool centered);
    void clear();

    bool isEmpty() const { return m_text.isEmpty(); }
    qreal naturalWidth() const { return m_naturalWidth; }
    void fit(qreal width);
    qreal height() const { return m_height; }
    int lineCount() const { return m_lineCount; }
    bool elided() const { return m_elided.has_value(); }
    bool usesDocumentForTesting() const { return m_document != nullptr; }
    QString anchorAt(const QPointF& position) const;
    void paint(QSGNode* parent, QQuickWindow* window, const QPointF& position, const QColor& color, const QColor& linkColor) const;
    void paintUnderline(QSGNode* parent, QQuickWindow* window, const QPointF& position, const QColor& color) const;

private:
    struct LinkSpan {
        int start{0};
        int length{0};
        QString href;
    };

    static bool tryBuildFastFormats(const QString& html, const QColor& defaultLinkColor, QString* plainOut,
                                    QList<QTextLayout::FormatRange>* formatsOut, QVector<LinkSpan>* linksOut,
                                    QColor* effectiveLinkOut);
    void measurePlain();
    void fitPlain(qreal width);

    mutable QTextLayout m_layout;
    std::unique_ptr<QTextDocument> m_document;
    std::optional<ScenePaint::TextLine> m_elided;
    QVector<LinkSpan> m_links;
    QString m_text;
    QFont m_font;
    QColor m_requestedLinkColor;
    mutable QColor m_linkColor;
    qreal m_naturalWidth{0.0};
    qreal m_width{-1.0};
    qreal m_height{0.0};
    qreal m_elidedTop{0.0};
    qreal m_lineSpacingRatio{1.0};
    int m_maxLines{0};
    int m_lineCount{0};
    bool m_unwrapped{false};
    bool m_rich{false};
    bool m_centered{false};
};

}
