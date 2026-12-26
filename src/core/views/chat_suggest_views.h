#pragma once

#include <QObject>
#include <QString>

namespace Zalos::Core::Views {

class ChatSuggestView : public QObject {
    Q_OBJECT

public:
    explicit ChatSuggestView(QObject* parent = nullptr);
    int mentionStart(const QString& before) const;
    QString mentionQuery(const QString& before) const;
    bool quickMatch(const QString& before) const;
    QString quickQuery(const QString& before) const;
    bool gifMatch(const QString& before) const;
    QString gifQuery(const QString& before) const;

signals:
    void changed();
};

}
