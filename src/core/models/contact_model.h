#pragma once

#include <QtQml/qqmlregistration.h>

#include <QAbstractListModel>
#include <QString>
#include <QSet>
#include <QVector>

namespace Zalos::Core::Models {

struct ContactItem {
    QString id;
    QString name;
    QString avatarUrl;
    bool isOnline{false};
    bool isGroup{false};
    int memberCount{0};
    QString category{"friends"};
    QString subtitle;
    QString foldedName;
};

class ContactModel : public QAbstractListModel {
    Q_OBJECT
    QML_ANONYMOUS

    Q_PROPERTY(QString activeCategory READ activeCategory WRITE setCategoryFilter NOTIFY filterChanged FINAL)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchFilter NOTIFY filterChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    Q_PROPERTY(int friendCount READ friendCount NOTIFY countChanged FINAL)
    Q_PROPERTY(int groupCount READ groupCount NOTIFY countChanged FINAL)
    Q_PROPERTY(int inviteCount READ inviteCount NOTIFY countChanged FINAL)
    Q_PROPERTY(int oaCount READ oaCount NOTIFY countChanged FINAL)
    Q_PROPERTY(int strangerCount READ strangerCount NOTIFY countChanged FINAL)
    Q_PROPERTY(int deletedCount READ deletedCount NOTIFY countChanged FINAL)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        NameRole,
        AvatarUrlRole,
        IsOnlineRole,
        IsGroupRole,
        MemberCountRole,
        CategoryRole,
        SubtitleRole
    };

    explicit ContactModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString activeCategory() const { return m_activeCategory; }
    QString searchQuery() const { return m_searchQuery; }
    int count() const { return m_filteredItems.size(); }
    int friendCount() const { return m_friendCount; }
    int groupCount() const { return m_groupCount; }
    int inviteCount() const { return m_inviteCount; }
    int oaCount() const { return m_oaCount; }
    int strangerCount() const { return m_strangerCount; }
    int deletedCount() const { return m_deletedCount; }

    Q_INVOKABLE void setCategoryFilter(const QString& category);
    Q_INVOKABLE void setSearchFilter(const QString& query);
    Q_INVOKABLE void clearAll();
    Q_INVOKABLE QString idAtRow(int row) const;
    Q_INVOKABLE QString nameAtRow(int row) const;
    Q_INVOKABLE QString avatarAtRow(int row) const;
    bool isPersonAtRow(int row) const;

    void setContacts(const QVector<ContactItem>& items);
    void setOnlineIds(const QSet<QString>& ids);
    void setOnline(const QString& id, bool online);

signals:
    void filterChanged();
    void countChanged();

private:
    struct RankedName {
        QString name;
        QString folded;
        int rank{0};
        bool tiedWithPrevious{false};
    };

    bool sameContacts(const QVector<ContactItem>& items) const;
    void rankNames(const QVector<ContactItem>& items);
    QVector<ContactItem> sortedByName(const QVector<ContactItem>& items);
    void applyFilter();
    void publishFiltered(QVector<ContactItem> next);
    void recomputeCounts();

    QVector<ContactItem> m_allItems;
    QVector<ContactItem> m_filteredItems;
    QVector<RankedName> m_nameOrder;
    QString m_activeCategory{"friends"};
    QString m_searchQuery{""};
    int m_friendCount{0};
    int m_groupCount{0};
    int m_inviteCount{0};
    int m_oaCount{0};
    int m_strangerCount{0};
    int m_deletedCount{0};
};

}
