#pragma once

#include "models/selection_set.h"
#include "network/zalo_client.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>

namespace Zalos::Core::Views {

class MessageSelection : public QObject {
    Q_OBJECT
    Q_PROPERTY(int limit READ limit CONSTANT FINAL)
    Q_PROPERTY(bool selectionMode READ selectionMode NOTIFY changed FINAL)
    Q_PROPERTY(QStringList selectedIds READ selectedIds NOTIFY changed FINAL)
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)
    Q_PROPERTY(bool offersRecall READ offersRecall NOTIFY changed FINAL)
    Q_PROPERTY(bool canRecall READ canRecall NOTIFY changed FINAL)

public:
    explicit MessageSelection(QObject* parent = nullptr);

    int limit() const { return kLimit; }
    bool selectionMode() const { return m_selectionMode; }
    QStringList selectedIds() const { return m_set.ids(); }
    int count() const { return m_set.count(); }
    bool offersRecall() const;
    bool canRecall() const;
    QString anchorId() const { return m_anchorId; }

    Q_INVOKABLE void enter(const QString& msgId);
    Q_INVOKABLE void exit();
    Q_INVOKABLE void toggle(const QString& msgId);
    Q_INVOKABLE void selectRangeTo(const QString& msgId);
    Q_INVOKABLE bool contains(const QString& msgId) const;
    Q_INVOKABLE bool canPick(const QString& msgId) const;

signals:
    void changed();

private:
    static constexpr int kLimit = 100;

    void add(const QStringList& ids);

    QPointer<Network::ZaloClient> m_client;
    Models::SelectionSet m_set;
    QString m_anchorId;
    bool m_selectionMode{false};
};

}
