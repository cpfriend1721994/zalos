#include "views/chat_suggest_views.h"
#include "models/text_fold.h"

namespace Zalos::Core::Views {

ChatSuggestView::ChatSuggestView(QObject* parent) : QObject(parent) {}

int ChatSuggestView::mentionStart(const QString& before) const {
    const qsizetype at = before.lastIndexOf(QLatin1Char('@'));
    if (at < 0) return -1;
    if (at > 0 && !before.at(at - 1).isSpace()) return -1;
    const QString query = before.mid(at + 1);
    if (query.size() > 30) return -1;
    for (const QChar c : query) {
        if (c.isSpace() || c == QLatin1Char('@')) return -1;
    }
    return int(at);
}

QString ChatSuggestView::mentionQuery(const QString& before) const {
    const int at = mentionStart(before);
    return at < 0 ? QString() : before.mid(at + 1);
}

bool ChatSuggestView::quickMatch(const QString& before) const {
    if (before.isEmpty() || before.at(0) != QLatin1Char('/')) return false;
    const QString query = before.mid(1);
    if (query.size() > 30) return false;
    for (const QChar c : query) {
        if (c.isSpace()) return false;
    }
    return true;
}

QString ChatSuggestView::quickQuery(const QString& before) const {
    return quickMatch(before) ? before.mid(1) : QString();
}

bool ChatSuggestView::gifMatch(const QString& before) const {
    static const QLatin1String kCommand("@gif");
    if (before.size() < kCommand.size()) return false;
    if (QStringView(before).left(kCommand.size()).compare(kCommand, Qt::CaseInsensitive) != 0) return false;
    if (before.size() == kCommand.size()) return true;
    return before.at(kCommand.size()).isSpace() && !before.contains(QLatin1Char('\n'));
}

QString ChatSuggestView::gifQuery(const QString& before) const {
    if (!gifMatch(before)) return {};
    return Models::leftWhole(before.mid(4).simplified(), 100);
}

}
