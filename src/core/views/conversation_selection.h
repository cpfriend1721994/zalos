#pragma once

#include "models/selection_set.h"
#include "network/zalo_client.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>

namespace Zalos::Core::Views {

class ConversationSelection : public QObject {
    Q_OBJECT
    Q_PROPERTY(int limit READ limit CONSTANT FINAL)
    Q_PROPERTY(bool selectionMode READ selectionMode NOTIFY changed FINAL)
    Q_PROPERTY(Zalos::Core::Models::SelectionSet* selectionSet READ selectionSet CONSTANT FINAL)
    Q_PROPERTY(QStringList selectedIds READ selectedIds NOTIFY changed FINAL)
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)
    Q_PROPERTY(QString anchorId READ anchorId NOTIFY anchorIdChanged FINAL)
    Q_PROPERTY(QString cursorId READ cursorId NOTIFY cursorIdChanged FINAL)

public:
    explicit ConversationSelection(QObject* parent = nullptr);

    int limit() const { return kLimit; }
    bool selectionMode() const { return m_selectionMode; }
    Models::SelectionSet* selectionSet() const { return m_set; }
    QStringList selectedIds() const { return m_set->ids(); }
    int count() const { return m_set->count(); }
    QString anchorId() const { return m_anchorId; }
    QString cursorId() const { return m_cursorId; }

    Q_INVOKABLE void enter(const QString& convId);
    Q_INVOKABLE void exit();
    Q_INVOKABLE void toggle(const QString& convId);
    Q_INVOKABLE void selectRangeTo(const QString& convId);
    Q_INVOKABLE void extendBy(int delta, int rowCount);
    Q_INVOKABLE bool contains(const QString& convId) const;
    Q_INVOKABLE void prune();

signals:
    void changed();
    void anchorIdChanged();
    void cursorIdChanged();

private:
    static constexpr int kLimit = 5;

    void schedulePrune();
    void handleSession();
    void setSelectionMode(bool on);
    void setAnchor(const QString& convId);
    void setCursor(const QString& convId);
    void notifyLimit();
    QString L(const QString& vi, const QString& en) const;

    QPointer<Network::ZaloClient> m_client;
    Models::SelectionSet* m_set;
    QTimer* m_pruneTimer;
    QString m_anchorId;
    QString m_cursorId;
    bool m_selectionMode{false};
};

}
