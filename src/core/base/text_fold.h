#pragma once

#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QStringView>
#include <QTextBoundaryFinder>
#include <QVector>

namespace Zalos::Core {

inline QString flattenLineBreaks(const QString& text) {
    static const QRegularExpression lineBreaks(QStringLiteral("[\\r\\n\\x{2028}\\x{2029}]+"));
    bool hasBreak = false;
    for (const QChar c : text) {
        if (c == u'\n' || c == u'\r' || c == u'\u2028' || c == u'\u2029') {
            hasBreak = true;
            break;
        }
    }
    if (!hasBreak) return text;
    QString out = text;
    out.replace(lineBreaks, QStringLiteral(" "));
    return out;
}

inline QString keepDigits(const QString& raw) {
    QString out;
    out.reserve(raw.size());
    for (const QChar ch : raw) {
        if (ch.isDigit()) out.append(ch);
    }
    return out;
}

inline QString leftWhole(const QString& text, qsizetype maxChars) {
    if (maxChars <= 0) return {};
    if (text.size() <= maxChars) return text;
    qsizetype cut = maxChars;
    if (text.at(cut - 1).isHighSurrogate() && text.at(cut).isLowSurrogate()) --cut;
    return text.first(cut);
}

inline QString firstGrapheme(const QString& text) {
    if (text.size() < 2) return text;
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
    return text.first(finder.toNextBoundary());
}

inline QString foldForSearch(const QString& text) {
    const QString decomposed = text.normalized(QString::NormalizationForm_D);
    QString out;
    out.reserve(decomposed.size());
    for (const QChar c : decomposed) {
        if (c.category() == QChar::Mark_NonSpacing) continue;
        if (c == QChar(0x0111) || c == QChar(0x0110)) out.append(QLatin1Char('d'));
        else out.append(c.toLower());
    }
    return out;
}

inline QStringList foldTerms(const QString& query) {
    return foldForSearch(query).simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
}

inline bool containsAllTerms(QStringView foldedHaystack, const QStringList& terms) {
    if (terms.isEmpty()) return false;
    for (const QString& t : terms) {
        if (!foldedHaystack.contains(QStringView(t))) return false;
    }
    return true;
}

inline bool containsAllTerms(const QString& foldedHaystack, const QStringList& terms) {
    return containsAllTerms(QStringView(foldedHaystack), terms);
}

}
