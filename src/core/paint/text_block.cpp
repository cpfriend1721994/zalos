#include "text_block.h"

#include "platform/icon_image_provider.h"

#include <QFontMetricsF>
#include <QQuickWindow>
#include <QSGTextNode>
#include <QAbstractTextDocumentLayout>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextOption>
#include <QUrl>
#include <QtMath>

namespace Zalos::Core::Paint {

using Platform::IconImageProvider;

namespace {

class IconDocument : public QTextDocument {
public:
    using QTextDocument::QTextDocument;

protected:
    QVariant loadResource(int type, const QUrl& name) override {
        if (type != QTextDocument::ImageResource || name.scheme() != QLatin1String("image") || name.host() != QLatin1String("icon")) return {};
        return IconImageProvider::render(name.path().mid(1), QSize());
    }
};

QTextOption wrappingOption(const QString& text) {
    QTextOption option(text.isRightToLeft() ? Qt::AlignRight | Qt::AlignAbsolute : Qt::AlignLeft);
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    option.setUseDesignMetrics(!ScenePaint::nativeText());
    return option;
}

}

TextBlock::TextBlock() {
    m_layout.setCacheEnabled(true);
}
TextBlock::~TextBlock() = default;

void TextBlock::clear() {
    m_document.reset();
    m_elided.reset();
    m_layout.clearLayout();
    m_layout.setText(QString());
    m_text.clear();
    m_naturalWidth = 0.0;
    m_width = -1.0;
    m_height = 0.0;
    m_lineCount = 0;
    m_unwrapped = false;
}

void TextBlock::setPlain(const QString& text, const QFont& font, int maxLines) {
    if (!m_document && m_text == text && m_font == font && m_maxLines == maxLines && m_naturalWidth > 0.0) return;
    clear();
    m_text = text;
    m_font = font;
    m_maxLines = maxLines;
    QString lines = text;
    lines.replace(QLatin1Char('\n'), QChar::LineSeparator);
    m_layout.setFont(font);
    m_layout.setTextOption(wrappingOption(text));
    m_layout.setText(lines);
    measurePlain();
}

void TextBlock::setRich(const QString& html, const QFont& font) {
    if (m_document && m_text == html && m_font == font) return;
    clear();
    m_text = html;
    m_font = font;
    m_document = std::make_unique<IconDocument>();
    m_document->setUndoRedoEnabled(false);
    m_document->setDocumentMargin(0.0);
    m_document->setDefaultFont(font);
    m_document->setHtml(html);
    m_document->setDefaultTextOption(wrappingOption(m_document->toPlainText()));
    m_document->setTextWidth(-1.0);
    m_naturalWidth = qCeil(m_document->idealWidth());
}

void TextBlock::measurePlain() {
    m_layout.beginLayout();
    for (int count = 0; m_maxLines <= 0 || count < m_maxLines; ++count) {
        QTextLine line = m_layout.createLine();
        if (!line.isValid()) break;
        line.setLineWidth(INT_MAX);
        m_naturalWidth = qMax(m_naturalWidth, line.naturalTextWidth());
    }
    m_layout.endLayout();
    m_naturalWidth = qCeil(m_naturalWidth);
    m_unwrapped = m_maxLines == 0;
}

void TextBlock::fit(qreal width) {
    if (qFuzzyCompare(m_width + 2.0, width + 2.0)) return;
    m_width = width;
    if (m_document) {
        m_document->setTextWidth(width);
        m_height = qCeil(m_document->size().height());
        m_lineCount = 0;
        for (QTextBlock block = m_document->begin(); block.isValid(); block = block.next()) m_lineCount += block.lineCount();
        return;
    }
    fitPlain(width);
}

void TextBlock::fitPlain(qreal width) {
    m_elided.reset();
    m_lineCount = 0;
    qreal top = 0.0;
    const QString text = m_layout.text();
    if (m_unwrapped && width >= m_naturalWidth && !text.isRightToLeft()) {
        for (int i = 0; i < m_layout.lineCount(); ++i) {
            QTextLine line = m_layout.lineAt(i);
            line.setPosition(QPointF(line.position().x(), top));
            top += line.height();
        }
        m_lineCount = m_layout.lineCount();
        m_height = top;
        if (m_lineCount == 0) m_height = qCeil(QFontMetricsF(m_font).height());
        return;
    }
    m_unwrapped = false;
    m_layout.beginLayout();
    for (QTextLine line = m_layout.createLine(); line.isValid(); line = m_layout.createLine()) {
        line.setLineWidth(width);
        const int end = line.textStart() + line.textLength();
        if (m_maxLines > 0 && m_lineCount + 1 == m_maxLines && end < text.size()) {
            const qsizetype paragraphEnd = text.indexOf(QChar::LineSeparator, line.textStart());
            const bool cutParagraph = paragraphEnd >= 0;
            QString rest = text.mid(line.textStart(), cutParagraph ? paragraphEnd - line.textStart() : -1);
            if (cutParagraph) rest += QChar(0x2026);
            m_elided.emplace(rest, m_font, width);
            m_elidedTop = top;
            top += m_elided->height();
            ++m_lineCount;
            break;
        }
        line.setPosition(QPointF(line.position().x(), top));
        top += line.height();
        ++m_lineCount;
    }
    m_layout.endLayout();
    m_height = top;
    if (m_lineCount == 0) m_height = qCeil(QFontMetricsF(m_font).height());
}

QString TextBlock::anchorAt(const QPointF& position) const {
    if (!m_document || !m_document->documentLayout()) return {};
    return m_document->documentLayout()->anchorAt(position);
}

void TextBlock::paint(QSGNode* parent, QQuickWindow* window, const QPointF& position, const QColor& color, const QColor& linkColor) const {
    if (m_text.isEmpty()) return;
    QSGTextNode* node = ScenePaint::createTextNode(window, color);
    if (m_document) {
        node->setLinkColor(linkColor);
        node->addTextDocument(position, m_document.get());
    } else {
        const int whole = m_lineCount - (m_elided ? 1 : 0);
        if (whole > 0) node->addTextLayout(position, &m_layout, -1, -1, 0, whole);
        if (m_elided) node->addTextLayout(position + QPointF(0.0, m_elidedTop), m_elided->layout());
    }
    parent->appendChildNode(node);
}

}
