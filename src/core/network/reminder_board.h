#pragma once

#include <QJsonObject>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

#include "session_service.h"

namespace Zalos::Core::Network {

class ReminderBoard : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QVariantList items READ items NOTIFY changed FINAL)

public:
    enum class Lead { Now, HalfHour, Day };
    struct Due {
        QString id;
        QString title;
        Lead lead{Lead::Now};
        qint64 at{0};
    };

    struct Hooks : ServiceHooks {
        std::function<QString()> conversation;
        std::function<bool(const QString&)> isGroup;
        std::function<QString(const QString&)> messageText;
        std::function<QString(const QString&)> displayName;
        std::function<QString(const QString&)> avatar;
    };

    explicit ReminderBoard(Hooks hooks, QObject* parent = nullptr);

    QVariantList items() const { return m_items; }
    QVariantMap detail() const { return m_detail; }
    QString loadedConversation() const { return m_loadedConversation; }
    void conversationOpened();
    void reset();

    Q_INVOKABLE void load();
    Q_INVOKABLE void create(const QString& title, qint64 startTimeMs, const QString& emoji, int repeat);
    Q_INVOKABLE void edit(const QString& reminderId, const QString& title, qint64 startTimeMs, const QString& emoji, int repeat);
    Q_INVOKABLE void remove(const QString& reminderId);
    Q_INVOKABLE void remindMessage(const QString& msgId, const QString& preset);
    Q_INVOKABLE bool presetAvailable(const QString& preset) const;
    Q_INVOKABLE void openDetail(const QString& reminderId);
    Q_INVOKABLE void closeDetail();
    Q_INVOKABLE void respond(int response);

    static QVariantMap reminderFromJson(const QJsonObject& reminder);
    static QString topicIdOf(const QJsonObject& reminder);
    static Due dueFromJson(const QJsonObject& event, qint64 now);

signals:
    void changed();
    void detailChanged();

private:
    QString conversation() const { return m_hooks.conversation(); }
    bool isDetail(const QString& reminderId) const { return m_detail.value("id").toString() == reminderId; }
    QVariantMap known(const QString& reminderId) const;
    void applyList(const QString& conv, bool ok, const QJsonValue& data);
    void mergeDetail(const QVariantMap& fields);
    void detailUnavailable(bool deleted);
    void loadResponses(const QString& reminderId);
    void reloadIfOpen(const QString& conv);

    Hooks m_hooks;
    QVariantList m_items;
    QVariantMap m_detail;
    QString m_loadedConversation;
};

}
