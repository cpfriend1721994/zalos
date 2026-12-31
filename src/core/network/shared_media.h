#pragma once

#include <QDeadlineTimer>
#include <QHash>
#include <QVariantMap>
#include <QVector>

#include <functional>
#include <optional>

#include "models/message_model.h"
#include "models/shared_item.h"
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
    QVector<Models::SharedItem> items(const QString& convId, Models::SharedKind kind, int limit = 60) const;
    void forget(const QString& convId) {
        m_serverItems.remove(convId);
        m_freshUntil.remove(convId);
    }
    void clear() {
        m_serverItems.clear();
        m_freshUntil.clear();
    }

    QVector<Models::SharedItem> cloudItems(const QString& kind = QStringLiteral("all")) const;
    Q_INVOKABLE QVariantMap cloudSummary() const;

signals:
    void updated(const QString& convId);

private:
    QVector<Models::SharedItem> openThreadItems(Models::SharedKind kind, int limit) const;
    QVector<Models::SharedItem> storedItems(const QString& convId, std::optional<Models::SharedKind> wanted, int limit) const;
    QString fallbackTitle(Models::SharedKind kind) const;

    Hooks m_hooks;
    QHash<QString, QVector<Models::SharedItem>> m_serverItems;
    QHash<QString, QDeadlineTimer> m_freshUntil;
};

}
