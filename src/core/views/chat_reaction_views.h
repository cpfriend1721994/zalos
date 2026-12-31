#pragma once

#include "views/view_list_pool.h"

#include <QList>
#include <QObject>
#include <QQmlListProperty>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace Zalos::Core::Views {

class ReactionGroupView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString emoji READ emoji NOTIFY changed FINAL)
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)

public:
    explicit ReactionGroupView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString emoji() const { return m_emoji; }
    int count() const { return m_count; }

signals:
    void changed();

private:
    QString m_emoji;
    int m_count{0};
};

class ReactionPersonView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString uid READ uid NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(QString avatar READ avatar NOTIFY changed FINAL)
    Q_PROPERTY(QString emojis READ emojis NOTIFY changed FINAL)
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)
    Q_PROPERTY(bool isMe READ isMe NOTIFY changed FINAL)

public:
    explicit ReactionPersonView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString uid() const { return m_uid; }
    QString name() const { return m_name; }
    QString avatar() const { return m_avatar; }
    QString emojis() const { return m_emojis; }
    int count() const { return m_count; }
    bool isMe() const { return m_isMe; }
    Q_INVOKABLE int countOf(const QString& emoji) const;

signals:
    void changed();

private:
    QString m_uid;
    QString m_name;
    QString m_avatar;
    QString m_emojis;
    int m_count{0};
    bool m_isMe{false};
    QVariantMap m_perEmoji;
};

class ReactionDetailView : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool known READ known NOTIFY changed FINAL)
    Q_PROPERTY(int total READ total NOTIFY changed FINAL)
    Q_PROPERTY(QString tab READ tab WRITE setTab NOTIFY changed FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::ReactionGroupView> tabs READ tabs NOTIFY changed FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Views::ReactionPersonView> shownPeople READ shownPeople NOTIFY changed FINAL)
    Q_PROPERTY(qreal othersTextWidth READ othersTextWidth NOTIFY changed FINAL)
    Q_PROPERTY(qreal ownTextWidth READ ownTextWidth NOTIFY changed FINAL)
    Q_PROPERTY(bool pinned READ pinned NOTIFY placed FINAL)
    Q_PROPERTY(qreal anchorCenter READ anchorCenter NOTIFY placed FINAL)
    Q_PROPERTY(qreal anchorTop READ anchorTop NOTIFY placed FINAL)
    Q_PROPERTY(qreal anchorBottom READ anchorBottom NOTIFY placed FINAL)

public:
    explicit ReactionDetailView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    bool known() const { return m_known; }
    int total() const { return m_total; }
    QString tab() const { return m_tab; }
    void setTab(const QString& emoji);
    QQmlListProperty<ReactionGroupView> tabs();
    QQmlListProperty<ReactionPersonView> shownPeople();
    void shrinkPools();
    qreal othersTextWidth() const { return widestText(false); }
    qreal ownTextWidth() const { return widestText(true); }
    bool pinned() const { return m_pinned; }
    qreal anchorCenter() const { return m_anchorCenter; }
    qreal anchorTop() const { return m_anchorTop; }
    qreal anchorBottom() const { return m_anchorBottom; }
    Q_INVOKABLE bool justClosed(const QString& messageId, const QString& closedId, double hiddenAt) const;
    Q_INVOKABLE void placeAt(bool touch, bool pillHovered, qreal center, qreal top, qreal bottom);

signals:
    void changed();
    void placed();

private:
    void rebuildShown();
    qreal widestText(bool own) const;

    bool m_known{false};
    int m_total{0};
    QString m_tab;
    PooledList<ReactionGroupView> m_tabs;
    PooledList<ReactionPersonView> m_people;
    QList<ReactionPersonView*> m_shown;
    qreal m_anchorCenter{0};
    qreal m_anchorTop{0};
    qreal m_anchorBottom{0};
    bool m_pinned{false};
};

}
