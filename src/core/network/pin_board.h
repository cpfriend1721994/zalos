#pragma once

#include <QtQml/qqmlregistration.h>

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

#include <functional>

#include "session_service.h"

namespace Zalos::Core::Network {

class ZaloSession;

class PinBoard : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QVariantList pins READ pins NOTIFY pinsChanged FINAL)
    Q_PROPERTY(bool loaded READ loaded NOTIFY pinsChanged FINAL)
    Q_PROPERTY(int pinLimit READ pinLimit NOTIFY pinsChanged FINAL)

public:
    static constexpr int kMessageTopic = 2;
    static constexpr int kDefaultColor = -16777216;

    struct Hooks : ServiceHooks {
        std::function<bool(const QString&)> isGroup;
        std::function<QJsonObject(const QString&)> rawMessage;
        std::function<QString()> myUid;
        std::function<QString()> myName;
        std::function<QString(const QString&)> displayName;
    };

    explicit PinBoard(Hooks hooks, QObject* parent = nullptr);

    QVariantList pins() const { return m_boards.value(m_current).topics; }
    bool loaded() const { return m_boards.value(m_current).loaded; }
    int pinLimit() const { return m_boards.value(m_current).limit; }

    void setCurrent(const QString& convId);
    void reset() override;
    bool handleControl(const QString& act, const QJsonValue& data);

    Q_INVOKABLE void reload();
    Q_INVOKABLE bool isPinned(const QString& msgId) const;
    Q_INVOKABLE void pinMessage(const QString& msgId);
    Q_INVOKABLE void unpin(const QString& topicId);
    Q_INVOKABLE void unpinMessage(const QString& msgId);
    Q_INVOKABLE void createNote(const QString& title);
    Q_INVOKABLE void editNote(const QString& topicId, const QString& title);
    Q_INVOKABLE void moveToTop(const QString& topicId);
    Q_INVOKABLE QVariantMap detail(const QString& topicId) const;
    Q_INVOKABLE QString detailText(const QString& topicId) const;
    Q_INVOKABLE QString topicText(const QString& title, int msgType, bool english) const;
    QStringList previewUrls(const QString& topicId) const;

    void forget(const QString& convId) { m_boards.remove(convId); }
    void trimMemory() {
        for (auto it = m_boards.begin(); it != m_boards.end();) {
            if (it.key() != m_current) it = m_boards.erase(it);
            else ++it;
        }
    }

    static QVariantMap normalizeTopic(const QJsonValue& raw);
    static QStringList mediaCandidates(const QVariantMap& topic, const QJsonObject& rawMessage, bool preferLarge);
    static QVariantList parseList(const QJsonObject& data, bool isGroup, qint64* version, int* limit);
    static QJsonObject topicForMessage(const QJsonObject& msg, const QString& myUid, const QString& senderName);
    void applyListForTesting(const QString& convId, const QJsonObject& data, bool isGroup) { applyList(convId, data, isGroup); }
    qint64 versionForTesting(const QString& convId) const { return m_boards.value(convId).version; }

signals:
    void pinsChanged();

private:
    struct Board {
        QVariantList topics;
        qint64 version{0};
        int limit{0};
        bool loaded{false};
    };
    bool isGroup(const QString& convId) const { return m_hooks.isGroup && m_hooks.isGroup(convId); }
    void load(const QString& convId, const std::function<void(bool)>& after = {});
    void applyList(const QString& convId, const QJsonObject& data, bool isGroup);
    void pinAttempt(const QString& convId, const QJsonObject& topic, bool retried);
    void unpinAttempt(const QString& convId, const QString& topicId, bool retried);
    bool hasTopic(const QString& convId, const QString& topicId) const;
    QJsonArray topicRefs(const QStringList& ids, const QString& convId) const;
    void changed(const QString& convId) { if (convId == m_current) emit pinsChanged(); }

    Hooks m_hooks;
    QHash<QString, Board> m_boards;
    QString m_current;
};

}
