#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

namespace Zalos::Core::Sync::Detail {

inline constexpr int kConfirmTimeoutMs = 3 * 60 * 1000;
inline constexpr int kFirstConfirmTimeoutMs = 10 * 60 * 1000;
inline constexpr int kBackupTimeoutMs = 30 * 60 * 1000;
inline constexpr int kNoiseBatch = 100;
inline constexpr int kNoiseRetries = 2;
inline constexpr int kNoiseRetryMs = 500;
inline constexpr int kDownloadStallMs = 2 * 60 * 1000;
inline constexpr qint64 kMaxBackupDownloadBytes = qint64(16) << 30;
inline constexpr int kReleaseAckMs = 2000;
inline constexpr int kBatchIdleMs = 20 * 1000;
inline constexpr int kV2EmptyPartitionErr = 502;
inline constexpr int kFirstBatchMs = 60 * 1000;
inline constexpr int kSessionInfoMaxMs = 3 * 60 * 1000;
inline constexpr int kMaxSessionRetries = 1;
inline constexpr int kLinkWaitMs = 2 * 60 * 1000;
inline constexpr int kLinkSettleMs = 250;
inline constexpr int kMaxV2RequestResends = 2;
inline const QString kMetaPhoneSynced = QStringLiteral("phone_history_synced");
inline const QString kMetaIncrementalFailed = QStringLiteral("phone_incremental_failed");
inline constexpr int kBackupPageRows = 500;
inline constexpr int kMaxDownloadAttempts = 5;
inline constexpr int kDownloadRetryBaseMs = 1000;
inline constexpr int kDownloadRetryMaxMs = 8000;
inline constexpr int kRetryAfterMaxMs = 30000;
inline constexpr qint64 kMaxV2BatchBytes = 64LL * 1024 * 1024;
inline constexpr qint64 kV2StreamChunkBytes = 1024 * 1024;
inline constexpr qsizetype kMaxV2FramesPerBatch = 4096;
inline constexpr qsizetype kMaxV2RowsPerBatch = 500000;
inline constexpr qint64 kMaxSyncLogBytes = 2LL * 1024 * 1024;

inline QString shapeOf(const QJsonValue& v) {
    if (v.isArray()) return QStringLiteral("array[%1]").arg(v.toArray().size());
    if (!v.isObject()) return v.isString() ? "string" : v.isDouble() ? "number" : v.isBool() ? "bool" : "null";
    QStringList parts;
    const QJsonObject o = v.toObject();
    for (auto it = o.begin(); it != o.end(); ++it) parts << it.key() + ":" + shapeOf(it.value());
    return "{" + parts.join(",") + "}";
}

}
