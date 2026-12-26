#include "models/message_model_internal.h"

#include "models/zalo_icon_emoticons.h"

#include <QRegularExpression>
#include <QSet>
#include <algorithm>

namespace Zalos::Core::Models {

namespace {
constexpr int kSmallEmojiPx = 16;
constexpr int kNormalEmojiPx = 19;
constexpr int kLargeEmojiPx = 23;
constexpr int kGiantEmojiPx = 30;

int emojiBaseFor(const QString& size) {
    if (size == QLatin1String("f_13")) return kSmallEmojiPx;
    if (size == QLatin1String("f_18")) return kLargeEmojiPx;
    if (size == QLatin1String("f_20")) return kGiantEmojiPx;
    return kNormalEmojiPx;
}

bool isEmoticonStartBoundary(QChar c) { return c.isSpace(); }

bool isEmoticonEndBoundary(QChar c) { return c.isSpace(); }

QString convertEmoticons(const QString& text) {
    if (text.isEmpty()) return text;
    struct EmoticonRule {
        const char* code;
        const char* emoji;
    };
    static constexpr EmoticonRule rules[] = {
        {"/-thanks", "👏"}, {"/-coffee", "☕"}, {"/-heart", "❤️"},
        {"/-strong", "👍"}, {"/-break", "💔"}, {"/-punch", "✊"},
        {"/-share", "🤝"}, {"/-loveu", "🤟"}, {"/-rose", "🌹"},
        {"/-fade", "🥀"}, {"/-bome", "💣"}, {"/-cake", "🎂"},
        {"/-shit", "💩"}, {"/-weak", "👎"}, {"/-flag", "🇻🇳"},
        {"/-beer", "🍺"}, {":-((", "😭"}, {":)))", "😆"},
        {"=)))", "🤣"}, {"$ -)", "🤑"}, {"$-)", "🤑"},
        {"/--|", "😐"}, {":--|", "😟"}, {"/-bd", "🔪"},
        {"/-li", "⚡"}, {"/-ok", "👌"}, {"/-no", "☝️"},
        {"/-bad", "🤙"}, {"/-jj", "🎉"}, {"_()_", "🙏"},
        {":-D", "😀"}, {":-P", "😛"}, {":-p", "😛"},
        {":-o", "🥱"}, {";-)", "😏"}, {":-)", "🙂"},
        {":-(", "🙁"}, {":-*", "😘"}, {":-/", "😕"},
        {":-h", "😡"}, {":-f", "😵‍💫"}, {":-<", "😒"},
        {";-d", "😌"}, {";-x", "🤫"}, {";-!", "💀"},
        {"8-)", "😎"}, {"b-)", "😀"}, {"p-(", "😞"},
        {"&-(", "😰"}, {">-|", "😠"}, {"|-)", "🫩"},
        {":v:", "✌️"}, {"=))", "🤣"}, {":((", "😢"},
        {":')", "😂"}, {":d", "😁"}, {":p", "😜"},
        {":o", "😲"}, {";)", "😉"}, {":)", "🙂"},
        {":(", "🙁"}, {":*", "😚"}, {":|", "😑"},
        {":/", "😕"}, {":b", "😍"}, {";d", "🤔"},
        {":>", "🤣"}, {";p", "🤭"}, {";o", "🙄"},
        {":$", "☺️"}, {":q", "😫"}, {":z", "😴"},
        {":x", "🤐"}, {"8*", "🥺"}, {":t", "🤮"},
        {";g", "😋"}, {"/-v", "✌️"}, {"<3", "❤️"},
        {"--b", "😓"}, {";8", "😫"},
    };
    struct CompiledRule {
        QString code;
        QString emoji;
        int len;
    };
    struct LookupTable {
        bool hasTrigger[128]{};
        QVector<CompiledRule> buckets[128];
        void add(QByteArrayView code, const QString& emoji) {
            const auto u = static_cast<unsigned char>(code.front());
            hasTrigger[u] = true;
            buckets[u].append({QString::fromLatin1(code), emoji, int(code.size())});
        }
        bool contains(const QString& code) const {
            const auto& bucket = buckets[code.front().unicode()];
            return std::any_of(bucket.cbegin(), bucket.cend(), [&code](const CompiledRule& r) { return r.code == code; });
        }
        LookupTable() {
            for (int k = 0; k < kZaloIconEmoticonCount; ++k)
                add(kZaloIconEmoticons[k].code, QString(QChar(char16_t(kZaloIconMarkerBase + k))));
            for (const auto& r : rules) add(r.code, QString::fromUtf8(r.emoji));
            for (int u = 0; u < 128; ++u) {
                const QVector<CompiledRule> bucket = buckets[u];
                for (const CompiledRule& r : bucket) {
                    const QString upper = r.code.toUpper();
                    if (contains(upper)) continue;
                    add(upper.toLatin1(), r.emoji);
                }
            }
        }
    };
    static const LookupTable table;

    const int n = text.size();
    bool anyTrigger = false;
    for (int i = 0; i < n; ++i) {
        const char16_t u = text.at(i).unicode();
        if (u < 128 && table.hasTrigger[u]) {
            anyTrigger = true;
            break;
        }
    }
    if (!anyTrigger) return text;

    const QStringView view(text);
    QString res;
    res.reserve(n);
    int i = 0;
    while (i < n) {
        bool matched = false;
        const char16_t u = text.at(i).unicode();
        if (u < 128 && table.hasTrigger[u]) {
            const auto& bucket = table.buckets[u];
            for (const auto& r : bucket) {
                if (i + r.len <= n && view.mid(i, r.len).compare(r.code) == 0) {
                    const bool startOk = (i == 0 || isEmoticonStartBoundary(text.at(i - 1)));
                    const bool endOk = (i + r.len == n || isEmoticonEndBoundary(text.at(i + r.len)));
                    if (startOk && endOk) {
                        res += r.emoji;
                        i += r.len;
                        matched = true;
                        break;
                    }
                }
            }
        }
        if (!matched) {
            res += text.at(i);
            ++i;
        }
    }
    return res;
}

char32_t readCodePoint(const QString& s, int pos, int* step) {
    const QChar ch = s.at(pos);
    if (ch.isHighSurrogate() && pos + 1 < s.size() && s.at(pos + 1).isLowSurrogate()) {
        *step = 2;
        return QChar::surrogateToUcs4(ch, s.at(pos + 1));
    }
    *step = 1;
    return ch.unicode();
}

bool isEmojiBase(char32_t cp) {
    if (cp >= 0x1F000 && cp <= 0x1FAFF) return true;
    if (cp >= 0x1F170 && cp <= 0x1F251) return true;
    if (cp >= 0x2600 && cp <= 0x27BF) return true;
    switch (cp) {
        case 0x203C:
        case 0x2049:
        case 0x231A:
        case 0x231B:
        case 0x2328:
        case 0x23CF:
        case 0x25AA:
        case 0x25AB:
        case 0x25B6:
        case 0x25C0:
        case 0x2934:
        case 0x2935:
        case 0x2B1B:
        case 0x2B1C:
        case 0x2B50:
        case 0x2B55:
        case 0x3030:
        case 0x303D:
        case 0x3297:
        case 0x3299:
            return true;
        default:
            break;
    }
    return (cp >= 0x23E9 && cp <= 0x23F3) || (cp >= 0x23F8 && cp <= 0x23FA)
           || (cp >= 0x25FB && cp <= 0x25FE) || (cp >= 0x2B05 && cp <= 0x2B07);
}

bool isRegionalIndicator(char32_t cp) {
    return cp >= 0x1F1E6 && cp <= 0x1F1FF;
}

bool isEmojiClusterAt(const QString& s, int pos, int* nextPos) {
    if (pos < 0 || pos >= s.size()) return false;
    const int n = s.size();
    int step = 0;
    const char32_t first = readCodePoint(s, pos, &step);
    int cur = pos + step;

    if ((first >= U'0' && first <= U'9') || first == U'#' || first == U'*') {
        if (cur < n && s.at(cur).unicode() == 0xFE0F) ++cur;
        if (cur < n && s.at(cur).unicode() == 0x20E3) {
            if (nextPos) *nextPos = cur + 1;
            return true;
        }
        return false;
    }

    if (isRegionalIndicator(first)) {
        if (cur < n) {
            int s2 = 0;
            const char32_t second = readCodePoint(s, cur, &s2);
            if (isRegionalIndicator(second)) {
                if (nextPos) *nextPos = cur + s2;
                return true;
            }
        }
        return false;
    }

    if (!isEmojiBase(first)) return false;

    auto consumeModifiers = [&](int& idx) -> bool {
        while (idx < n) {
            int ms = 0;
            const char32_t mcp = readCodePoint(s, idx, &ms);
            if (mcp == 0xFE0E) return false;
            if (mcp == 0xFE0F || mcp == 0x20E3
                || (mcp >= 0x1F3FB && mcp <= 0x1F3FF)
                || (mcp >= 0xE0020 && mcp <= 0xE007F)) {
                idx += ms;
                continue;
            }
            break;
        }
        return true;
    };

    if (!consumeModifiers(cur)) return false;

    while (cur < n && s.at(cur).unicode() == 0x200D) {
        int probe = cur + 1;
        if (probe >= n) break;
        int js = 0;
        const char32_t nextBase = readCodePoint(s, probe, &js);
        if (!isEmojiBase(nextBase)) break;
        probe += js;
        if (!consumeModifiers(probe)) return false;
        cur = probe;
    }

    if (nextPos) *nextPos = cur;
    return true;
}

QString anchorHtml(const QString& href, const QString& label) {
    return QStringLiteral("<a href=\"%1\">%2</a>").arg(href.toHtmlEscaped(), label.toHtmlEscaped());
}

const ZaloIconEmoticon* iconEmoticonAt(QStringView view, int i) {
    const int slot = view.at(i).unicode() - kZaloIconMarkerBase;
    return slot >= 0 && slot < kZaloIconEmoticonCount ? &kZaloIconEmoticons[slot] : nullptr;
}

QString emoticonHtml(const QString& text, int emojiPx) {
    const QString converted = convertEmoticons(text);
    const QStringView view(converted);
    const int n = converted.size();
    QString out;
    out.reserve(n + 32);
    int i = 0;
    while (i < n) {
        if (const ZaloIconEmoticon* icon = iconEmoticonAt(view, i)) {
            out += QStringLiteral("<img src=\"image://icon/%1/%2\" width=\"%2\" height=\"%2\" align=\"top\"/>"
                                  "<span style=\"font-family:'Twemoji Mozilla';font-size:%2px;\">&#65039;</span>")
                       .arg(QString(icon->icon))
                       .arg(emojiPx);
            ++i;
            continue;
        }
        int nextEmoji = 0;
        if (isEmojiClusterAt(converted, i, &nextEmoji)) {
            int end = nextEmoji;
            while (end < n && !iconEmoticonAt(view, end)
                   && isEmojiClusterAt(converted, end, &nextEmoji)) {
                end = nextEmoji;
            }
            out += QStringLiteral("<span style=\"font-size:%1px;\">%2</span>")
                       .arg(emojiPx)
                       .arg(converted.mid(i, end - i));
            i = end;
            continue;
        }
        const QChar ch = converted.at(i);
        if (ch == QLatin1Char('\n')) out += QStringLiteral("<br>");
        else if (ch == QLatin1Char('&')) out += QStringLiteral("&amp;");
        else if (ch == QLatin1Char('<')) out += QStringLiteral("&lt;");
        else if (ch == QLatin1Char('>')) out += QStringLiteral("&gt;");
        else if (ch == QLatin1Char('"')) out += QStringLiteral("&quot;");
        else out += ch;
        ++i;
    }
    return out;
}

int computeJumboEmojiSize(const MessageItem& item) {
    if (item.messageType != QLatin1String("text") || item.isRecalled
        || !item.quoteMsgId.isEmpty() || !item.quoteText.isEmpty()
        || !item.mentions.isEmpty()
        || !item.extra.value(QStringLiteral("styles")).toList().isEmpty()) {
        return 0;
    }
    return MessageModel::jumboEmojiSizeFor(item.text);
}

bool htmlHasRichMarkup(const QString& html, const QString& plainText) {
    if (html.contains(QLatin1String("<a")) || html.contains(QLatin1String("<img"))
        || html.contains(QLatin1String("<span")) || html.contains(QLatin1String("<b>"))
        || html.contains(QLatin1String("<i>")) || html.contains(QLatin1String("<u>"))
        || html.contains(QLatin1String("<s>"))) {
        return true;
    }
    QString escaped = plainText.toHtmlEscaped();
    escaped.replace(QLatin1Char('\n'), QStringLiteral("<br>"));
    return html != escaped;
}
}

namespace Detail {
int itemJumboEmojiSize(const MessageItem& item) {
    if (item.jumboCache < 0) item.jumboCache = qint16(computeJumboEmojiSize(item));
    return item.jumboCache;
}
}

MessageModel::RichTextEntry MessageModel::buildRichTextEntry(const MessageItem& item) const {
    if (const RichTextEntry* cached = item.id.isEmpty() ? nullptr : m_richTextLru.object(item.id);
        cached && cached->revision == item.derivedRevision) {
        return *cached;
    }
    const QString text = Detail::displayText(item);
    const int baseJumboPx = Detail::itemJumboEmojiSize(item);
    QString html;
    if (baseJumboPx > 0) {
        const int jumboPx = Detail::scaledPx(baseJumboPx, m_uiScale);
        html = QStringLiteral("<span style=\"font-size:%1px;\">%2</span>")
                   .arg(jumboPx * 3 / 4)
                   .arg(emoticonHtml(text, jumboPx));
    } else {
        const QVariantList styles = item.extra.value("styles").toList();
        html = !styles.isEmpty()
            ? styledHtml(text, item.mentions, styles, m_uiScale)
            : (item.mentions.isEmpty() ? linkify(text, m_uiScale) : linkify(text, item.mentions, m_uiScale));
    }
    const bool rich = htmlHasRichMarkup(html, text);
    if (!rich) html.clear();
    RichTextEntry entry{html, item.derivedRevision, rich};
    if (!item.id.isEmpty()) m_richTextLru.insert(item.id, new RichTextEntry(entry), richTextEntryCost(item.id, html));
    return entry;
}

QVector<MessageModel::LinkSpan> MessageModel::findLinks(const QString& text) {
    static const QRegularExpression url(
        QStringLiteral(R"((?:https?://|www\.)[^\s<>"']+|(?<![@\w./:-])(?:[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\.)+)"
                       R"((?:com|net|org|vn|me|io|co|tv|app|ly|gl|gg|link|info|biz|edu|gov|xyz|site|online|shop|store|)"
                       R"(dev|page|to|asia|top|ai|cc|so|be|us|uk|jp|kr|cn|watch|news|live|video|blog|club|fun|pro|world|tech|ws)(?![\w-])(?::\d{2,5})?(?:[/?#][^\s<>"']*)?)"),
        QRegularExpression::CaseInsensitiveOption);
    QVector<LinkSpan> out;
    if (!text.contains(QLatin1Char('.'))) return out;
    auto it = url.globalMatch(text);
    while (it.hasNext()) {
        const auto m = it.next();
        QString link = m.captured(0);
        while (!link.isEmpty() && QStringLiteral(".,;:!?)]}").contains(link.back())) link.chop(1);
        if (link.isEmpty()) continue;
        const bool hasScheme = link.startsWith(QLatin1String("http://"), Qt::CaseInsensitive)
                               || link.startsWith(QLatin1String("https://"), Qt::CaseInsensitive);
        out.append({int(m.capturedStart()), int(link.size()), hasScheme ? link : QStringLiteral("https://") + link});
    }
    return out;
}

int MessageModel::jumboEmojiSizeFor(const QString& text, qreal uiScale) {
    if (text.isEmpty()) return 0;
    const QString converted = convertEmoticons(text);
    const QStringView view(converted);
    const int n = converted.size();
    int count = 0;
    int i = 0;
    while (i < n) {
        if (converted.at(i).isSpace()) {
            ++i;
            continue;
        }
        if (const ZaloIconEmoticon* icon = iconEmoticonAt(view, i)) {
            ++count;
            ++i;
        } else {
            int nextPos = 0;
            if (!isEmojiClusterAt(converted, i, &nextPos)) return 0;
            ++count;
            i = nextPos;
        }
        if (count > 3) return 0;
    }
    if (count == 1) return Detail::scaledPx(44, uiScale);
    if (count == 2) return Detail::scaledPx(36, uiScale);
    if (count == 3) return Detail::scaledPx(32, uiScale);
    return 0;
}

QString MessageModel::linkifyPlain(const QString& text) {
    QString out;
    int last = 0;
    for (const LinkSpan& span : findLinks(text)) {
        out += text.mid(last, span.start - last).toHtmlEscaped();
        out += anchorHtml(span.href, text.mid(span.start, span.length));
        last = span.start + span.length;
    }
    out += text.mid(last).toHtmlEscaped();
    return out.replace(QLatin1Char('\n'), QStringLiteral("<br>"));
}

QString MessageModel::linkify(const QString& text, qreal uiScale) {
    QString out;
    int last = 0;
    const int emojiPx = Detail::scaledPx(kNormalEmojiPx, uiScale);
    for (const LinkSpan& span : findLinks(text)) {
        out += emoticonHtml(text.mid(last, span.start - last), emojiPx);
        out += anchorHtml(span.href, text.mid(span.start, span.length));
        last = span.start + span.length;
    }
    out += emoticonHtml(text.mid(last), emojiPx);
    return out;
}

QString MessageModel::linkify(const QString& text, const QVector<MessageMention>& mentions, qreal uiScale) {
    QVector<MessageMention> sorted = mentions;
    std::sort(sorted.begin(), sorted.end(), [](const MessageMention& a, const MessageMention& b) { return a.pos < b.pos; });
    QString out;
    int last = 0;
    for (const MessageMention& m : sorted) {
        if (m.pos < last || m.len <= 0 || m.pos + m.len > text.size()) continue;
        out += linkify(text.mid(last, m.pos - last), uiScale);
        out += QStringLiteral("<a href=\"zalos-mention:%1\">%2</a>")
                   .arg(m.uid.toHtmlEscaped(), text.mid(m.pos, m.len).toHtmlEscaped());
        last = m.pos + m.len;
    }
    out += linkify(text.mid(last), uiScale);
    return out;
}

QString MessageModel::styledHtml(const QString& text, const QVector<MessageMention>& mentions,
                                 const QVariantList& styles, qreal uiScale) {
    struct Range { int start; int end; QString st; };
    QVector<Range> ranges;
    QSet<int> cuts{0, int(text.size())};
    for (const QVariant& v : styles) {
        const QVariantMap m = v.toMap();
        const int start = m.value("start").toInt();
        const int end = qMin(int(text.size()), start + m.value("len").toInt());
        if (start < 0 || end <= start) continue;
        const QString st = m.value("st").toString();
        for (const QStringView token : QStringView(st).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QStringView trimmed = token.trimmed();
            if (!trimmed.isEmpty()) ranges.append({start, end, trimmed.toString()});
        }
        cuts << start << end;
    }
    for (const MessageMention& m : mentions) {
        if (m.pos < 0 || m.len <= 0 || m.pos + m.len > text.size()) continue;
        cuts << m.pos << m.pos + m.len;
    }
    for (int i = 0; i < text.size(); ++i) {
        if (text.at(i) == QLatin1Char('\n')) cuts << i + 1;
    }
    const QVector<LinkSpan> links = findLinks(text);
    for (const LinkSpan& span : links) cuts << span.start << span.start + span.length;
    QList<int> points(cuts.begin(), cuts.end());
    std::sort(points.begin(), points.end());

    auto active = [&ranges](int pos, const QString& prefix) {
        QString hit;
        for (const Range& r : ranges) {
            if (pos >= r.start && pos < r.end && r.st.startsWith(prefix)) hit = r.st;
        }
        return hit;
    };
    auto has = [&ranges](int pos, const QString& st) {
        for (const Range& r : ranges) {
            if (pos >= r.start && pos < r.end && r.st == st) return true;
        }
        return false;
    };

    QString out;
    int listNumber = 0;
    for (int k = 0; k + 1 < points.size(); ++k) {
        const int from = points.at(k);
        const int to = points.at(k + 1);
        if (from >= to) continue;
        const bool lineStart = from == 0 || text.at(from - 1) == QLatin1Char('\n');
        if (lineStart) {
            const QString ind = active(from, QStringLiteral("ind_"));
            if (!ind.isEmpty()) {
                bool ok = false;
                const int n = ind.mid(4).toInt(&ok);
                if (ok && n > 0) {
                    const int level = qBound(1, n >= 10 ? (n + 5) / 10 : n, 5);
                    out += QString(qMin(level * 4, 8), QChar(0x00A0));
                }
            }
            const QString list = active(from, QStringLiteral("lst_"));
            if (list == QLatin1String("lst_2")) out += QString::number(++listNumber) + QStringLiteral(". ");
            else {
                listNumber = 0;
                if (list == QLatin1String("lst_1")) out += QStringLiteral("\u2022 ");
            }
        }
        const QString size = active(from, QStringLiteral("f_"));
        const int emojiPx = Detail::scaledPx(emojiBaseFor(size), uiScale);
        const QString piece = text.mid(from, to - from);
        QString html;
        const MessageMention* mention = nullptr;
        for (const MessageMention& m : mentions) {
            if (from >= m.pos && to <= m.pos + m.len) { mention = &m; break; }
        }
        if (mention) {
            html = QStringLiteral("<a href=\"zalos-mention:%1\">%2</a>")
                       .arg(mention->uid.toHtmlEscaped(), piece.toHtmlEscaped());
        } else {
            const LinkSpan* link = nullptr;
            for (const LinkSpan& span : links) {
                if (from >= span.start && to <= span.start + span.length) { link = &span; break; }
            }
            html = link ? anchorHtml(link->href, piece) : emoticonHtml(piece, emojiPx);
        }
        QString open, close;
        QString css;
        const QString color = active(from, QStringLiteral("c_"));
        if (color.size() == 8) {
            const QStringView hex = QStringView(color).sliced(2, 6);
            const bool validHex = std::all_of(hex.cbegin(), hex.cend(), [](QChar c) {
                const ushort u = c.unicode();
                return (u >= '0' && u <= '9') || (u >= 'a' && u <= 'f') || (u >= 'A' && u <= 'F');
            });
            if (validHex) css += QStringLiteral("color:#%1;").arg(hex);
        }
        if (size == QLatin1String("f_13")) css += QStringLiteral("font-size:%1px;").arg(Detail::scaledPx(12, uiScale));
        else if (size == QLatin1String("f_18")) css += QStringLiteral("font-size:%1px;").arg(Detail::scaledPx(18, uiScale));
        else if (size == QLatin1String("f_20")) css += QStringLiteral("font-size:%1px;").arg(Detail::scaledPx(24, uiScale));
        if (!css.isEmpty()) { open += QStringLiteral("<span style=\"%1\">").arg(css); close.prepend(QStringLiteral("</span>")); }
        for (const char* tag : {"b", "i", "u", "s"}) {
            if (!has(from, QLatin1String(tag))) continue;
            open += QStringLiteral("<%1>").arg(QLatin1String(tag));
            close.prepend(QStringLiteral("</%1>").arg(QLatin1String(tag)));
        }
        out += open + html + close;
    }
    constexpr int kMaxConsecutiveNbsp = 8;
    QString capped;
    capped.reserve(out.size());
    int nbspRun = 0;
    for (const QChar ch : out) {
        if (ch == QChar(0x00A0)) {
            if (++nbspRun > kMaxConsecutiveNbsp) continue;
        } else {
            nbspRun = 0;
        }
        capped.append(ch);
    }
    return capped;
}

}
