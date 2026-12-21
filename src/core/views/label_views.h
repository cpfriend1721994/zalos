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
    Q_PROPERTY(QColor dotLighter READ dotLighter NOTIFY changed FINAL)
    Q_PROPERTY(QColor dotOnDark READ dotOnDark NOTIFY changed FINAL)
    Q_PROPERTY(QColor dotOnRail READ dotOnRail NOTIFY changed FINAL)
    Q_PROPERTY(QColor dotFillStrong READ dotFillStrong NOTIFY changed FINAL)
    Q_PROPERTY(QColor dotFillSoft READ dotFillSoft NOTIFY changed FINAL)
    Q_PROPERTY(QColor dotFillClear READ dotFillClear NOTIFY changed FINAL)
    Q_PROPERTY(bool lightDot READ lightDot NOTIFY changed FINAL)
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
    QColor dotLighter() const { return m_dotLighter; }
    QColor dotOnDark() const { return m_dotOnDark; }
    QColor dotOnRail() const { return m_dotOnRail; }
    QColor dotFillStrong() const { return m_dotFillStrong; }
    QColor dotFillSoft() const { return m_dotFillSoft; }
    QColor dotFillClear() const { return m_dotFillClear; }
    bool lightDot() const { return m_lightDot; }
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
    QColor m_dotLighter;
    QColor m_dotOnDark;
    QColor m_dotOnRail;
    QColor m_dotFillStrong;
    QColor m_dotFillSoft;
    QColor m_dotFillClear;
    bool m_lightDot{false};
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
    Q_PROPERTY(bool pinned READ pinned NOTIFY changed FINAL)
    Q_PROPERTY(bool muted READ muted NOTIFY changed FINAL)
    Q_PROPERTY(bool unread READ unread NOTIFY changed FINAL)
    Q_PROPERTY(int labelId READ labelId NOTIFY changed FINAL)

public:
    explicit ConversationMenuState(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    bool pinned() const { return m_pinned; }
    bool muted() const { return m_muted; }
    bool unread() const { return m_unread; }
    int labelId() const { return m_labelId; }

signals:
    void changed();

private:
    bool m_pinned{false};
    bool m_muted{false};
    bool m_unread{false};
    int m_labelId{0};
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
