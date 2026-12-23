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
    Q_PROPERTY(qint64 downloadsBytes READ downloadsBytes NOTIFY usageSummaryChanged FINAL)
    Q_PROPERTY(int downloadsFiles READ downloadsFiles NOTIFY usageSummaryChanged FINAL)
    Q_PROPERTY(int cacheUsedKinds READ cacheUsedKinds NOTIFY usageSummaryChanged FINAL)
    Q_PROPERTY(qint64 cacheTotalBytes READ cacheTotalBytes NOTIFY usageSummaryChanged FINAL)
    Q_PROPERTY(int cacheTotalFiles READ cacheTotalFiles NOTIFY usageSummaryChanged FINAL)
    Q_PROPERTY(QVariantList cacheItems READ cacheItems NOTIFY usageSummaryChanged FINAL)

public:
    explicit StorageManager(QObject* parent = nullptr);

    int avatarLimitMb() const { return m_avatarLimitMb; }
    void setAvatarLimitMb(int mb);
    int maxAgeDays() const { return m_maxAgeDays; }
    void setMaxAgeDays(int days);
    qint64 downloadsBytes() const { return m_downloadsBytes; }
    int downloadsFiles() const { return m_downloadsFiles; }
    qint64 cacheTotalBytes() const { return m_cacheTotalBytes; }
    int cacheTotalFiles() const { return m_cacheTotalFiles; }
    QVariantList cacheItems() const { return m_cacheItems; }
    QVariantList cacheItemRows() const;
    int cacheUsedKinds() const;

    Q_INVOKABLE QVariantList usage() const;
    Q_INVOKABLE void refreshUsageAsync();
    Q_INVOKABLE void clear(const QString& key);
    Q_INVOKABLE void clearAllCaches();
    Q_INVOKABLE bool openDownloadsFolder() const;
    Q_INVOKABLE QString formatBytes(qint64 bytes) const;
    Q_INVOKABLE qint64 prune();
    void pruneAsync();

    void setAvatarMemoryCleaner(std::function<void()> cleaner) { m_avatarMemoryCleaner = std::move(cleaner); }
    void cleanAvatarMemory() const { if (m_avatarMemoryCleaner) m_avatarMemoryCleaner(); }
    static void cleanTemporaryFiles();
    static QString privateTempDir();

    static QString directory(const QString& key);
    static qint64 pruneDirectory(const QString& dir, qint64 limitBytes, qint64 maxAgeMs);

signals:
    void settingsChanged();
    void usageChanged();
    void usageReady(const QVariantList& stats);
    void usageSummaryChanged();

private:
    int m_avatarLimitMb{300};
    int m_maxAgeDays{31};
    qint64 m_downloadsBytes{0};
    int m_downloadsFiles{0};
    qint64 m_cacheTotalBytes{0};
    int m_cacheTotalFiles{0};
    QVariantList m_cacheItems;
    QTimer m_daily;
    std::function<void()> m_avatarMemoryCleaner;
};

}
