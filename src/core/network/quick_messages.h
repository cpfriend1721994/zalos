#pragma once

#include <QVariantList>

#include "session_service.h"

namespace Zalos::Core::Network {

class QuickMessages : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QVariantList items READ items NOTIFY changed FINAL)

public:
    explicit QuickMessages(const ServiceHooks& hooks, QObject* parent = nullptr);

    QVariantList items() const { return m_items; }
    void load();
    void reset();

    Q_INVOKABLE void create(const QString& keyword, const QString& text);
    Q_INVOKABLE void update(qint64 id, const QString& keyword, const QString& text);
    Q_INVOKABLE void remove(qint64 id);

signals:
    void changed();

private:
    QVariantList m_items;
};

}
