#include "message_splitter.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTextBoundaryFinder>

namespace Zalos::Core::Models {

namespace {

int unitBytes(QChar c) {
    const ushort u = c.unicode();
    if (u < 0x80) return 1;
    if (u < 0x800) return 2;
    if (c.isSurrogate()) return 2;
    return 3;
}

bool isSeparator(QChar c) {
    static const QString separators = QStringLiteral("  ,;)?!.");
    return separators.contains(c) || c.isSpace();
}

QJsonArray clipStyles(const QJsonArray& styles, int from, int to) {
    QJsonArray out;
    for (const QJsonValue& v : styles) {
        const QJsonObject o = v.toObject();
        const int s = o.value(QStringLiteral("start")).toInt();
        const int e = s + o.value(QStringLiteral("len")).toInt();
        const int cs = qMax(s, from);
        const int ce = qMin(e, to);
        if (ce <= cs) continue;
        QJsonObject c = o;
        c.insert(QStringLiteral("start"), cs - from);
        c.insert(QStringLiteral("len"), ce - cs);
        out.append(c);
    }
    return out;
}

QJsonArray clipMentions(const QJsonArray& mentions, int from, int to) {
    QJsonArray out;
    for (const QJsonValue& v : mentions) {
        const QJsonObject o = v.toObject();
        const int pos = o.value(QStringLiteral("pos")).toInt();
        const int len = o.value(QStringLiteral("len")).toInt();
        if (pos < from || pos + len > to || len <= 0) continue;
        QJsonObject c = o;
        c.insert(QStringLiteral("pos"), pos - from);
        out.append(c);
    }
    return out;
}

int stylesBytes(const QJsonArray& styles) {
    if (styles.isEmpty()) return 0;
    return int(QJsonDocument(styles).toJson(QJsonDocument::Compact).size());
}

class Planner {
public:
    Planner(const QString& text, const QJsonArray& mentions, const QJsonArray& styles, int maxBytes)
        : m_text(text), m_mentions(mentions), m_styles(styles), m_max(maxBytes),
          m_graphemes(QTextBoundaryFinder::Grapheme, text) {
        m_prefix.resize(text.size() + 1);
        m_prefix[0] = 0;
        for (int i = 0; i < text.size(); ++i) m_prefix[i + 1] = m_prefix[i] + unitBytes(text.at(i));
    }

    int size(int from, int to) const {
        return m_prefix[to] - m_prefix[from] + stylesBytes(clipStyles(m_styles, from, to));
    }

    bool fits(int from, int to) const { return size(from, to) <= m_max; }

    int nextCut(int from) {
        const int n = int(m_text.size());
        if (fits(from, n)) return n;
        int best = -1;
        for (int p = from;;) {
            const int nl = int(m_text.indexOf(QLatin1Char('\n'), p));
            if (nl < 0) break;
            if (!fits(from, nl + 1)) break;
            best = nl + 1;
            p = nl + 1;
        }
        if (best > from) return best;
        int lineEnd = int(m_text.indexOf(QLatin1Char('\n'), from));
        if (lineEnd < 0) lineEnd = n;
        if (lineEnd > from && fits(from, lineEnd)) return lineEnd;
        return cutInsideLine(from, lineEnd);
    }

private:
    int cutInsideLine(int from, int lineEnd) {
        int lo = from + 1;
        int hi = lineEnd;
        while (lo < hi) {
            const int mid = lo + (hi - lo + 1) / 2;
            if (fits(from, mid)) lo = mid;
            else hi = mid - 1;
        }
        int cut = lo;
        const int window = qMax(1, int((lineEnd - from) * 0.05));
        for (int r = cut - 1; r > from && r >= cut - window; --r) {
            if (isSeparator(m_text.at(r))) {
                cut = r + 1;
                break;
            }
        }
        cut = avoidMention(from, cut);
        while (cut > from + 1 && !isBoundary(cut)) --cut;
        return cut;
    }

    int avoidMention(int from, int cut) const {
        for (const QJsonValue& v : m_mentions) {
            const QJsonObject o = v.toObject();
            const int pos = o.value(QStringLiteral("pos")).toInt();
            const int end = pos + o.value(QStringLiteral("len")).toInt();
            if (pos < cut && cut < end) return pos > from ? pos : end;
        }
        return cut;
    }

    bool isBoundary(int pos) {
        if (pos <= 0 || pos >= m_text.size()) return true;
        m_graphemes.setPosition(pos);
        return m_graphemes.isAtBoundary();
    }

    const QString& m_text;
    const QJsonArray& m_mentions;
    const QJsonArray& m_styles;
    const int m_max;
    QTextBoundaryFinder m_graphemes;
    QVector<int> m_prefix;
};

}

int MessageSplitter::utf8Length(QStringView text) {
    int bytes = 0;
    for (QChar c : text) bytes += unitBytes(c);
    return bytes;
}

int MessageSplitter::wireSize(const QString& text, const QJsonArray& styles) {
    return utf8Length(text) + stylesBytes(styles);
}

bool MessageSplitter::fitsOneMessage(const QString& text, const QJsonArray& styles) {
    return wireSize(text, styles) <= kMaxWireBytes;
}

QVector<MessagePiece> MessageSplitter::split(const QString& text, const QJsonArray& mentions,
                                             const QJsonArray& styles, int maxBytes) {
    QVector<MessagePiece> pieces;
    const int n = int(text.size());
    if (n == 0 || maxBytes <= 0) return pieces;
    if (wireSize(text, styles) <= maxBytes) {
        pieces.append({text, mentions, styles});
        return pieces;
    }
    Planner planner(text, mentions, styles, maxBytes);
    int from = 0;
    while (from < n) {
        while (from < n && text.at(from).isSpace()) ++from;
        if (from >= n) break;
        const int to = qMax(from + 1, planner.nextCut(from));
        int end = to;
        while (end > from && text.at(end - 1).isSpace()) --end;
        if (end > from) {
            pieces.append({text.mid(from, end - from), clipMentions(mentions, from, end),
                           clipStyles(styles, from, end)});
        }
        from = to;
    }
    return pieces;
}

}
