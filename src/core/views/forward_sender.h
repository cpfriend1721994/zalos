#pragma once

#include "views/social_views.h"

#include <QObject>
#include <QString>

namespace Zalos::Core::Views {

class ForwardSender : public QObject {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Views::IdSet* sentIds READ sentIds CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Views::IdSet* pendingIds READ pendingIds CONSTANT FINAL)

public:
    explicit ForwardSender(QObject* parent = nullptr);

    IdSet* sentIds() const { return m_sent; }
    IdSet* pendingIds() const { return m_pending; }

    Q_INVOKABLE bool sendTo(const QString& id, const QString& name);

private:
    IdSet* m_sent;
    IdSet* m_pending;
};

}
