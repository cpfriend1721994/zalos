#pragma once

#include <QJsonValue>
#include <QVariantList>

#include "session_service.h"

namespace Zalos::Core::Network {

class LinkedDevices : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool loading READ loading NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList otherRows READ otherRows NOTIFY changed FINAL)
    Q_PROPERTY(QString currentTimeText READ currentTimeText NOTIFY changed FINAL)

public:
    LinkedDevices(const ServiceHooks& hooks, QObject* parent = nullptr);

    QVariantList items() const { return m_items; }
    bool loading() const { return m_loading; }
    QVariantList otherRows() const;
    QString currentTimeText() const;
    Q_INVOKABLE void refresh(bool force = false);
    void reset();

    static QVariantList parse(const QJsonValue& devices, const QString& currentImei);
    void setItemsForTesting(const QVariantList& items);

signals:
    void changed();

private:
    void store(const QVariantList& items);

    QVariantList m_items;
    qint64 m_fetchedMs{0};
    bool m_loading{false};
};

}
