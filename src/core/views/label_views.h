#pragma once

#include "views/view_list_pool.h"

#include <QColor>
#include <QList>
#include <QObject>
#include <QQmlListProperty>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

namespace Zalos::Core::Network {
class LabelManager;
}

namespace Zalos::Core::Views {

class LabelView : public QObject {
    Q_OBJECT
    Q_PROPERTY(int id READ id NOTIFY changed FINAL)
    Q_PROPERTY(QString text READ text NOTIFY changed FINAL)
    Q_PROPERTY(QString color READ color NOTIFY changed FINAL)
    Q_PROPERTY(bool hasColor READ hasColor NOTIFY changed FINAL)
    Q_PROPERTY(QColor dotColor READ dotColor NOTIFY changed FINAL)
    Q_PROPERTY(QString emoji READ emoji NOTIFY changed FINAL)
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)
    Q_PROPERTY(QString initials READ initials NOTIFY changed FINAL)

public:
    explicit LabelView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    int id() const { return m_id; }
    QString text() const { return m_text; }
    QString color() const { return m_color; }
    bool hasColor() const { return !m_color.isEmpty(); }
    QColor dotColor() const { return m_dotColor; }
    QString emoji() const { return m_emoji; }
    int count() const { return m_count; }
    QString initials() const { return m_initials; }

signals:
    void changed();

private:
    int m_id{0};
    QString m_text;
    QString m_color;
    QColor m_dotColor;
    QString m_emoji;
    int m_count{0};
    QString m_initials;
};

class LabelRowsView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::LabelView> rows READ rows NOTIFY changed FINAL)
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)
    Q_PROPERTY(int revision READ revision NOTIFY changed FINAL)

public:
    explicit LabelRowsView(Zalos::Core::Network::LabelManager* source, QObject* parent = nullptr);
    QQmlListProperty<LabelView> rows();
    int count() const { return static_cast<int>(m_rows.size()); }
    int revision() const { return m_revision; }
    const QList<LabelView*>& views() const { return m_rows.active; }
    Q_INVOKABLE Zalos::Core::Views::LabelView* labelById(int id) const;
    void refresh();

signals:
    void changed();

private:
    Zalos::Core::Network::LabelManager* m_source{nullptr};
    PooledList<LabelView> m_rows;
    int m_revision{0};
};

class ConversationMenuState : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString convId READ convId NOTIFY changed FINAL)
    Q_PROPERTY(bool pinned READ pinned NOTIFY changed FINAL)
    Q_PROPERTY(bool muted READ muted NOTIFY changed FINAL)
    Q_PROPERTY(bool unread READ unread NOTIFY changed FINAL)
    Q_PROPERTY(bool marked READ marked NOTIFY changed FINAL)
    Q_PROPERTY(bool revealed READ revealed NOTIFY changed FINAL)
    Q_PROPERTY(bool selectable READ selectable NOTIFY changed FINAL)
    Q_PROPERTY(int labelId READ labelId NOTIFY changed FINAL)

public:
    struct Snapshot {
        QString convId;
        bool pinned{false};
        bool muted{false};
        bool unread{false};
        bool marked{false};
        bool revealed{false};
        bool selectable{false};
        int labelId{0};
    };

    explicit ConversationMenuState(QObject* parent = nullptr);
    void apply(const Snapshot& snapshot);
    QString convId() const { return m_state.convId; }
    bool pinned() const { return m_state.pinned; }
    bool muted() const { return m_state.muted; }
    bool unread() const { return m_state.unread; }
    bool marked() const { return m_state.marked; }
    bool revealed() const { return m_state.revealed; }
    bool selectable() const { return m_state.selectable; }
    int labelId() const { return m_state.labelId; }

signals:
    void changed();

private:
    Snapshot m_state;
};

class ConversationBulkState : public QObject {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)
    Q_PROPERTY(bool allPinned READ allPinned NOTIFY changed FINAL)
    Q_PROPERTY(bool anyUnread READ anyUnread NOTIFY changed FINAL)
    Q_PROPERTY(bool allMuted READ allMuted NOTIFY changed FINAL)
    Q_PROPERTY(bool allArchived READ allArchived NOTIFY changed FINAL)
    Q_PROPERTY(int commonLabelId READ commonLabelId NOTIFY changed FINAL)
    Q_PROPERTY(QStringList ids READ ids NOTIFY changed FINAL)

public:
    struct Snapshot {
        QStringList ids;
        int count{0};
        bool allPinned{false};
        bool anyUnread{false};
        bool allMuted{false};
        bool allArchived{false};
        int commonLabelId{0};
    };

    explicit ConversationBulkState(QObject* parent = nullptr);
    void apply(const Snapshot& snapshot);
    int count() const { return m_state.count; }
    bool allPinned() const { return m_state.allPinned; }
    bool anyUnread() const { return m_state.anyUnread; }
    bool allMuted() const { return m_state.allMuted; }
    bool allArchived() const { return m_state.allArchived; }
    int commonLabelId() const { return m_state.commonLabelId; }
    QStringList ids() const { return m_state.ids; }

signals:
    void changed();

private:
    Snapshot m_state;
};

class ShortcutKeysView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList sequences READ sequences NOTIFY changed FINAL)
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)
    Q_PROPERTY(QString primary READ primary NOTIFY changed FINAL)

public:
    explicit ShortcutKeysView(QObject* parent = nullptr);
    void apply(const QStringList& keys);
    QVariantList sequences() const { return m_sequences; }
    int count() const { return static_cast<int>(m_sequences.size()); }
    QString primary() const { return m_primary; }

signals:
    void changed();

private:
    QVariantList m_sequences;
    QString m_primary;
};

}
