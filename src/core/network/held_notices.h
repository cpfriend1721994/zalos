#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>

#include "models/message_model.h"
#include "session_service.h"

class QTimer;

namespace Zalos::Core::Network {

struct HeldNotice {
    QString threadId;
    bool isGroup{false};
    Models::MessageItem item;
    QString preview;
};

class HeldNotices : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS

public:
    using PointsDone = std::function<void(bool ok)>;

    struct Hooks : ServiceHooks {
        std::function<void(const QStringList& groups, const QStringList& users, PointsDone done)> fetchPoints;
        std::function<bool(const HeldNotice& notice)> stillUnread;
        std::function<bool(const QVector<HeldNotice>& notices, bool soundAllowed)> announce;
    };

    explicit HeldNotices(Hooks hooks, QObject* parent = nullptr);

    void reset() override;

    void hold(const HeldNotice& notice);
    void forget(const QString& threadId, const QString& msgId);
    void forgetUpTo(const QString& threadId, const QString& lastMsgId);
    void forgetThread(const QString& threadId) { m_threads.remove(threadId); }
    void askAgain();

    void setWaitForTesting(int askMs, int holdMs) {
        m_askMs = askMs;
        m_holdMs = holdMs;
    }
    int heldThreadsForTesting() const { return static_cast<int>(m_threads.size()); }

private:
    static constexpr int kAskBatch = 50;
    static constexpr int kMaxPerThread = 20;
    static constexpr int kMaxExtensions = 2;
    static constexpr qint64 kSoundGapMs = 10000;

    struct HeldThread {
        bool isGroup{false};
        int extensions{0};
        quint64 askRound{0};
        quint64 deadline{0};
        QVector<HeldNotice> notices;
    };

    void armDeadline(const QString& threadId, HeldThread& thread);
    void ask();
    void release(const QStringList& threadIds);

    Hooks m_hooks;
    QHash<QString, HeldThread> m_threads;
    QTimer* m_askTimer{nullptr};
    QElapsedTimer m_lastSound;
    quint64 m_round{0};
    quint64 m_deadlineSeq{0};
    int m_askMs{400};
    int m_holdMs{6000};
};

}
