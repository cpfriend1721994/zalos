#include "text_block.h"

#include "platform/icon_image_provider.h"

#include <QAbstractTextDocumentLayout>
#include <QFontMetricsF>
#include <QQuickWindow>
#include <QSGTextNode>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFormat>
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

QTextOption wrappingOption(const QString& text, bool centered) {
    const Qt::Alignment side = text.isRightToLeft() ? Qt::AlignRight | Qt::AlignAbsolute : Qt::Alignment(Qt::AlignLeft);
    QTextOption option(centered ? Qt::Alignment(Qt::AlignHCenter) : side);
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    option.setUseDesignMetrics(!ScenePaint::nativeText());
    return option;
}

bool mustUseDocument(const QString& html) {
    if (html.contains(QLatin1String("<img"), Qt::CaseInsensitive)) return true;
    if (html.contains(QChar(0x00A0))) return true;
    if (html.contains(QLatin1String("&nbsp;"), Qt::CaseInsensitive)) return true;
    static constexpr QLatin1StringView kDocTokens[] = {
        QLatin1StringView("<ul"),
        QLatin1StringView("<ol"),
        QLatin1StringView("<li"),
        QLatin1StringView("<p"),
        QLatin1StringView("<div"),
        QLatin1StringView("<table"),
        QLatin1StringView("margin-left"),
        QLatin1StringView("text-indent"),
    };
    for (const QLatin1StringView token : kDocTokens) {
        if (html.contains(token, Qt::CaseInsensitive)) return true;
    }
    return false;
}

bool decodeEntity(QStringView entity, QString* out) {
    if (entity == QLatin1StringView("amp")) {
        *out = QStringLiteral("&");
        return true;
    }
    if (entity == QLatin1StringView("lt")) {
        *out = QStringLiteral("<");
        return true;
    }
    if (entity == QLatin1StringView("gt")) {
        *out = QStringLiteral(">");
        return true;
    }
    if (entity == QLatin1StringView("quot")) {
        *out = QStringLiteral("\"");
        return true;
    }
    if (entity == QLatin1StringView("apos")) {
        *out = QStringLiteral("'");
        return true;
    }
    if (entity.startsWith(QLatin1Char('#'))) {
        const QStringView num = entity.mid(1);
        bool ok = false;
        uint cp = 0;
        if (num.startsWith(QLatin1Char('x')) || num.startsWith(QLatin1Char('X'))) {
            if (num.size() > 1) cp = num.mid(1).toUInt(&ok, 16);
        } else if (!num.isEmpty()) {
            cp = num.toUInt(&ok, 10);
        }
        if (!ok || cp == 0 || cp == 0x00A0 || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return false;
        const char32_t ucs4 = cp;
        *out = QString::fromUcs4(&ucs4, 1);
        return true;
    }
    return false;
}

bool unescapeEntities(QStringView input, QString* out) {
    out->clear();
    out->reserve(input.size());
    qsizetype pos = 0;
    const qsizetype n = input.size();
    while (pos < n) {
        const qsizetype amp = input.indexOf(QLatin1Char('&'), pos);
        if (amp < 0) {
            out->append(input.mid(pos));
            return true;
        }
        if (amp > pos) out->append(input.mid(pos, amp - pos));
        const qsizetype semi = input.indexOf(QLatin1Char(';'), amp + 1);
        if (semi < 0 || semi - amp > 14) return false;
        QString decoded;
        if (!decodeEntity(input.mid(amp + 1, semi - amp - 1), &decoded)) return false;
        out->append(decoded);
        pos = semi + 1;
    }
    return true;
}

bool parseLeadingAnchorStyle(QStringView* view, QColor* linkColorOut, bool* underlineOut) {
    const QStringView trimmed = view->trimmed();
    if (!trimmed.startsWith(QLatin1StringView("<style>"), Qt::CaseInsensitive)) return true;
    const qsizetype closeIdx = trimmed.indexOf(QLatin1StringView("</style>"), 7, Qt::CaseInsensitive);
    if (closeIdx < 0) return false;
    const QStringView body = trimmed.mid(7, closeIdx - 7).trimmed();
    const qsizetype openBrace = body.indexOf(QLatin1Char('{'));
    const qsizetype closeBrace = body.lastIndexOf(QLatin1Char('}'));
    if (openBrace < 0 || closeBrace <= openBrace || closeBrace != body.size() - 1) return false;
    const QStringView selector = body.left(openBrace).trimmed();
    if (selector.compare(QLatin1StringView("a"), Qt::CaseInsensitive) != 0) return false;
    const QStringView decls = body.mid(openBrace + 1, closeBrace - openBrace - 1);
    for (const QStringView rawDecl : decls.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const QStringView decl = rawDecl.trimmed();
        if (decl.isEmpty()) continue;
        const qsizetype colon = decl.indexOf(QLatin1Char(':'));
        if (colon <= 0) return false;
        const QStringView prop = decl.left(colon).trimmed();
        const QStringView val = decl.mid(colon + 1).trimmed();
        if (prop.compare(QLatin1StringView("color"), Qt::CaseInsensitive) == 0) {
            if (!val.startsWith(QLatin1Char('#'))) return false;
            const QColor c(val.toString());
            if (!c.isValid()) return false;
            *linkColorOut = c;
        } else if (prop.compare(QLatin1StringView("text-decoration"), Qt::CaseInsensitive) == 0) {
            *underlineOut = val.compare(QLatin1StringView("underline"), Qt::CaseInsensitive) == 0;
            if (!*underlineOut && val.compare(QLatin1StringView("none"), Qt::CaseInsensitive) != 0) return false;
        } else {
            return false;
        }
    }
    *view = trimmed.mid(closeIdx + 8);
    return true;
}

bool parseSpanStyleAttribute(QStringView attrs, QTextCharFormat* fmt) {
    if (attrs.isEmpty()) return true;
    if (!attrs.startsWith(QLatin1StringView("style"), Qt::CaseInsensitive)) return false;
    QStringView rest = attrs.mid(5).trimmed();
    if (!rest.startsWith(QLatin1Char('='))) return false;
    rest = rest.mid(1).trimmed();
    if (rest.size() < 2) return false;
    const QChar quote = rest.front();
    if (quote != QLatin1Char('"') && quote != QLatin1Char('\'')) return false;
    const qsizetype closeQuote = rest.indexOf(quote, 1);
    if (closeQuote < 0 || !rest.mid(closeQuote + 1).trimmed().isEmpty()) return false;
    const QStringView style = rest.mid(1, closeQuote - 1);
    for (const QStringView rawDecl : style.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const QStringView decl = rawDecl.trimmed();
        if (decl.isEmpty()) continue;
        const qsizetype colon = decl.indexOf(QLatin1Char(':'));
        if (colon <= 0) return false;
        const QStringView prop = decl.left(colon).trimmed();
        const QStringView val = decl.mid(colon + 1).trimmed();
        if (prop.compare(QLatin1StringView("font-size"), Qt::CaseInsensitive) == 0) {
            if (!val.endsWith(QLatin1StringView("px"), Qt::CaseInsensitive)) return false;
            bool ok = false;
            const qreal px = val.chopped(2).trimmed().toDouble(&ok);
            if (!ok || px <= 0.0) return false;
            const int ipx = qRound(px);
            if (qFuzzyCompare(px, qreal(ipx))) fmt->setProperty(QTextFormat::FontPixelSize, ipx);
            else fmt->setProperty(QTextFormat::FontPixelSize, px);
        } else if (prop.compare(QLatin1StringView("color"), Qt::CaseInsensitive) == 0) {
            if (!val.startsWith(QLatin1Char('#'))) return false;
            const QColor c(val.toString());
            if (!c.isValid()) return false;
            fmt->setForeground(c);
        } else {
            return false;
        }
    }
    return true;
}

bool parseAnchorHrefAttribute(QStringView attrs, QString* hrefOut) {
    if (!attrs.startsWith(QLatin1StringView("href"), Qt::CaseInsensitive)) return false;
    QStringView rest = attrs.mid(4).trimmed();
    if (!rest.startsWith(QLatin1Char('='))) return false;
    rest = rest.mid(1).trimmed();
    if (rest.isEmpty()) return false;
    QStringView rawHref;
    const QChar first = rest.front();
    if (first == QLatin1Char('"') || first == QLatin1Char('\'')) {
        const qsizetype closeQuote = rest.indexOf(first, 1);
        if (closeQuote < 0 || !rest.mid(closeQuote + 1).trimmed().isEmpty()) return false;
        rawHref = rest.mid(1, closeQuote - 1);
    } else {
        for (const QChar ch : rest) {
            if (ch.isSpace()) return false;
        }
        rawHref = rest;
    }
    return unescapeEntities(rawHref, hrefOut);
}

}

bool TextBlock::tryBuildFastFormats(const QString& html, const QColor& defaultLinkColor, QString* plainOut,
                                    QList<QTextLayout::FormatRange>* formatsOut, QVector<LinkSpan>* linksOut,
                                    QColor* effectiveLinkOut) {
    QStringView view(html);
    QColor parsedLinkColor;
    bool underlinedLinks = false;
    if (!parseLeadingAnchorStyle(&view, &parsedLinkColor, &underlinedLinks)) return false;
    const QColor effectiveLink = defaultLinkColor.isValid() ? defaultLinkColor : parsedLinkColor;
    *effectiveLinkOut = effectiveLink;

    enum class TagKind { Root, Bold, Italic, Underline, Strike, Span, Anchor };
    struct FormatFrame {
        TagKind kind{TagKind::Root};
        QTextCharFormat format;
        QString href;
        int linkStart{-1};
    };

    QVector<FormatFrame> stack;
    stack.reserve(8);
    stack.append({TagKind::Root, QTextCharFormat(), QString(), -1});

    QString plain;
    plain.reserve(view.size());
    QList<QTextLayout::FormatRange> formats;
    QVector<LinkSpan> links;

    const auto appendPlain = [&](QStringView chunk) {
        if (chunk.isEmpty()) return;
        const int start = int(plain.size());
        plain.append(chunk);
        const int len = int(plain.size()) - start;
        if (stack.size() > 1) {
            if (!formats.isEmpty() && formats.last().start + formats.last().length == start
                && formats.last().format == stack.last().format) {
                formats.last().length += len;
            } else {
                formats.append(QTextLayout::FormatRange{start, len, stack.last().format});
            }
        }
    };

    qsizetype pos = 0;
    const qsizetype n = view.size();
    while (pos < n) {
        const QChar ch = view.at(pos);
        if (ch == QLatin1Char('\n') || ch == QLatin1Char('\r') || ch == QLatin1Char('\t')) return false;
        if (ch == QLatin1Char('&')) {
            const qsizetype semi = view.indexOf(QLatin1Char(';'), pos + 1);
            if (semi < 0 || semi - pos > 14) return false;
            QString decoded;
            if (!decodeEntity(view.mid(pos + 1, semi - pos - 1), &decoded)) return false;
            appendPlain(decoded);
            pos = semi + 1;
            continue;
        }
        if (ch == QLatin1Char('<')) {
            const qsizetype gt = view.indexOf(QLatin1Char('>'), pos + 1);
            if (gt < 0) return false;
            const QStringView tag = view.mid(pos + 1, gt - pos - 1).trimmed();
            pos = gt + 1;
            if (tag.isEmpty()) return false;
            if (tag.startsWith(QLatin1Char('/'))) {
                const QStringView closeName = tag.mid(1).trimmed();
                TagKind expected = TagKind::Root;
                if (closeName.compare(QLatin1StringView("b"), Qt::CaseInsensitive) == 0) expected = TagKind::Bold;
                else if (closeName.compare(QLatin1StringView("i"), Qt::CaseInsensitive) == 0) expected = TagKind::Italic;
                else if (closeName.compare(QLatin1StringView("u"), Qt::CaseInsensitive) == 0) expected = TagKind::Underline;
                else if (closeName.compare(QLatin1StringView("s"), Qt::CaseInsensitive) == 0) expected = TagKind::Strike;
                else if (closeName.compare(QLatin1StringView("span"), Qt::CaseInsensitive) == 0) expected = TagKind::Span;
                else if (closeName.compare(QLatin1StringView("a"), Qt::CaseInsensitive) == 0) expected = TagKind::Anchor;
                else return false;
                if (stack.size() <= 1 || stack.last().kind != expected) return false;
                if (expected == TagKind::Anchor) {
                    const int len = int(plain.size()) - stack.last().linkStart;
                    if (len > 0) links.append({stack.last().linkStart, len, stack.last().href});
                }
                stack.pop_back();
                continue;
            }

            qsizetype nameEnd = 0;
            while (nameEnd < tag.size() && !tag.at(nameEnd).isSpace() && tag.at(nameEnd) != QLatin1Char('/')) ++nameEnd;
            const QStringView openName = tag.left(nameEnd);
            const QStringView attrs = tag.mid(nameEnd).trimmed();
            if (openName.compare(QLatin1StringView("br"), Qt::CaseInsensitive) == 0) {
                if (!attrs.isEmpty() && attrs != QLatin1StringView("/")) return false;
                const QChar sep(QChar::LineSeparator);
                appendPlain(QStringView(&sep, 1));
            } else if (openName.compare(QLatin1StringView("b"), Qt::CaseInsensitive) == 0) {
                if (!attrs.isEmpty()) return false;
                QTextCharFormat fmt = stack.last().format;
                fmt.setFontWeight(QFont::Bold);
                stack.append({TagKind::Bold, fmt, QString(), -1});
            } else if (openName.compare(QLatin1StringView("i"), Qt::CaseInsensitive) == 0) {
                if (!attrs.isEmpty()) return false;
                QTextCharFormat fmt = stack.last().format;
                fmt.setFontItalic(true);
                stack.append({TagKind::Italic, fmt, QString(), -1});
            } else if (openName.compare(QLatin1StringView("u"), Qt::CaseInsensitive) == 0) {
                if (!attrs.isEmpty()) return false;
                QTextCharFormat fmt = stack.last().format;
                fmt.setFontUnderline(true);
                stack.append({TagKind::Underline, fmt, QString(), -1});
            } else if (openName.compare(QLatin1StringView("s"), Qt::CaseInsensitive) == 0) {
                if (!attrs.isEmpty()) return false;
                QTextCharFormat fmt = stack.last().format;
                fmt.setFontStrikeOut(true);
                stack.append({TagKind::Strike, fmt, QString(), -1});
            } else if (openName.compare(QLatin1StringView("span"), Qt::CaseInsensitive) == 0) {
                QTextCharFormat fmt = stack.last().format;
                if (!parseSpanStyleAttribute(attrs, &fmt)) return false;
                stack.append({TagKind::Span, fmt, QString(), -1});
            } else if (openName.compare(QLatin1StringView("a"), Qt::CaseInsensitive) == 0) {
                if (stack.last().format.isAnchor()) return false;
                QString href;
                if (!parseAnchorHrefAttribute(attrs, &href)) return false;
                QTextCharFormat fmt = stack.last().format;
                fmt.setAnchor(true);
                fmt.setAnchorHref(href);
                if (effectiveLink.isValid()) fmt.setForeground(effectiveLink);
                if (underlinedLinks) fmt.setFontUnderline(true);
                stack.append({TagKind::Anchor, fmt, href, int(plain.size())});
            } else {
                return false;
            }
            continue;
        }
        qsizetype next = pos + 1;
        while (next < n) {
            const QChar c = view.at(next);
            if (c == QLatin1Char('<') || c == QLatin1Char('&') || c == QLatin1Char('\n') || c == QLatin1Char('\r')
                || c == QLatin1Char('\t')) {
                break;
            }
            ++next;
        }
        appendPlain(view.mid(pos, next - pos));
        pos = next;
    }

    if (stack.size() != 1) return false;
    *plainOut = std::move(plain);
    *formatsOut = std::move(formats);
    *linksOut = std::move(links);
    return true;
}

TextBlock::TextBlock() {
    m_layout.setCacheEnabled(true);
}
TextBlock::~TextBlock() = default;

void TextBlock::clear() {
    m_document.reset();
    m_elided.reset();
    m_links.clear();
    m_layout.clearLayout();
    m_layout.clearFormats();
    m_layout.setText(QString());
    m_text.clear();
    m_requestedLinkColor = QColor();
    m_linkColor = QColor();
    m_naturalWidth = 0.0;
    m_width = -1.0;
    m_height = 0.0;
    m_elidedTop = 0.0;
    m_maxLines = 0;
    m_lineCount = 0;
    m_unwrapped = false;
    m_rich = false;
}

void TextBlock::setLineSpacingRatio(qreal ratio) {
    const qreal clamped = qMax<qreal>(1.0, ratio);
    if (qFuzzyCompare(m_lineSpacingRatio + 1.0, clamped + 1.0)) return;
    m_lineSpacingRatio = clamped;
    m_width = -1.0;
    if (m_document) {
        QTextBlockFormat fmt;
        fmt.setLineHeight(m_lineSpacingRatio > 1.0 ? m_lineSpacingRatio * 100.0 : 100.0, QTextBlockFormat::ProportionalHeight);
        QTextCursor cursor(m_document.get());
        cursor.select(QTextCursor::Document);
        cursor.mergeBlockFormat(fmt);
        m_document->setTextWidth(-1.0);
        m_naturalWidth = qCeil(m_document->idealWidth());
    }
}

void TextBlock::setCentered(bool centered) {
    if (m_centered == centered) return;
    clear();
    m_centered = centered;
}

void TextBlock::setPlain(const QString& text, const QFont& font, int maxLines) {
    if (!m_rich && !m_document && m_text == text && m_font == font && m_maxLines == maxLines && m_naturalWidth > 0.0) return;
    clear();
    m_text = text;
    m_font = font;
    m_maxLines = maxLines;
    QString lines = text;
    lines.replace(QLatin1Char('\n'), QChar::LineSeparator);
    m_layout.setFont(font);
    m_layout.setTextOption(wrappingOption(text, m_centered));
    m_layout.setText(lines);
    measurePlain();
}

void TextBlock::setRich(const QString& html, const QFont& font, const QColor& linkColor) {
    if (m_rich && m_text == html && m_font == font && m_requestedLinkColor == linkColor) return;
    clear();
    m_rich = true;
    m_text = html;
    m_font = font;
    m_requestedLinkColor = linkColor;

    if (!mustUseDocument(html)) {
        QString plain;
        QList<QTextLayout::FormatRange> formats;
        QVector<LinkSpan> links;
        QColor effectiveLink = linkColor;
        if (tryBuildFastFormats(html, linkColor, &plain, &formats, &links, &effectiveLink)) {
            m_links = std::move(links);
            m_linkColor = effectiveLink;
            m_layout.setFont(font);
            m_layout.setTextOption(wrappingOption(plain, m_centered));
            m_layout.setText(plain);
            m_layout.setFormats(formats);
            measurePlain();
            return;
        }
    }

    m_linkColor = linkColor;
    m_document = std::make_unique<IconDocument>();
    m_document->setUndoRedoEnabled(false);
    m_document->setDocumentMargin(0.0);
    m_document->setDefaultFont(font);
    m_document->setHtml(html);
    if (m_lineSpacingRatio > 1.0) {
        QTextBlockFormat fmt;
        fmt.setLineHeight(m_lineSpacingRatio * 100.0, QTextBlockFormat::ProportionalHeight);
        QTextCursor cursor(m_document.get());
        cursor.select(QTextCursor::Document);
        cursor.mergeBlockFormat(fmt);
    }
    m_document->setDefaultTextOption(wrappingOption(m_document->toPlainText(), m_centered));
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
    const auto extraLead = [this](qreal lineHeight) {
        return m_lineSpacingRatio > 1.0 ? qreal(qRound(lineHeight * (m_lineSpacingRatio - 1.0))) : 0.0;
    };
    if (m_unwrapped && !m_centered && width >= m_naturalWidth && !text.isRightToLeft()) {
        for (int i = 0; i < m_layout.lineCount(); ++i) {
            QTextLine line = m_layout.lineAt(i);
            if (i > 0) top += extraLead(line.height());
            line.setPosition(QPointF(line.position().x(), top));
            top += line.height();
        }
        m_lineCount = m_layout.lineCount();
        m_height = top;
        if (m_lineCount == 0) m_height = ScenePaint::lineHeight(m_font);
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
            if (m_lineCount > 0) top += extraLead(m_elided->height());
            m_elidedTop = top;
            top += m_elided->height();
            ++m_lineCount;
            break;
        }
        if (m_lineCount > 0) top += extraLead(line.height());
        line.setPosition(QPointF(line.position().x(), top));
        top += line.height();
        ++m_lineCount;
    }
    m_layout.endLayout();
    m_height = top;
    if (m_lineCount == 0) m_height = ScenePaint::lineHeight(m_font);
}

QString TextBlock::anchorAt(const QPointF& position) const {
    if (m_document) {
        return m_document->documentLayout() ? m_document->documentLayout()->anchorAt(position) : QString();
    }
    if (m_links.isEmpty()) return {};
    for (int i = 0; i < m_layout.lineCount(); ++i) {
        const QTextLine line = m_layout.lineAt(i);
        if (!line.naturalTextRect().contains(position)) continue;
        const int idx = line.xToCursor(position.x(), QTextLine::CursorOnCharacter);
        for (const LinkSpan& span : m_links) {
            if (idx >= span.start && idx < span.start + span.length) return span.href;
        }
        break;
    }
    return {};
}

void TextBlock::paint(QSGNode* parent, QQuickWindow* window, const QPointF& position, const QColor& color, const QColor& linkColor) const {
    if (m_text.isEmpty()) return;
    const QPointF snapped = ScenePaint::snapPosition(window, position);
    if (m_document) {
        QSGTextNode* node = ScenePaint::createTextNode(window, color);
        node->setLinkColor(linkColor);
        node->addTextDocument(snapped, m_document.get());
        parent->appendChildNode(node);
    } else {
        if (!m_links.isEmpty() && linkColor.isValid() && linkColor != m_linkColor) {
            QList<QTextLayout::FormatRange> formats = m_layout.formats();
            bool changed = false;
            for (QTextLayout::FormatRange& range : formats) {
                if (range.format.isAnchor()) {
                    range.format.setForeground(linkColor);
                    changed = true;
                }
            }
            if (changed) {
                m_layout.setFormats(formats);
                if (m_width >= 0.0) {
                    const qreal layoutWidth = m_unwrapped ? qreal(INT_MAX) : m_width;
                    qreal top = 0.0;
                    int placed = 0;
                    m_layout.beginLayout();
                    for (QTextLine line = m_layout.createLine(); line.isValid(); line = m_layout.createLine()) {
                        line.setLineWidth(layoutWidth);
                        if (placed > 0 && m_lineSpacingRatio > 1.0) top += qRound(line.height() * (m_lineSpacingRatio - 1.0));
                        line.setPosition(QPointF(line.position().x(), top));
                        top += line.height();
                        ++placed;
                    }
                    m_layout.endLayout();
                }
            }
            m_linkColor = linkColor;
        }
        const int whole = m_lineCount - (m_elided ? 1 : 0);
        if (ScenePaint::usesSoftwareImageText(window)) {
            QList<ScenePaint::GlyphRunSpan> spans;
            const auto appendRuns = [&](const QList<QGlyphRun>& runs, const QPointF& origin, const QColor& ink) {
                for (const QGlyphRun& run : runs) spans.append({run, origin, ink});
            };
            for (int i = 0; i < whole; ++i) {
                const QTextLine line = m_layout.lineAt(i);
                if (m_links.isEmpty()) {
                    appendRuns(line.glyphRuns(), snapped, color);
                    continue;
                }
                const int lineEnd = line.textStart() + line.textLength();
                int pos = line.textStart();
                const QColor resolvedLink = linkColor.isValid() ? linkColor : color;
                for (const LinkSpan& link : m_links) {
                    const int ls = qMax(pos, link.start);
                    const int le = qMin(lineEnd, link.start + link.length);
                    if (le <= ls) continue;
                    if (ls > pos) appendRuns(line.glyphRuns(pos, ls - pos), snapped, color);
                    appendRuns(line.glyphRuns(ls, le - ls), snapped, resolvedLink);
                    pos = le;
                }
                if (pos < lineEnd) appendRuns(line.glyphRuns(pos, lineEnd - pos), snapped, color);
            }
            if (m_elided) appendRuns(m_elided->layout()->glyphRuns(), snapped + QPointF(0.0, m_elidedTop), color);
            const qreal room = m_width > 0.0 ? m_width : m_naturalWidth;
            const qreal inset = m_centered ? qMax(0, qFloor((room - m_naturalWidth) / 2.0)) : 0.0;
            ScenePaint::addGlyphRuns(parent, window, std::move(spans),
                                     QRectF(snapped.x() + inset, snapped.y(), room - 2.0 * inset, m_height));
            return;
        }
        QSGTextNode* node = ScenePaint::createTextNode(window, color);
        if (whole > 0) node->addTextLayout(snapped, &m_layout, -1, -1, 0, whole);
        if (m_elided) node->addTextLayout(snapped + QPointF(0.0, m_elidedTop), m_elided->layout());
        parent->appendChildNode(node);
    }
}

void TextBlock::paintUnderline(QSGNode* parent, QQuickWindow* window, const QPointF& position, const QColor& color) const {
    const QPointF snapped = ScenePaint::snapPosition(window, position);
    const QFontMetricsF metrics(m_font);
    for (int i = 0; i < m_layout.lineCount(); ++i) {
        const QTextLine line = m_layout.lineAt(i);
        const QRectF ink = line.naturalTextRect();
        ScenePaint::addFill(parent, window,
                            QRectF(snapped.x() + ink.x(), qRound(snapped.y() + line.y() + line.ascent() + metrics.underlinePos()),
                                   ink.width(), metrics.lineWidth()), color);
    }
}

}
