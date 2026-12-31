#pragma once

#include <QtQml/qqmlregistration.h>

#include "base/dense_hash.h"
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
    QString foldedNote;
    bool isClose{false};
};

class ContactModel : public QAbstractListModel {
    Q_OBJECT
    QML_ANONYMOUS

    Q_PROPERTY(QString activeCategory READ activeCategory WRITE setCategoryFilter NOTIFY filterChanged FINAL)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchFilter NOTIFY filterChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    Q_PROPERTY(int friendCount READ friendCount NOTIFY countChanged FINAL)
    Q_PROPERTY(int closeCount READ closeCount NOTIFY countChanged FINAL)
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
        SubtitleRole,
        IsCloseRole
    };

    explicit ContactModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString activeCategory() const { return m_activeCategory; }
    QString searchQuery() const { return m_searchQuery; }
    int count() const { return m_filteredIndices.size(); }
    int friendCount() const { return m_friendCount; }
    int closeCount() const { return m_closeCount; }
    int groupCount() const { return m_groupCount; }
    int inviteCount() const { return m_inviteCount; }
    int oaCount() const { return m_oaCount; }
    int strangerCount() const { return m_strangerCount; }
    int deletedCount() const { return m_deletedCount; }

    Q_INVOKABLE void setCategoryFilter(const QString& category);
    Q_INVOKABLE void setSearchFilter(const QString& query);
    void clearAll();
    QString idAtRow(int row) const;
    QString nameAtRow(int row) const;
    QString avatarAtRow(int row) const;
    bool isPersonAtRow(int row) const;

    void setContacts(const QVector<ContactItem>& items);
    void setOnlineIds(const QSet<QString>& ids);
    void setOnline(const QString& id, bool online);

signals:
    void filterChanged();
    void countChanged();

private:
    bool sameContacts(const QVector<ContactItem>& items) const;
    QVector<ContactItem> sortedByName(const QVector<ContactItem>& items) const;
    void reindex();
    void reindexFilteredRows(int first, int last);
    void resetFiltered(QVector<int>&& value);
    void applyFilter(const QVector<ContactItem>* prevAll = nullptr);
    void publishFiltered(QVector<int> next, const QVector<ContactItem>* prevAll = nullptr);
    void recomputeCounts();
    bool inCategory(const ContactItem& item) const;

    QVector<ContactItem> m_allItems;
    QVector<int> m_filteredIndices;
    StringMap<int> m_index;
    StringMap<int> m_filteredRow;
    QString m_activeCategory{"today"};
    QString m_searchQuery{""};
    int m_friendCount{0};
    int m_closeCount{0};
    int m_groupCount{0};
    int m_inviteCount{0};
    int m_oaCount{0};
    int m_strangerCount{0};
    int m_deletedCount{0};
};

}
