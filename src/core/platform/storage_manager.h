#pragma once

#include <QtQml/qqmlregistration.h>

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>

#include <functional>

namespace Zalos::Core::Platform {

class StorageManager : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(int avatarLimitMb READ avatarLimitMb WRITE setAvatarLimitMb NOTIFY settingsChanged FINAL)
    Q_PROPERTY(int maxAgeDays READ maxAgeDays WRITE setMaxAgeDays NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QVariantList cacheItemRows READ cacheItemRows NOTIFY usageSummaryChanged FINAL)
    Q_PROPERTY(int cacheUsedKinds READ cacheUsedKinds NOTIFY usageSummaryChanged FINAL)
    Q_PROPERTY(qint64 cacheTotalBytes READ cacheTotalBytes NOTIFY usageSummaryChanged FINAL)
    Q_PROPERTY(int cacheTotalFiles READ cacheTotalFiles NOTIFY usageSummaryChanged FINAL)

public:
    explicit StorageManager(QObject* parent = nullptr);

    int avatarLimitMb() const { return m_avatarLimitMb; }
    void setAvatarLimitMb(int mb);
    int maxAgeDays() const { return m_maxAgeDays; }
    void setMaxAgeDays(int days);
    qint64 cacheTotalBytes() const { return m_cacheTotalBytes; }
    int cacheTotalFiles() const { return m_cacheTotalFiles; }
    QVariantList cacheItemRows() const;
    int cacheUsedKinds() const;
    Q_INVOKABLE static QString cacheLabel(const QString& key, bool english);

    QVariantList usage() const;
    Q_INVOKABLE void refreshUsageAsync();
    Q_INVOKABLE void clear(const QString& key);
    Q_INVOKABLE void clearAllCaches();
    Q_INVOKABLE bool openDownloadsFolder() const;
    Q_INVOKABLE QString formatBytes(qint64 bytes) const;
    void pruneAsync();

    void setAvatarMemoryCleaner(std::function<void()> cleaner) { m_avatarMemoryCleaner = std::move(cleaner); }
    void cleanAvatarMemory() const { if (m_avatarMemoryCleaner) m_avatarMemoryCleaner(); }
    static void cleanTemporaryFiles();
    static QString privateTempDir();

    static QString directory(const QString& key);
    static QStringList directories(const QString& key);
    static qint64 pruneDirectory(const QString& dir, qint64 limitBytes, qint64 maxAgeMs);

signals:
    void settingsChanged();
    void usageChanged();
    void usageReady(const QVariantList& stats);
    void usageSummaryChanged();

private:
    void clearDirectories(const QStringList& keys);

    int m_avatarLimitMb{300};
    int m_maxAgeDays{31};
    qint64 m_cacheTotalBytes{0};
    int m_cacheTotalFiles{0};
    QVariantList m_cacheItems;
    QTimer m_daily;
    std::function<void()> m_avatarMemoryCleaner;
};

}
