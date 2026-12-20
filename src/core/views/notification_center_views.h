#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

class QTimer;

namespace Zalos::Core::Network {
class ZaloClient;
}

namespace Zalos::Core::Views {

class NotificationCenterModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    Q_PROPERTY(int unseenCount READ unseenCount NOTIFY changed FINAL)
    Q_PROPERTY(QString filter READ filter NOTIFY filterChanged FINAL)

public:
    enum Role { KindRole = Qt::UserRole + 1, TitleRole, SubtitleRole, TimeRole, ConversationIdRole, SeenRole, IconRole };

    explicit NotificationCenterModel(Network::ZaloClient* client, QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return int(m_shown.size()); }
    int unseenCount() const;
    QString filter() const { return m_filter; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setFilter(const QString& kind);
    Q_INVOKABLE void toggleFilter(const QString& kind);
    Q_INVOKABLE void markAllSeen();
    Q_INVOKABLE void activate(int row);

signals:
    void countChanged();
    void changed();
    void filterChanged();

private:
    struct Entry {
        QString kind;
        QString key;
        QString title;
        QString subtitle;
        qint64 time{0};
        QString convId;
        QString itemId;
        QString icon;
        bool operator==(const Entry& other) const = default;
    };

    void scheduleRefresh();
    QVector<Entry> collect();
    void applyFilter();
    void markSeenKey(const QString& key);
    void persistSeen();
    QString chatName(const QString& convId, const QString& fallback) const;
    bool isHidden(const QString& convId) const;
    bool isSeen(const Entry& entry) const;

    Network::ZaloClient* m_client{nullptr};
    QTimer* m_refreshTimer{nullptr};
    QTimer* m_dueTimer{nullptr};
    qint64 m_nextDueMs{0};
    QVector<Entry> m_entries;
    QVector<int> m_shown;
    QStringList m_seenKeys;
    qint64 m_missedSeenUntilMs{0};
    QString m_filter;
};

}
