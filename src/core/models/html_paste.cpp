#include "html_paste.h"

#include <QHash>
#include <QList>
#include <QSet>
#include <QStringList>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <utility>

namespace Zalos::Core::Models {

namespace {

constexpr int kPasteDepth = 512;
constexpr int kPasteMaxLevel = 5;
constexpr double kPasteIndentPoints = 36.0;

enum PasteBit { PasteBold = 1, PasteItalic = 2, PasteUnderline = 4, PasteStrike = 8 };
enum class PasteMarker { None, Bullet, Decimal, LowerAlpha, UpperAlpha, Label };
enum PasteSide { PasteTop = 0, PasteBottom = 2, PasteLeft = 3 };

using PasteFields = QHash<QString, QString>;

struct PasteMark {
    PasteMarker kind{PasteMarker::None};
    QString label;
    int number{0};
    int level{1};
};

struct PasteSpan {
    int start{0};
    int len{0};
    int bits{0};
};

struct PasteLine {
    QString text;
    QList<PasteSpan> spans;
    PasteMark mark;
    int indent{0};
    bool open{false};
    bool gapBefore{false};
};

struct PasteFrame {
    QString name;
    int bits{0};
    int indent{0};
    int listLevel{0};
    int nextNumber{1};
    int cells{0};
    PasteMarker list{PasteMarker::Bullet};
    bool block{false};
    bool gap{false};
    bool hidden{false};
    bool keepSpace{false};
    bool code{false};
    bool link{false};
    bool item{false};
    bool cell{false};
    bool label{false};
    bool ownsLabel{false};
    bool ownsMark{false};
};

struct PasteStyle {
    int start{0};
    int len{0};
    QString st;
};

bool isPasteSpace(QChar c) {
    return c == u' ' || c == u'\n' || c == u'\t' || c == u'\r' || c == u'\f';
}

bool isPasteBlank(const QString& text) {
    return std::all_of(text.cbegin(), text.cend(), [](QChar c) { return c.isSpace(); });
}

QString pasteEntity(QStringView name) {
    static const char* const latin[] = {
        "nbsp", "iexcl", "cent", "pound", "curren", "yen", "brvbar", "sect", "uml", "copy", "ordf", "laquo", "not", "shy", "reg", "macr",
        "deg", "plusmn", "sup2", "sup3", "acute", "micro", "para", "middot", "cedil", "sup1", "ordm", "raquo", "frac14", "frac12", "frac34", "iquest",
        "Agrave", "Aacute", "Acirc", "Atilde", "Auml", "Aring", "AElig", "Ccedil", "Egrave", "Eacute", "Ecirc", "Euml", "Igrave", "Iacute", "Icirc", "Iuml",
        "ETH", "Ntilde", "Ograve", "Oacute", "Ocirc", "Otilde", "Ouml", "times", "Oslash", "Ugrave", "Uacute", "Ucirc", "Uuml", "Yacute", "THORN", "szlig",
        "agrave", "aacute", "acirc", "atilde", "auml", "aring", "aelig", "ccedil", "egrave", "eacute", "ecirc", "euml", "igrave", "iacute", "icirc", "iuml",
        "eth", "ntilde", "ograve", "oacute", "ocirc", "otilde", "ouml", "divide", "oslash", "ugrave", "uacute", "ucirc", "uuml", "yacute", "thorn", "yuml"};
    static const QHash<QString, char16_t> names = [] {
        QHash<QString, char16_t> table{
            {QStringLiteral("amp"), u'&'}, {QStringLiteral("lt"), u'<'}, {QStringLiteral("gt"), u'>'},
            {QStringLiteral("quot"), u'"'}, {QStringLiteral("apos"), u'\''}, {QStringLiteral("ndash"), u'\u2013'},
            {QStringLiteral("mdash"), u'\u2014'}, {QStringLiteral("lsquo"), u'\u2018'}, {QStringLiteral("rsquo"), u'\u2019'},
            {QStringLiteral("sbquo"), u'\u201A'}, {QStringLiteral("ldquo"), u'\u201C'}, {QStringLiteral("rdquo"), u'\u201D'},
            {QStringLiteral("bdquo"), u'\u201E'}, {QStringLiteral("bull"), u'\u2022'}, {QStringLiteral("hellip"), u'\u2026'},
            {QStringLiteral("lsaquo"), u'\u2039'}, {QStringLiteral("rsaquo"), u'\u203A'}, {QStringLiteral("euro"), u'\u20AC'},
            {QStringLiteral("trade"), u'\u2122'}, {QStringLiteral("larr"), u'\u2190'}, {QStringLiteral("rarr"), u'\u2192'},
            {QStringLiteral("minus"), u'\u2212'}, {QStringLiteral("ne"), u'\u2260'}, {QStringLiteral("le"), u'\u2264'},
            {QStringLiteral("ge"), u'\u2265'}, {QStringLiteral("ensp"), u'\u2002'}, {QStringLiteral("emsp"), u'\u2003'},
            {QStringLiteral("thinsp"), u'\u2009'}, {QStringLiteral("zwnj"), u'\u200C'}, {QStringLiteral("zwj"), u'\u200D'}};
        for (size_t i = 0; i < std::size(latin); ++i) table.insert(QLatin1String(latin[i]), char16_t(0xA0 + i));
        return table;
    }();
    if (!name.startsWith(u'#')) {
        const auto it = names.constFind(name.toString());
        return it == names.cend() ? QString() : QString(QChar(*it));
    }
    const bool hex = name.size() > 1 && (name.at(1) == u'x' || name.at(1) == u'X');
    bool ok = false;
    const uint code = name.sliced(hex ? 2 : 1).toUInt(&ok, hex ? 16 : 10);
    if (!ok || code == 0 || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) return {};
    const char32_t point = code;
    return QString::fromUcs4(&point, 1);
}

PasteFields pasteAttributes(QStringView tag) {
    PasteFields fields;
    const qsizetype size = tag.size();
    qsizetype i = 0;
    while (i < size) {
        while (i < size && (isPasteSpace(tag.at(i)) || tag.at(i) == u'/')) ++i;
        const qsizetype from = i;
        while (i < size && !isPasteSpace(tag.at(i)) && tag.at(i) != u'=' && tag.at(i) != u'/') ++i;
        const QString name = tag.sliced(from, i - from).toString().toLower();
        while (i < size && isPasteSpace(tag.at(i))) ++i;
        QStringView value;
        if (i < size && tag.at(i) == u'=') {
            ++i;
            while (i < size && isPasteSpace(tag.at(i))) ++i;
            if (i < size && (tag.at(i) == u'"' || tag.at(i) == u'\'')) {
                const qsizetype close = tag.indexOf(tag.at(i), i + 1);
                const qsizetype end = close < 0 ? size : close;
                value = tag.sliced(i + 1, end - i - 1);
                i = qMin(end + 1, size);
            } else {
                const qsizetype start = i;
                while (i < size && !isPasteSpace(tag.at(i))) ++i;
                value = tag.sliced(start, i - start);
            }
        }
        if (!name.isEmpty() && !fields.contains(name)) fields.insert(name, value.toString());
    }
    return fields;
}

PasteFields pasteDeclarations(const QString& style) {
    PasteFields fields;
    for (const QStringView part : QStringView(style).split(u';', Qt::SkipEmptyParts)) {
        const qsizetype colon = part.indexOf(u':');
        if (colon <= 0) continue;
        QStringView value = part.sliced(colon + 1);
        if (const qsizetype bang = value.indexOf(u'!'); bang >= 0) value = value.first(bang);
        fields.insert(part.first(colon).trimmed().toString().toLower(), value.trimmed().toString().toLower());
    }
    return fields;
}

std::optional<double> pastePoints(QStringView value) {
    qsizetype n = 0;
    while (n < value.size() && (value.at(n).isDigit() || value.at(n) == u'.' || value.at(n) == u'-')) ++n;
    bool ok = false;
    const double number = value.first(n).toDouble(&ok);
    if (!ok) return std::nullopt;
    if (number == 0) return 0.0;
    static const QHash<QString, double> units{
        {QStringLiteral("pt"), 1.0}, {QStringLiteral("px"), 0.75}, {QStringLiteral("in"), 72.0}, {QStringLiteral("cm"), 28.35},
        {QStringLiteral("mm"), 2.835}, {QStringLiteral("pc"), 12.0}, {QStringLiteral("em"), 12.0}, {QStringLiteral("rem"), 12.0}};
    const auto unit = units.constFind(value.sliced(n).trimmed().toString());
    if (unit == units.cend()) return std::nullopt;
    return number * *unit;
}

std::optional<double> pasteMargin(const PasteFields& css, PasteSide side) {
    static const QString names[] = {QStringLiteral("margin-top"), QStringLiteral("margin-right"), QStringLiteral("margin-bottom"),
                                    QStringLiteral("margin-left")};
    if (const auto it = css.constFind(names[side]); it != css.cend()) return pastePoints(*it);
    const QStringList box = css.value(QStringLiteral("margin")).split(u' ', Qt::SkipEmptyParts);
    switch (box.size()) {
    case 1: return pastePoints(box.at(0));
    case 2: return pastePoints(box.at(side % 2));
    case 3: return pastePoints(box.at(side == PasteLeft ? 1 : side));
    case 4: return pastePoints(box.at(side));
    default: return std::nullopt;
    }
}

int pasteLevels(std::optional<double> points) {
    return points ? int(std::clamp(std::round(*points / kPasteIndentPoints), 0.0, double(kPasteMaxLevel))) : 0;
}

int pasteTagBits(const QString& name) {
    static const QHash<QString, int> bits{
        {QStringLiteral("b"), PasteBold}, {QStringLiteral("strong"), PasteBold}, {QStringLiteral("th"), PasteBold},
        {QStringLiteral("h1"), PasteBold}, {QStringLiteral("h2"), PasteBold}, {QStringLiteral("h3"), PasteBold},
        {QStringLiteral("h4"), PasteBold}, {QStringLiteral("h5"), PasteBold}, {QStringLiteral("h6"), PasteBold},
        {QStringLiteral("i"), PasteItalic}, {QStringLiteral("em"), PasteItalic}, {QStringLiteral("u"), PasteUnderline},
        {QStringLiteral("ins"), PasteUnderline}, {QStringLiteral("s"), PasteStrike}, {QStringLiteral("strike"), PasteStrike},
        {QStringLiteral("del"), PasteStrike}};
    return bits.value(name);
}

int pasteBits(int inherited, const QString& name, const PasteFields& css, bool link) {
    int lines = pasteTagBits(name);
    int bits = inherited | (lines & (PasteBold | PasteItalic));
    const QString weight = css.value(QStringLiteral("font-weight"));
    if (!weight.isEmpty()) {
        bool numeric = false;
        const int value = weight.toInt(&numeric);
        if (weight.startsWith(QLatin1String("bold")) || (numeric && value >= 600)) bits |= PasteBold;
        else if (numeric || weight == QLatin1String("normal") || weight == QLatin1String("lighter") || weight == QLatin1String("initial")) bits &= ~PasteBold;
    }
    const QString slant = css.value(QStringLiteral("font-style"));
    if (slant.startsWith(QLatin1String("italic")) || slant.startsWith(QLatin1String("oblique"))) bits |= PasteItalic;
    else if (slant == QLatin1String("normal") || slant == QLatin1String("initial")) bits &= ~PasteItalic;
    for (const QString& key : {QStringLiteral("text-decoration"), QStringLiteral("text-decoration-line")}) {
        const auto it = css.constFind(key);
        if (it == css.cend()) continue;
        lines = (it->contains(QLatin1String("underline")) ? PasteUnderline : 0) | (it->contains(QLatin1String("line-through")) ? PasteStrike : 0);
    }
    if (link) lines &= ~PasteUnderline;
    return bits | (lines & (PasteUnderline | PasteStrike));
}

PasteMarker pasteListKind(const PasteFields& css, PasteMarker fallback) {
    const QString style = css.value(QStringLiteral("list-style-type"), css.value(QStringLiteral("list-style")));
    if (style.isEmpty()) return fallback;
    if (style.contains(QLatin1String("lower-alpha")) || style.contains(QLatin1String("lower-latin"))) return PasteMarker::LowerAlpha;
    if (style.contains(QLatin1String("upper-alpha")) || style.contains(QLatin1String("upper-latin"))) return PasteMarker::UpperAlpha;
    if (style.contains(QLatin1String("decimal")) || style.contains(QLatin1String("roman"))) return PasteMarker::Decimal;
    if (style.contains(QLatin1String("disc")) || style.contains(QLatin1String("circle")) || style.contains(QLatin1String("square"))) return PasteMarker::Bullet;
    return style.contains(QLatin1String("none")) ? PasteMarker::None : fallback;
}

PasteMark pasteItemMark(PasteMarker kind, int number, int level) {
    PasteMark mark{kind, {}, 0, level};
    const bool letters = (kind == PasteMarker::LowerAlpha || kind == PasteMarker::UpperAlpha) && number >= 1 && number <= 26;
    if (letters) {
        mark.label = QChar(char16_t((kind == PasteMarker::LowerAlpha ? u'a' : u'A') + number - 1)) + QLatin1Char('.');
    } else if (kind != PasteMarker::Bullet && kind != PasteMarker::None) {
        mark.number = number;
        mark.label = QString::number(number) + QLatin1Char('.');
    }
    return mark;
}

PasteMark pasteLabelMark(const QString& raw, int level) {
    const QString label = raw.trimmed();
    if (label.isEmpty()) return {};
    const bool closed = label.endsWith(u'.') || label.endsWith(u')');
    const bool named = std::any_of(label.cbegin(), label.cend(), [](QChar c) { return c.isLetterOrNumber(); });
    if (!closed || !named) return {PasteMarker::Bullet, {}, 0, level};
    bool plain = false;
    const int number = QStringView(label).chopped(1).toInt(&plain);
    return {PasteMarker::Label, label, plain ? number : 0, level};
}

class PasteReader {
public:
    explicit PasteReader(const QString& html) : m_html(html), m_stack{PasteFrame{}} {
        static const QStringList officeMarks{QStringLiteral("urn:schemas-microsoft-com:office"), QStringLiteral("class=Mso"),
                                             QStringLiteral("class=\"Mso"), QStringLiteral("content=\"LibreOffice")};
        m_office = std::any_of(officeMarks.cbegin(), officeMarks.cend(), [this](const QString& mark) { return m_html.contains(mark); });
        m_stack.first().keepSpace = m_html.contains(QLatin1String("name=\"qrichtext\""));
    }

    HtmlPaste read() {
        const qsizetype size = m_html.size();
        qsizetype at = 0;
        while (at < size) {
            const qsizetype open = m_html.indexOf(u'<', at);
            const qsizetype end = open < 0 ? size : open;
            if (end > at) appendText(m_html.sliced(at, end - at));
            if (open < 0) break;
            at = readMarkup(open);
        }
        while (m_stack.size() > 1) pop();
        flushLine();
        return build();
    }

private:
    qsizetype readMarkup(qsizetype open) {
        const qsizetype size = m_html.size();
        const auto after = [this, size](QStringView mark, qsizetype from) {
            const qsizetype at = m_html.indexOf(mark, from);
            return at < 0 ? size : at + mark.size();
        };
        if (m_html.sliced(open).startsWith(u"<!--")) return after(u"-->", open + 4);
        const QChar next = open + 1 < size ? m_html.at(open + 1) : QChar();
        if (next == u'!' || next == u'?') return after(u">", open + 1);
        const bool closing = next == u'/';
        const qsizetype from = open + (closing ? 2 : 1);
        if (from >= size || !m_html.at(from).isLetter()) {
            if (closing) return after(u">", open + 1);
            appendText(u"<");
            return open + 1;
        }
        qsizetype i = from;
        while (i < size && !isPasteSpace(m_html.at(i)) && m_html.at(i) != u'>' && m_html.at(i) != u'/') ++i;
        const QString name = m_html.sliced(from, i - from).toString().toLower();
        const qsizetype end = tagEnd(i);
        const qsizetype rest = qMin(end + 1, size);
        if (closing) {
            closeTag(name);
            return rest;
        }
        static const QSet<QString> raw{QStringLiteral("script"), QStringLiteral("style"), QStringLiteral("title"), QStringLiteral("textarea"),
                                       QStringLiteral("iframe")};
        if (raw.contains(name)) {
            const qsizetype close = m_html.indexOf(QString(QLatin1String("</") + name), rest, Qt::CaseInsensitive);
            return close < 0 ? size : after(u">", close);
        }
        const QStringView attributes = m_html.sliced(i, end - i);
        openTag(name, pasteAttributes(attributes), attributes.endsWith(u'/'));
        return rest;
    }

    qsizetype tagEnd(qsizetype from) const {
        QChar last;
        for (qsizetype i = from; i < m_html.size(); ++i) {
            const QChar c = m_html.at(i);
            if (c == u'>') return i;
            if ((c == u'"' || c == u'\'') && last == u'=') {
                const qsizetype close = m_html.indexOf(c, i + 1);
                if (close >= 0) i = close;
            }
            if (!isPasteSpace(c)) last = c;
        }
        return m_html.size();
    }

    void openTag(const QString& name, const PasteFields& attributes, bool closed) {
        static const QSet<QString> blocks{
            QStringLiteral("p"), QStringLiteral("div"), QStringLiteral("h1"), QStringLiteral("h2"), QStringLiteral("h3"), QStringLiteral("h4"),
            QStringLiteral("h5"), QStringLiteral("h6"), QStringLiteral("ul"), QStringLiteral("ol"), QStringLiteral("li"), QStringLiteral("table"),
            QStringLiteral("tr"), QStringLiteral("blockquote"), QStringLiteral("pre"), QStringLiteral("section"), QStringLiteral("article"),
            QStringLiteral("header"), QStringLiteral("footer"), QStringLiteral("main"), QStringLiteral("aside"), QStringLiteral("nav"),
            QStringLiteral("figure"), QStringLiteral("figcaption"), QStringLiteral("address"), QStringLiteral("dl"), QStringLiteral("dt"),
            QStringLiteral("dd"), QStringLiteral("form"), QStringLiteral("fieldset"), QStringLiteral("details"), QStringLiteral("summary"),
            QStringLiteral("center"), QStringLiteral("caption"), QStringLiteral("hr")};
        static const QSet<QString> spaced{
            QStringLiteral("p"), QStringLiteral("h1"), QStringLiteral("h2"), QStringLiteral("h3"), QStringLiteral("h4"), QStringLiteral("h5"),
            QStringLiteral("h6"), QStringLiteral("ul"), QStringLiteral("ol"), QStringLiteral("table"), QStringLiteral("blockquote"),
            QStringLiteral("pre"), QStringLiteral("dl"), QStringLiteral("figure"), QStringLiteral("hr")};
        static const QSet<QString> empty{
            QStringLiteral("img"), QStringLiteral("meta"), QStringLiteral("link"), QStringLiteral("input"), QStringLiteral("wbr"),
            QStringLiteral("col"), QStringLiteral("area"), QStringLiteral("base"), QStringLiteral("embed"), QStringLiteral("source"),
            QStringLiteral("track"), QStringLiteral("param")};
        static const QSet<QString> unseen{QStringLiteral("head"), QStringLiteral("template"), QStringLiteral("noscript"), QStringLiteral("svg"),
                                          QStringLiteral("xml"), QStringLiteral("object"), QStringLiteral("select")};
        if (name == QLatin1String("br")) {
            if (!m_stack.last().hidden) lineBreak();
            return;
        }
        if (empty.contains(name)) return;
        const bool block = blocks.contains(name);
        const bool cell = name == QLatin1String("td") || name == QLatin1String("th");
        if (block) closeParagraph();
        if (name == QLatin1String("li")) closeOpen({name}, {QStringLiteral("ul"), QStringLiteral("ol")});
        else if (cell) closeOpen({QStringLiteral("td"), QStringLiteral("th")}, {QStringLiteral("tr"), QStringLiteral("table")});
        else if (name == QLatin1String("tr")) closeOpen({name}, {QStringLiteral("table")});

        const PasteFields css = pasteDeclarations(attributes.value(QStringLiteral("style")));
        const PasteFrame& outer = m_stack.last();
        PasteFrame frame = outer;
        frame.name = name;
        frame.block = block;
        frame.ownsLabel = false;
        frame.ownsMark = false;
        frame.nextNumber = 1;
        frame.cells = 0;
        frame.hidden = outer.hidden || unseen.contains(name) || css.value(QStringLiteral("display")) == QLatin1String("none");
        frame.link = outer.link || name == QLatin1String("a");
        frame.code = outer.code || name == QLatin1String("pre");
        frame.bits = frame.code ? 0 : pasteBits(outer.bits, name, css, frame.link);
        frame.gap = block && spaced.contains(name) && !m_office && !outer.item
                    && (pasteMargin(css, PasteBottom).value_or(1) > 0 || pasteMargin(css, PasteTop).value_or(0) > 0);
        const QString space = css.value(QStringLiteral("white-space"), css.value(QStringLiteral("white-space-collapse")));
        if (frame.code) frame.keepSpace = true;
        else if (!space.isEmpty()) frame.keepSpace = space.startsWith(QLatin1String("pre")) || space.startsWith(QLatin1String("break-spaces"));
        if (block && !frame.hidden) edge(frame.gap, outer.cell);
        if (name == QLatin1String("tr")) flushLine();
        readParagraph(frame, css);
        readList(frame, css, attributes);
        if (cell) openCell(frame);
        m_preStart = name == QLatin1String("pre");
        if (closed || name == QLatin1String("hr") || m_stack.size() >= kPasteDepth) return;
        m_stack.append(frame);
    }

    void readParagraph(PasteFrame& frame, const PasteFields& css) {
        const QString office = css.value(QStringLiteral("mso-list"));
        if (office == QLatin1String("ignore")) {
            frame.label = true;
            frame.ownsLabel = true;
            m_label.clear();
            return;
        }
        const bool heading = frame.name.size() == 2 && frame.name.at(0) == u'h' && frame.name.at(1).isDigit();
        if (const qsizetype at = office.indexOf(QLatin1String("level")); at >= 0) {
            qsizetype end = at + 5;
            while (end < office.size() && office.at(end).isDigit()) ++end;
            m_officeLevel = qBound(1, QStringView(office).sliced(at + 5, end - at - 5).toInt(), kPasteMaxLevel);
            frame.ownsMark = true;
        } else if (!frame.item && (heading || frame.name == QLatin1String("p"))) {
            frame.indent += pasteLevels(pasteMargin(css, PasteLeft)) + qBound(0, css.value(QStringLiteral("-qt-block-indent")).toInt(), kPasteMaxLevel);
        } else if (frame.name == QLatin1String("blockquote")) {
            ++frame.indent;
        }
        frame.indent = qBound(0, frame.indent, kPasteMaxLevel);
    }

    void readList(PasteFrame& frame, const PasteFields& css, const PasteFields& attributes) {
        const bool numbered = frame.name == QLatin1String("ol");
        if (numbered || frame.name == QLatin1String("ul")) {
            const QString type = attributes.value(QStringLiteral("type"));
            const PasteMarker letters = type == QLatin1String("a") ? PasteMarker::LowerAlpha
                                        : type == QLatin1String("A") ? PasteMarker::UpperAlpha : PasteMarker::Decimal;
            frame.list = pasteListKind(css, numbered ? letters : PasteMarker::Bullet);
            frame.item = true;
            if (frame.list != PasteMarker::None) frame.listLevel = qMin(frame.listLevel + 1, kPasteMaxLevel);
            bool given = false;
            const int start = attributes.value(QStringLiteral("start")).toInt(&given);
            if (given) frame.nextNumber = start;
            return;
        }
        if (frame.name != QLatin1String("li")) return;
        const auto owner = std::find_if(m_stack.rbegin(), m_stack.rend(), [](const PasteFrame& f) {
            return f.name == QLatin1String("ul") || f.name == QLatin1String("ol");
        });
        bool given = false;
        int number = attributes.value(QStringLiteral("value")).toInt(&given);
        if (owner != m_stack.rend()) {
            if (!given) number = owner->nextNumber;
            owner->nextNumber = number < 1000000 ? number + 1 : number;
        }
        frame.item = true;
        frame.ownsMark = true;
        const PasteMarker kind = pasteListKind(css, owner == m_stack.rend() ? PasteMarker::Bullet : owner->list);
        m_mark = {};
        if (kind == PasteMarker::None) return;
        const int told = qMax(attributes.value(QStringLiteral("aria-level")).toInt(), attributes.value(QStringLiteral("data-aria-level")).toInt());
        frame.listLevel = qBound(1, qMax(frame.listLevel, told), kPasteMaxLevel);
        m_mark = pasteItemMark(kind, number, frame.listLevel);
    }

    void openCell(PasteFrame& frame) {
        frame.cell = true;
        frame.item = true;
        if (frame.hidden) return;
        const auto row = std::find_if(m_stack.rbegin(), m_stack.rend(), [](const PasteFrame& f) {
            return f.name == QLatin1String("tr") || f.name == QLatin1String("table");
        });
        if (row == m_stack.rend() || row->cells++ == 0) return;
        m_break = false;
        append(u'\t', 0);
        m_soft = true;
    }

    void pop() {
        const PasteFrame frame = m_stack.takeLast();
        if (frame.ownsLabel) m_mark = pasteLabelMark(m_label, m_officeLevel);
        if (frame.block && !frame.hidden) edge(frame.gap, frame.cell);
        if (frame.ownsMark) m_mark = {};
    }

    void popTo(qsizetype size) {
        while (m_stack.size() > size) pop();
    }

    void closeTag(const QString& name) {
        for (qsizetype i = m_stack.size() - 1; i > 0; --i) {
            if (m_stack.at(i).name != name) continue;
            popTo(i);
            return;
        }
    }

    void closeParagraph() {
        for (qsizetype i = m_stack.size() - 1; i > 0; --i) {
            if (!m_stack.at(i).block) continue;
            if (m_stack.at(i).name == QLatin1String("p")) popTo(i);
            return;
        }
    }

    void closeOpen(const QStringList& names, const QStringList& owners) {
        for (qsizetype i = m_stack.size() - 1; i > 0; --i) {
            if (owners.contains(m_stack.at(i).name)) return;
            if (!names.contains(m_stack.at(i).name)) continue;
            popTo(i);
            return;
        }
    }

    void edge(bool gap, bool cell) {
        if (m_line.open && !m_break) {
            if (!cell && isPasteBlank(m_line.text) && !m_line.text.contains(u'\t')) dropLine();
            else if (!cell || !m_line.text.endsWith(u'\t')) m_break = true;
        }
        if (gap) m_gap = true;
    }

    void lineBreak() {
        if (m_line.open && !m_break && !isPasteBlank(m_line.text)) {
            m_break = true;
            return;
        }
        if (m_line.open && !m_break) dropLine();
        m_gap = true;
    }

    void dropLine() {
        if (m_line.mark.kind != PasteMarker::None) m_mark = m_line.mark;
        m_line = {};
        m_gap = true;
    }

    void appendText(QStringView text) {
        const PasteFrame& frame = m_stack.last();
        if (frame.hidden) return;
        const bool fresh = !m_line.open || m_break;
        if (frame.keepSpace && !frame.code && !frame.label && fresh && text.contains(u'\n') && text.trimmed().isEmpty()) return;
        for (qsizetype i = 0; i < text.size(); ++i) {
            if (text.at(i) == u'&') {
                const qsizetype end = text.sliced(i, qMin<qsizetype>(text.size() - i, 12)).indexOf(u';');
                const QString decoded = end > 1 ? pasteEntity(text.sliced(i + 1, end - 1)) : QString();
                if (!decoded.isEmpty()) {
                    for (const QChar c : decoded) put(c, frame);
                    i += end;
                    continue;
                }
            }
            put(text.at(i), frame);
        }
    }

    void put(QChar c, const PasteFrame& frame) {
        if (frame.label) {
            m_label += c;
            return;
        }
        const char16_t code = c.unicode();
        if (std::exchange(m_preStart, false) && code == u'\n') return;
        if (code == 0x2028 || code == 0x2029 || (code == u'\n' && frame.keepSpace)) {
            lineBreak();
            return;
        }
        if (isPasteSpace(c) && !frame.keepSpace) {
            if (!m_line.open || m_break || m_soft) return;
            append(u' ', frame.bits);
            m_soft = true;
            return;
        }
        const bool noise = (code < 0x20 && code != u'\t') || (code >= 0x7F && code < 0xA0) || code == 0xAD || code == 0x200B || code == 0xFEFF
                           || code == 0xFFFC || (code >= 0xFDD0 && code <= 0xFDEF) || code >= 0xFFFE;
        if (noise) return;
        append(code == 0xA0 ? QChar(u' ') : c, frame.bits);
        m_soft = false;
    }

    void append(QChar c, int bits) {
        if (!m_line.open || m_break) startLine();
        const int at = int(m_line.text.size());
        m_line.text += c;
        if (bits == 0) return;
        if (!m_line.spans.isEmpty()) {
            PasteSpan& last = m_line.spans.last();
            if (last.bits == bits && last.start + last.len == at) {
                ++last.len;
                return;
            }
        }
        m_line.spans.append(PasteSpan{at, 1, bits});
    }

    void startLine() {
        flushLine();
        const PasteFrame& frame = m_stack.last();
        m_line.open = true;
        m_line.gapBefore = std::exchange(m_gap, false);
        m_line.mark = std::exchange(m_mark, {});
        m_line.indent = qMin(frame.indent + frame.listLevel, kPasteMaxLevel);
        m_soft = false;
    }

    void flushLine() {
        m_break = false;
        if (!m_line.open) return;
        PasteLine line = std::exchange(m_line, {});
        while (!line.text.isEmpty() && line.text.back().isSpace()) line.text.chop(1);
        if (line.text.isEmpty()) {
            m_gap |= line.gapBefore;
            return;
        }
        const int size = int(line.text.size());
        line.spans.removeIf([size](const PasteSpan& span) { return span.start >= size; });
        if (!line.spans.isEmpty()) line.spans.last().len = qMin(line.spans.last().len, size - line.spans.last().start);
        if (!m_lines.isEmpty() && m_lines.last().mark.kind != PasteMarker::None && line.mark.kind != PasteMarker::None) line.gapBefore = false;
        m_lines.append(std::move(line));
    }

    QSet<qsizetype> numberedRows() const {
        struct Run {
            qsizetype first{0};
            qsizetype last{0};
        };
        const auto counts = [this](qsizetype i) { return m_lines.at(i).mark.number > 0 && m_lines.at(i).mark.level == 1; };
        QList<Run> runs;
        for (qsizetype i = 0; i < m_lines.size(); ++i) {
            if (!counts(i)) continue;
            const bool follows = !runs.isEmpty() && runs.last().last == i - 1 && m_lines.at(i - 1).mark.number + 1 == m_lines.at(i).mark.number;
            if (follows) runs.last().last = i;
            else runs.append(Run{i, i});
        }
        QSet<qsizetype> rows;
        for (qsizetype r = 0; r < runs.size(); ++r) {
            const Run& run = runs.at(r);
            const bool starts = m_lines.at(run.first).mark.number == 1;
            const bool touchesPrevious = r > 0 && runs.at(r - 1).last + 1 == run.first;
            const bool ends = r + 1 == runs.size()
                              || (m_lines.at(runs.at(r + 1).first).mark.number == 1 && runs.at(r + 1).first > run.last + 1);
            if (!starts || touchesPrevious || !ends) continue;
            for (qsizetype i = run.first; i <= run.last; ++i) rows.insert(i);
        }
        return rows;
    }

    HtmlPaste build() const {
        static const std::pair<int, QString> keys[] = {{PasteBold, QStringLiteral("b")}, {PasteItalic, QStringLiteral("i")},
                                                       {PasteUnderline, QStringLiteral("u")}, {PasteStrike, QStringLiteral("s")}};
        const QSet<qsizetype> numbered = numberedRows();
        HtmlPaste out;
        QList<PasteStyle> styles;
        for (qsizetype i = 0; i < m_lines.size(); ++i) {
            const PasteLine& line = m_lines.at(i);
            if (i > 0) out.text += line.gapBefore ? QStringLiteral("\n\n") : QStringLiteral("\n");
            const int start = int(out.text.size());
            const bool bullet = line.mark.kind == PasteMarker::Bullet;
            const bool listed = line.mark.kind != PasteMarker::None;
            const bool native = listed && line.mark.level == 1 && (bullet || numbered.contains(i));
            if (listed && !native) out.text += bullet ? QStringLiteral("- ") : line.mark.label + QLatin1Char(' ');
            const int body = int(out.text.size());
            out.text += line.text;
            const int len = int(out.text.size()) - start;
            const int level = listed ? line.mark.level : line.indent;
            if (native) styles.append({start, len, bullet ? QStringLiteral("lst_1") : QStringLiteral("lst_2")});
            else if (level > 0) styles.append({start, len, QStringLiteral("ind_%1").arg(level * 10)});
            for (const auto& [bit, st] : keys) {
                PasteStyle open;
                for (const PasteSpan& span : line.spans) {
                    if ((span.bits & bit) == 0) continue;
                    if (open.len > 0 && open.start + open.len == body + span.start) {
                        open.len += span.len;
                        continue;
                    }
                    if (open.len > 0) styles.append(open);
                    open = {body + span.start, span.len, st};
                }
                if (open.len > 0) styles.append(open);
            }
        }
        std::sort(styles.begin(), styles.end(), [](const PasteStyle& a, const PasteStyle& b) {
            return a.start != b.start ? a.start < b.start : a.st < b.st;
        });
        out.styles.reserve(styles.size());
        for (const PasteStyle& s : std::as_const(styles)) out.styles.append(QVariantMap{{"start", s.start}, {"len", s.len}, {"st", s.st}});
        return out;
    }

    QStringView m_html;
    QList<PasteFrame> m_stack;
    QList<PasteLine> m_lines;
    PasteLine m_line;
    PasteMark m_mark;
    QString m_label;
    int m_officeLevel{1};
    bool m_office{false};
    bool m_break{false};
    bool m_gap{false};
    bool m_soft{false};
    bool m_preStart{false};
};

}

HtmlPaste HtmlPaste::fromHtml(const QString& html) {
    if (html.size() > kMaxChars) return {};
    return PasteReader(html).read();
}

}
