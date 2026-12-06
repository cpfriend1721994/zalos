#include "views/chat_composer_views.h"

namespace Zalos::Core::Views {

ChatComposerView::ChatComposerView(QObject* parent) : ChatSuggestView(parent) {}

void ChatComposerView::setMembers(const QVariantList& rows) {
    applyMembers(rows);
}

void ChatComposerView::setQuickMessages(const QVariantList& rows) {
    applyQuickMessages(rows);
}

void ChatComposerView::setAttachments(const QVariantList& rows) {
    applyAttachments(rows);
}

bool ChatComposerView::hasDigitRun(const QString& text, int count) const {
    int run = 0;
    for (const QChar c : text) {
        run = (c >= QLatin1Char('0') && c <= QLatin1Char('9')) ? run + 1 : 0;
        if (run >= count) return true;
    }
    return count <= 0;
}

bool ChatComposerView::isPrintableToken(const QString& text) const {
    if (text.isEmpty()) return false;
    for (const QChar c : text) {
        if (c.unicode() < 0x21 || c.unicode() > 0x7e) return false;
    }
    return true;
}

bool ChatComposerView::hasWhitespace(const QString& text) const {
    for (const QChar c : text) {
        if (c.isSpace() || c.unicode() == 0xFEFF) return true;
    }
    return false;
}

bool ChatComposerView::containsText(const QString& text, const QString& needle) const {
    return text.contains(needle);
}

int ChatComposerView::indexOfText(const QString& text, const QString& needle, int from) const {
    return int(text.indexOf(needle, qBound(0, from, int(text.size()))));
}

}
