#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QVariantList>

#include "views/chat_composer_views.h"

namespace Zalos::Core::Network { class ZaloClient; }

namespace Zalos::Core::Views {

class ChatSuggestController : public QObject {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Views::ChatComposerView* source READ source WRITE setSource NOTIFY sourceChanged FINAL)
    Q_PROPERTY(bool isGroup READ isGroup WRITE setIsGroup NOTIFY isGroupChanged FINAL)
    Q_PROPERTY(QString allHint READ allHint WRITE setAllHint NOTIFY allHintChanged FINAL)
    Q_PROPERTY(QString mode READ mode NOTIFY modeChanged FINAL)
    Q_PROPERTY(QVariantList items READ items NOTIFY itemsChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY itemsChanged FINAL)
    Q_PROPERTY(int index READ index WRITE setIndex NOTIFY indexChanged FINAL)

public:
    explicit ChatSuggestController(QObject* parent = nullptr);

    ChatComposerView* source() const { return m_source.data(); }
    void setSource(ChatComposerView* source);
    bool isGroup() const { return m_isGroup; }
    void setIsGroup(bool isGroup);
    QString allHint() const { return m_allHint; }
    void setAllHint(const QString& allHint);
    QString mode() const { return m_mode; }
    QVariantList items() const { return m_items; }
    int count() const { return int(m_items.size()); }
    int index() const { return m_index; }
    void setIndex(int index);

    Q_INVOKABLE void update(const QString& composed, int cursor);
    Q_INVOKABLE void accept(int at, const QString& composed, int cursor);
    Q_INVOKABLE void close();
    Q_INVOKABLE void invalidate();

signals:
    void sourceChanged();
    void isGroupChanged();
    void allHintChanged();
    void modeChanged();
    void itemsChanged();
    void indexChanged();

private:
    Network::ZaloClient* client() const;
    void bindGifResults();
    void applyGifResults();
    void setMode(const QString& mode);
    void setItems(const QVariantList& items);

    QPointer<ChatComposerView> m_source;
    QMetaObject::Connection m_gifResults;
    QTimer m_gifTimer;
    QString m_gifQuery;
    QString m_allHint;
    QString m_mode;
    QVariantList m_items;
    QString m_lastText;
    int m_lastCursor{-1};
    int m_start{-1};
    int m_index{0};
    bool m_isGroup{false};
};

}
