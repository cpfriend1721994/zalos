#pragma once

#include <QtQml/qqmlregistration.h>

#include <QHash>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>

#include <functional>

#include "base/bounded_hash.h"
#include "session_service.h"

namespace Zalos::Core::Network {

class VoiceTranscriber : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool available READ available NOTIFY availableChanged FINAL)
    Q_PROPERTY(int revision READ revision NOTIFY changed FINAL)

public:
    struct Hooks : ServiceHooks {
        std::function<bool(const QString& msgId)> isRecalled;
    };

    explicit VoiceTranscriber(Hooks hooks, QObject* parent = nullptr);

    bool available() const { return m_available; }
    int revision() const { return m_revision; }

    void reset() override;
    void refreshAvailability();
    void dropRecalled();
    void discard(const QString& msgId);
    void handleControl(const QString& actType, const QString& act, const QJsonValue& data);

    Q_INVOKABLE bool acceptsUrl(const QString& url) const;
    Q_INVOKABLE void transcribe(const QString& msgId, const QString& url);
    Q_INVOKABLE void hide(const QString& msgId);
    Q_INVOKABLE QString stateOf(const QString& msgId) const;
    Q_INVOKABLE QString textOf(const QString& msgId) const;
    Q_INVOKABLE bool isPartial(const QString& msgId) const;
    Q_INVOKABLE QString errorOf(const QString& msgId) const;
    Q_INVOKABLE QString noteText(const QString& state, bool partial, const QString& errorDetail, bool english) const;

    void setTimeoutsForTesting(int submitMs, int resultMs) {
        m_submitTimeoutMs = submitMs;
        m_resultTimeoutMs = resultMs;
    }
    int earlyResultCountForTesting() const { return int(m_early.size()); }

signals:
    void availableChanged();
    void changed();

private:
    struct Entry {
        QString state;
        QString text;
        QString requestId;
        QString error;
        int errorCode{0};
        bool partial{false};
        bool hidden{false};
        quint64 token{0};
    };

    bool serviceOffered() const;
    bool submitting() const;
    void handleReply(const QString& msgId, quint64 token, bool ok, const QJsonValue& data, const QString& error, int code);
    void applyResult(const QString& msgId, const QString& requestId, const QJsonObject& result);
    void armTimeout(const QString& msgId, quint64 token, int timeoutMs);
    void settle(const QString& msgId, Entry entry, const QString& state);
    void forget(const QString& msgId);
    void dropStrayResults();
    void touch();

    Hooks m_hooks;
    BoundedHash<QString, Entry> m_entries;
    QHash<QString, QString> m_messageByRequest;
    BoundedHash<QString, QJsonObject> m_early;
    quint64 m_nextToken{0};
    int m_revision{0};
    int m_submitTimeoutMs{20000};
    int m_resultTimeoutMs{30000};
    bool m_available{false};
};

}
