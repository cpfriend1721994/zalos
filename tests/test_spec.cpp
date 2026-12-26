#include <QTest>
#include <algorithm>
#include <iterator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QTextBoundaryFinder>

#include "models/message_splitter.h"

using namespace Zalos::Core;
using namespace Zalos::Core::Models;

namespace {

struct SplitCase {
    QString text;
    QJsonArray mentions;
    QJsonArray styles;
    int maxBytes = MessageSplitter::kMaxWireBytes;
};

quint32 baseSeed() {
    bool ok = false;
    const quint32 seed = qEnvironmentVariable("ZALOS_SPEC_SEED").toUInt(&ok, 0);
    return ok ? seed : 0x5bec0001u;
}

QString pick(QRandomGenerator& rng, const QStringList& items) {
    return items.at(int(rng.bounded(quint32(items.size()))));
}

int referenceWireBytes(const QString& text, const QJsonArray& styles) {
    const qsizetype styleBytes = styles.isEmpty() ? 0 : QJsonDocument(styles).toJson(QJsonDocument::Compact).size();
    return int(text.toUtf8().size() + styleBytes);
}

SplitCase randomSplitCase(QRandomGenerator& rng) {
    static const QStringList words{
        QStringLiteral("chào"), QStringLiteral("tiếng"), QStringLiteral("Việt"), QStringLiteral("được"),
        QStringLiteral("nhắn"), QStringLiteral("tin"), QStringLiteral("hello"), QStringLiteral("x"),
        QStringLiteral("abcdefghijklmnopqrstuvwxyz"), QStringLiteral("ngươ\u0300i"), QStringLiteral("tie\u0302\u0301ng"),
        QStringLiteral("😀"), QStringLiteral("👍🏽"), QStringLiteral("👨‍👩‍👧"), QStringLiteral("🇻🇳"),
        QStringLiteral("❤️"), QStringLiteral("1️⃣"), QStringLiteral("中文"), QStringLiteral("https://example.test/a?b=1"),
        QStringLiteral("2026"), QStringLiteral("..."), QStringLiteral("(ok)"), QStringLiteral("!?"),
    };
    static const QStringList gaps{
        QStringLiteral(" "), QStringLiteral(" "), QStringLiteral(" "), QStringLiteral("  "), QStringLiteral(", "),
        QStringLiteral(". "), QStringLiteral("\n"), QStringLiteral("\n\n"), QStringLiteral("\t"), QStringLiteral("\u00a0"),
        QString(),
    };
    static const QStringList names{
        QStringLiteral("@Fixture An"), QStringLiteral("@Fixture Nhóm Một"), QStringLiteral("@Fixture 😀"),
        QStringLiteral("@All"),
    };
    static const QStringList styleKinds{
        QStringLiteral("b"), QStringLiteral("i"), QStringLiteral("u"), QStringLiteral("s"),
        QStringLiteral("c_db342e"), QStringLiteral("f_18"), QStringLiteral("b,i,c_db342e"), QStringLiteral("lst_1"),
    };

    SplitCase c;
    const quint32 mode = rng.bounded(10u);
    const int tokens = mode == 0 ? int(rng.bounded(4u)) : int(rng.bounded(20u, 900u));
    const bool longLines = mode == 1;
    int mentionId = 0;
    if (rng.bounded(4u) == 0) c.text = QString(int(rng.bounded(1u, 6u)), QLatin1Char(' '));
    for (int i = 0; i < tokens; ++i) {
        if (rng.bounded(25u) == 0) {
            const QString name = pick(rng, names);
            c.mentions.append(QJsonObject{{"uid", QStringLiteral("u-fixture-%1").arg(mentionId++)},
                                          {"pos", int(c.text.size())},
                                          {"len", int(name.size())},
                                          {"type", 0}});
            c.text += name;
        } else if (rng.bounded(40u) == 0) {
            c.text += QString(int(rng.bounded(1u, 400u)), QLatin1Char('a' + char(rng.bounded(26u))));
        } else {
            c.text += pick(rng, words);
        }
        QString gap = pick(rng, gaps);
        if (longLines) gap.remove(QLatin1Char('\n'));
        if (gap.isEmpty() && !c.text.isEmpty() && c.text.back().isLetterOrNumber()) gap = QStringLiteral(" ");
        c.text += gap;
    }

    static const int budgets[]{180, 240, 400, 700, 1200, MessageSplitter::kMaxWireBytes};
    c.maxBytes = budgets[rng.bounded(quint32(std::size(budgets)))];

    const int n = int(c.text.size());
    const int styleCount = n == 0 ? 0 : int(rng.bounded(5u));
    for (int i = 0; i < styleCount; ++i) {
        const int start = int(rng.bounded(quint32(n)));
        const int len = int(rng.bounded(1u, quint32(n - start + 1)));
        c.styles.append(QJsonObject{{"start", start}, {"len", len}, {"st", pick(rng, styleKinds)}});
    }
    while (!c.styles.isEmpty() && referenceWireBytes({}, c.styles) > c.maxBytes / 2) c.styles.removeLast();
    return c;
}

QString styleKey(QJsonObject style) {
    style.remove(QStringLiteral("start"));
    style.remove(QStringLiteral("len"));
    return QString::fromUtf8(QJsonDocument(style).toJson(QJsonDocument::Compact));
}

QVector<QStringList> styleRaster(int length, const QJsonArray& styles) {
    QVector<QStringList> raster(length);
    for (const QJsonValue& v : styles) {
        const QJsonObject o = v.toObject();
        const int start = o.value(QStringLiteral("start")).toInt();
        const int end = start + o.value(QStringLiteral("len")).toInt();
        const QString key = styleKey(o);
        for (int i = qMax(0, start); i < qMin(end, length); ++i) raster[i] << key;
    }
    for (QStringList& keys : raster) keys.sort();
    return raster;
}

bool graphemeBoundary(QTextBoundaryFinder& finder, const QString& text, int pos) {
    if (pos <= 0 || pos >= text.size()) return true;
    finder.setPosition(pos);
    return finder.isAtBoundary();
}

QString checkSplit(const SplitCase& c, const QVector<MessagePiece>& pieces) {
    const QString& text = c.text;
    const bool hasContent = std::any_of(text.cbegin(), text.cend(), [](QChar ch) { return !ch.isSpace(); });

    if (referenceWireBytes(text, c.styles) <= c.maxBytes) {
        if (text.isEmpty()) return pieces.isEmpty() ? QString() : QStringLiteral("empty text produced pieces");
        if (pieces.size() != 1) return QStringLiteral("text that fits produced %1 pieces").arg(pieces.size());
        const MessagePiece& p = pieces.first();
        if (p.text != text || p.mentions != c.mentions || p.styles != c.styles)
            return QStringLiteral("text that fits was changed");
        return {};
    }
    if (!hasContent) return pieces.isEmpty() ? QString() : QStringLiteral("whitespace-only text produced pieces");
    if (pieces.isEmpty()) return QStringLiteral("non-empty text produced no pieces");

    const QVector<QStringList> raster = styleRaster(int(text.size()), c.styles);
    QTextBoundaryFinder graphemes(QTextBoundaryFinder::Grapheme, text);
    QHash<QString, int> mentionHits;
    int cursor = 0;
    for (int k = 0; k < pieces.size(); ++k) {
        const MessagePiece& p = pieces.at(k);
        const int len = int(p.text.size());
        if (len == 0) return QStringLiteral("piece %1 is empty").arg(k);
        if (p.text.front().isSpace() || p.text.back().isSpace())
            return QStringLiteral("piece %1 has surrounding whitespace").arg(k);

        while (cursor < text.size() && text.at(cursor).isSpace()) ++cursor;
        const int offset = cursor;
        if (QStringView(text).mid(offset, len) != p.text)
            return QStringLiteral("piece %1 is not the next run of text at %2").arg(k).arg(offset);
        cursor = offset + len;

        if (!graphemeBoundary(graphemes, text, offset) || !graphemeBoundary(graphemes, text, cursor))
            return QStringLiteral("piece %1 splits a character at %2..%3").arg(k).arg(offset).arg(cursor);

        const int wire = referenceWireBytes(p.text, p.styles);
        if (wire > c.maxBytes) return QStringLiteral("piece %1 is %2 bytes > %3").arg(k).arg(wire).arg(c.maxBytes);

        for (const QJsonValue& v : p.styles) {
            const QJsonObject o = v.toObject();
            const int s = o.value(QStringLiteral("start")).toInt();
            const int l = o.value(QStringLiteral("len")).toInt();
            if (s < 0 || l <= 0 || s + l > len)
                return QStringLiteral("piece %1 has style %2+%3 outside its text").arg(k).arg(s).arg(l);
        }
        const QVector<QStringList> pieceRaster = styleRaster(len, p.styles);
        for (int j = 0; j < len; ++j) {
            if (pieceRaster.at(j) != raster.at(offset + j))
                return QStringLiteral("piece %1 styles differ at char %2 (text %3): [%4] vs [%5]")
                    .arg(k).arg(j).arg(offset + j)
                    .arg(pieceRaster.at(j).join(QLatin1Char(' ')), raster.at(offset + j).join(QLatin1Char(' ')));
        }

        for (const QJsonValue& v : p.mentions) {
            const QJsonObject m = v.toObject();
            const QString uid = m.value(QStringLiteral("uid")).toString();
            const int pos = m.value(QStringLiteral("pos")).toInt();
            const int mlen = m.value(QStringLiteral("len")).toInt();
            const auto original = std::find_if(c.mentions.cbegin(), c.mentions.cend(), [&](const QJsonValue& o) {
                return o.toObject().value(QStringLiteral("uid")).toString() == uid;
            });
            if (original == c.mentions.cend()) return QStringLiteral("piece %1 invents mention %2").arg(k).arg(uid);
            QJsonObject expected = original->toObject();
            expected.insert(QStringLiteral("pos"), expected.value(QStringLiteral("pos")).toInt() - offset);
            if (m != expected || pos < 0 || pos + mlen > len)
                return QStringLiteral("piece %1 moves mention %2 wrongly").arg(k).arg(uid);
            ++mentionHits[uid];
        }
    }
    for (int i = cursor; i < text.size(); ++i) {
        if (!text.at(i).isSpace()) return QStringLiteral("text after %1 was dropped").arg(cursor);
    }
    for (const QJsonValue& v : c.mentions) {
        const QString uid = v.toObject().value(QStringLiteral("uid")).toString();
        if (mentionHits.value(uid) != 1)
            return QStringLiteral("mention %1 kept %2 times").arg(uid).arg(mentionHits.value(uid));
    }
    return {};
}

}

class SpecTest : public QObject {
    Q_OBJECT

private slots:
    void messageSplitterMatchesReferenceSpec() {
        const quint32 seed = baseSeed();
        int multiPiece = 0;
        for (int i = 0; i < 1500; ++i) {
            QRandomGenerator rng(seed + quint32(i));
            const SplitCase c = randomSplitCase(rng);
            const QVector<MessagePiece> pieces = MessageSplitter::split(c.text, c.mentions, c.styles, c.maxBytes);
            if (pieces.size() > 1) ++multiPiece;
            const QString failure = checkSplit(c, pieces);
            QVERIFY2(failure.isEmpty(), qPrintable(QStringLiteral("seed 0x%1 (ZALOS_SPEC_SEED=0x%2 iteration %3), budget %4: %5")
                                                       .arg(seed + quint32(i), 0, 16)
                                                       .arg(seed, 0, 16)
                                                       .arg(i)
                                                       .arg(c.maxBytes)
                                                       .arg(failure)));
        }
        QVERIFY2(multiPiece > 500, qPrintable(QStringLiteral("only %1 cases were split").arg(multiPiece)));
    }

    void messageSplitterSpecRejectsBrokenSplits() {
        SplitCase c;
        c.text = QStringLiteral("@Fixture An chào 😀 bạn");
        c.mentions = QJsonArray{QJsonObject{{"uid", "u-fixture-0"}, {"pos", 0}, {"len", 11}}};
        c.styles = QJsonArray{QJsonObject{{"start", 12}, {"len", 4}, {"st", "b"}}};
        c.maxBytes = 50;
        const QVector<MessagePiece> good = MessageSplitter::split(c.text, c.mentions, c.styles, c.maxBytes);
        QVERIFY(good.size() > 1);
        QVERIFY2(checkSplit(c, good).isEmpty(), qPrintable(checkSplit(c, good)));

        QVector<MessagePiece> dropped = good;
        dropped.removeLast();
        QVERIFY(!checkSplit(c, dropped).isEmpty());

        QVector<MessagePiece> restyled = good;
        for (MessagePiece& p : restyled) p.styles = {};
        QVERIFY(!checkSplit(c, restyled).isEmpty());

        QVector<MessagePiece> unmentioned = good;
        for (MessagePiece& p : unmentioned) p.mentions = {};
        QVERIFY(!checkSplit(c, unmentioned).isEmpty());

        const int emoji = int(c.text.indexOf(QStringLiteral("😀")));
        const QVector<MessagePiece> halved{
            {c.text.left(emoji + 1), c.mentions, {}},
            {c.text.mid(emoji + 1), {}, {}},
        };
        QVERIFY(!checkSplit(c, halved).isEmpty());
    }
};

QTEST_GUILESS_MAIN(SpecTest)
#include "test_spec.moc"
