#pragma once

#include "models/selection_set.h"

#include <QObject>
#include <QString>

namespace Zalos::Core::Views {

class ForwardSender : public QObject {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Models::SelectionSet* sentIds READ sentIds CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Models::SelectionSet* pendingIds READ pendingIds CONSTANT FINAL)

public:
    explicit ForwardSender(QObject* parent = nullptr);

    Models::SelectionSet* sentIds() const { return m_sent; }
    Models::SelectionSet* pendingIds() const { return m_pending; }

    Q_INVOKABLE bool sendTo(const QString& id, const QString& name);

private:
    Models::SelectionSet* m_sent;
    Models::SelectionSet* m_pending;
};

}
