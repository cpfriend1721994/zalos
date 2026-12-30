#pragma once

#include <QJsonObject>
#include <QPair>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

#include "base/bounded_hash.h"
#include "session_service.h"

Q_MOC_INCLUDE("models/poll_view.h")

namespace Zalos::Core::Models { class PollCreateDraft; class PollView; class PollVoteDraft; }

namespace Zalos::Core::Network {

class PollBoard : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(qint64 dialogId READ dialogId NOTIFY dialogChanged FINAL)
    Q_PROPERTY(bool dialogVoters READ dialogVoters NOTIFY dialogChanged FINAL)

public:
    using PersonLookup = std::function<QPair<QString, QString>(const QString& uid)>;

    struct Hooks : ServiceHooks {
        std::function<QString()> myUid;
        std::function<bool(const QString& groupId)> managesGroup;
        PersonLookup person;
    };

    explicit PollBoard(Hooks hooks, QObject* parent = nullptr);

    qint64 dialogId() const { return m_dialogId; }
    bool dialogVoters() const { return m_dialogVoters; }
    bool contains(qint64 pollId) const { return m_details.contains(pollId); }
    void setGroup(qint64 pollId, const QString& groupId) { m_groups.insert(pollId, groupId); }
    void reset();

    Q_INVOKABLE void create(const QString& groupId, const QString& question, const QStringList& options, const QVariantMap& settings);
    Q_INVOKABLE void createFromDraft(const QString& groupId, const QString& question, Zalos::Core::Models::PollCreateDraft* draft);
    Q_INVOKABLE QString draftError(const QString& question, const QStringList& options) const;
    Q_INVOKABLE void submitChoices(qint64 pollId, const QVariantList& selectedIds, const QStringList& newOptions, const QVariantList& newVoted);
    Q_INVOKABLE void submitDraft(qint64 pollId, Zalos::Core::Models::PollVoteDraft* draft);
    Q_INVOKABLE void openDialog(qint64 pollId, const QString& groupId, bool voters = false);
    Q_INVOKABLE void closeDialog();
    Q_INVOKABLE QVariantMap view(qint64 pollId) const;
    Q_INVOKABLE Zalos::Core::Models::PollView* object(qint64 pollId);
    Q_INVOKABLE void share(qint64 pollId);
    Q_INVOKABLE void lock(qint64 pollId);
    Q_INVOKABLE void refresh(qint64 pollId, bool force = false);
    void trimMemory(const QString& keepConvId = QString());

    static QVariantMap buildView(const QJsonObject& detail, const QString& myUid, bool canManage, qint64 nowMs, const PersonLookup& person);
    static QString draftCode(const QString& question, const QStringList& options);
    static QString templateText(const QString& raw);

signals:
    void dialogChanged();
    void created();
    void viewChanged(qint64 pollId, const QVariantMap& view, const QString& groupId);

private:
    void store(qint64 pollId, const QJsonObject& detail);
    void publish(qint64 pollId);
    void applyVote(qint64 pollId, const QList<int>& ids, const QJsonArray& options);
    bool canManage(qint64 pollId, const QJsonObject& detail) const;
    void failPoll(const QString& vi, const QString& en, const QString& error, int code) const;

    Hooks m_hooks;
    BoundedHash<qint64, qint64> m_fetchedAt;
    BoundedHash<qint64, QJsonObject> m_details;
    BoundedHash<qint64, QString> m_groups;
    BoundedHash<qint64, Models::PollView*> m_objects;
    qint64 m_dialogId{0};
    QString m_dialogGroupId;
    bool m_dialogVoters{false};
};

}
