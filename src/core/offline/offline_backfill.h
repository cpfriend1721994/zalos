#pragma once

#include <QString>
#include <QThread>

#include <atomic>

namespace Zalos::Core::Offline {

inline constexpr int kBackfillStopWaitMs = 3000;

enum class BackfillOutcome { Pending, Complete, Failed };

struct BackfillOptions {
    int chunkRows{500};
    int maxChunks{-1};
    const std::atomic<bool>* stop{nullptr};
    bool includeFts{true};
};

BackfillOutcome runOfflineBackfill(const QString& dbPath, const BackfillOptions& options);

class OfflineBackfillThread : public QThread {
public:
    OfflineBackfillThread(QString dbPath, bool includeFts);

    void requestStop() { m_stop.store(true); }
    BackfillOutcome outcome() const { return m_outcome.load(); }

protected:
    void run() override;

private:
    QString m_dbPath;
    bool m_includeFts;
    std::atomic<bool> m_stop{false};
    std::atomic<BackfillOutcome> m_outcome{BackfillOutcome::Pending};
};

}
