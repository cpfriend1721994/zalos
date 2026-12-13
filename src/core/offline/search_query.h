#pragma once

#include <QDate>
#include <QString>
#include <QStringList>

namespace Zalos::Core::Offline {

struct SearchQuery {
    QString text;
    QString sender;
    QString conversation;
    QString kind;
    QDate after;
    QDate before;

    bool hasFilters() const {
        return !sender.isEmpty() || !conversation.isEmpty() || !kind.isEmpty() || after.isValid() || before.isValid();
    }
};

inline bool isSearchKind(const QString& value) {
    static const QStringList kinds{QStringLiteral("link"), QStringLiteral("image"), QStringLiteral("video"),
                                   QStringLiteral("file"), QStringLiteral("voice")};
    return kinds.contains(value);
}

inline bool applySearchOperator(SearchQuery& out, const QString& keyword, const QString& value) {
    if (keyword == QLatin1String("from")) {
        out.sender = value;
        return true;
    }
    if (keyword == QLatin1String("in")) {
        out.conversation = value;
        return true;
    }
    if (keyword == QLatin1String("has")) {
        const QString kind = value.toLower();
        if (!isSearchKind(kind)) return false;
        out.kind = kind;
        return true;
    }
    if (keyword == QLatin1String("after") || keyword == QLatin1String("before")) {
        const QDate date = QDate::fromString(value, Qt::ISODate);
        if (!date.isValid()) return false;
        (keyword == QLatin1String("after") ? out.after : out.before) = date;
        return true;
    }
    return false;
}

inline SearchQuery parseSearchQuery(const QString& input) {
    SearchQuery out;
    QStringList freeWords;
    const int n = input.size();
    int i = 0;
    while (i < n) {
        while (i < n && input.at(i).isSpace()) ++i;
        if (i >= n) break;
        int colon = i;
        while (colon < n && input.at(colon).isLetter()) ++colon;
        bool consumed = false;
        if (colon > i && colon + 1 < n && input.at(colon) == QLatin1Char(':') && !input.at(colon + 1).isSpace()) {
            const QString keyword = input.mid(i, colon - i).toLower();
            int valueEnd = colon + 1;
            QString value;
            if (input.at(colon + 1) == QLatin1Char('"')) {
                int close = input.indexOf(QLatin1Char('"'), colon + 2);
                if (close < 0) close = n;
                value = input.mid(colon + 2, close - colon - 2).trimmed();
                valueEnd = qMin(close + 1, n);
            } else {
                while (valueEnd < n && !input.at(valueEnd).isSpace()) ++valueEnd;
                value = input.mid(colon + 1, valueEnd - colon - 1);
            }
            if (!value.isEmpty() && applySearchOperator(out, keyword, value)) {
                i = valueEnd;
                consumed = true;
            }
        }
        if (consumed) continue;
        int end = i;
        while (end < n && !input.at(end).isSpace()) ++end;
        freeWords << input.mid(i, end - i);
        i = end;
    }
    out.text = freeWords.join(QLatin1Char(' '));
    return out;
}

}
