#pragma once

#include <QString>
#include <QVariantList>

#include "views/chat_suggest_views.h"

namespace Zalos::Core::Views {

class ChatComposerView : public ChatSuggestView {
    Q_OBJECT

public:
    explicit ChatComposerView(QObject* parent = nullptr);
    Q_INVOKABLE void setMembers(const QVariantList& rows);
    Q_INVOKABLE void setQuickMessages(const QVariantList& rows);
    Q_INVOKABLE void setAttachments(const QVariantList& rows);
    Q_INVOKABLE bool hasDigitRun(const QString& text, int count) const;
    Q_INVOKABLE bool isPrintableToken(const QString& text) const;
    Q_INVOKABLE bool hasWhitespace(const QString& text) const;
    Q_INVOKABLE bool containsText(const QString& text, const QString& needle) const;
    Q_INVOKABLE int indexOfText(const QString& text, const QString& needle, int from) const;
};

}
