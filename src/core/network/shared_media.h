#pragma once

#include <QHash>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include <functional>

#include "models/message_model.h"
#include "session_service.h"

namespace Zalos::Core::Network {

class SharedMedia : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS

public:
    struct Hooks : ServiceHooks {
        std::function<Models::MessageModel*()> messages;
        std::function<QString()> currentThread;
        std::function<QString()> cloudId;
        std::function<QVector<Models::MessageItem>(const QString& convId, int limit)> storedMessages;
        std::function<QString(const Models::MessageItem& item)> senderName;
        std::function<QString(const QString& uid)> personName;
    };

    explicit SharedMedia(Hooks hooks, QObject* parent = nullptr);

    void reset();

    void fetch(const QString& convId);
    QVariantList items(const QString& convId, const QString& kind, int limit = 60) const;
    void forget(const QString& convId) { m_serverItems.remove(convId); }
    void clear() { m_serverItems.clear(); }

    QVariantList cloudItems(const QString& kind = QStringLiteral("all")) const;
    Q_INVOKABLE QVariantMap cloudSummary() const;

signals:
    void updated(const QString& convId);

private:
    QVariantList cloudItemsUnkeyed(const QString& kind) const;

    Hooks m_hooks;
    QHash<QString, QHash<QString, QVariantList>> m_serverItems;
};

}
