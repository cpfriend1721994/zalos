#pragma once

#include <QObject>
#include <QString>

namespace Zalos::Core::Views {

class ChatSuggestView : public QObject {
    Q_OBJECT

public:
    explicit ChatSuggestView(QObject* parent = nullptr);
    Q_INVOKABLE int mentionStart(const QString& before) const;
    Q_INVOKABLE QString mentionQuery(const QString& before) const;
    Q_INVOKABLE bool quickMatch(const QString& before) const;
    Q_INVOKABLE QString quickQuery(const QString& before) const;
    Q_INVOKABLE bool gifMatch(const QString& before) const;
    Q_INVOKABLE QString gifQuery(const QString& before) const;

signals:
    void changed();
};

}
