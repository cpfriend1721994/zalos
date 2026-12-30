#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QMetaObject>
#include <QPointer>
#include <QSet>
#include <QSharedData>
#include <QSharedDataPointer>
#include <QSortFilterProxyModel>
#include <QString>
#include <QStringList>
#include <QStringView>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include <array>

#include "list_diff.h"

namespace Zalos::Core::Models {

enum class SharedCategory : quint8 {
    None = 0,
    Media = 1,
    Files = 2,
    Links = 3,
    Reminders = 4,
    Members = 5
};

enum class SharedMessageType : quint8 {
    None = 0,
    Image = 1,
    Video = 2,
    File = 3,
    Link = 4,
    Reminder = 5,
    Member = 6
};

struct ConversationSharedExtra : public QSharedData {
    QString avatar;
    QString role;
    QString emoji;
    QString creatorUid;
    QString ext;
    QString timeText;
    QString fileSizeText;
    QString customCategory;
    QString customMessageType;
};

struct ConversationSharedItem {
    enum Flag : quint8 {
        FlagVideo = 1 << 0,
        FlagMe = 1 << 1,
        FlagExplicitTime = 1 << 2
    };

    QString id;
    QString title;
    QString sender;
    QString url;
    QString thumb;
    QString foldedSearch;
    QSharedDataPointer<ConversationSharedExtra> extra;
    double timestamp{0.0};
    double fileSize{0.0};
    int repeat{0};
    SharedCategory category{SharedCategory::None};
    SharedMessageType messageType{SharedMessageType::None};
    quint8 flags{0};

    bool isVideo() const { return (flags & FlagVideo) != 0; }
    bool isMe() const { return (flags & FlagMe) != 0; }
    bool hasExplicitTime() const { return (flags & FlagExplicitTime) != 0; }
    void setVideo(bool v) { v ? (flags |= FlagVideo) : (flags &= ~FlagVideo); }
    void setMe(bool v) { v ? (flags |= FlagMe) : (flags &= ~FlagMe); }
    void setExplicitTime(bool v) { v ? (flags |= FlagExplicitTime) : (flags &= ~FlagExplicitTime); }

    QString categoryName() const;
    QString messageTypeName() const;
    QString avatarText() const;
    QString thumbText() const;
    QString roleText() const;
    QString emojiText() const;
    QString creatorUidText() const;
    QString extText() const;
    QString timeTextValue() const;
    QString fileSizeTextValue() const;

    ConversationSharedExtra& ensureExtra() {
        if (!extra) extra = new ConversationSharedExtra();
        return *extra;
    }
};

class ConversationSharedModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    Q_PROPERTY(bool english READ english WRITE setEnglish NOTIFY englishChanged FINAL)
    Q_PROPERTY(bool hasLinkPreviews READ hasLinkPreviews NOTIFY linkPreviewsChanged FINAL)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        MsgIdRole,
        CategoryRole,
        MessageTypeRole,
        SenderRole,
        TitleRole,
        NameRole,
        UrlRole,
        ThumbRole,
        AvatarRole,
        RoleRole,
        EmojiRole,
        CreatorUidRole,
        ExtRole,
        TimeTextRole,
        FileSizeRole,
        FileSizeTextRole,
        TimestampRole,
        StartTimeRole,
        RepeatRole,
        IsVideoRole,
        IsMeRole,
        MonthTextRole
    };

    explicit ConversationSharedModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return int(m_items.size()); }
    bool english() const { return m_english; }
    void setEnglish(bool english);
    bool hasLinkPreviews() const { return m_hasLinkPreviews; }

    Q_INVOKABLE void setCategoryItems(const QString& category, const QVariantList& items);
    Q_INVOKABLE void clear();
    int countForCategory(const QString& category) const;

    void setCategoryTypedItems(const QString& category, QVector<ConversationSharedItem> items);
    const ConversationSharedItem* itemAtRow(int row) const;

    static SharedCategory categoryFromString(QStringView category);
    static QString categoryToString(SharedCategory category);
    static SharedMessageType messageTypeFromString(QStringView type);
    static QString messageTypeToString(SharedMessageType type);
    static QString normalizeCategory(QStringView category);
    static QString formatFileSizeText(double bytes);
    static QString formatTimestampText(double timestampMs);
    static QString formatDueText(double timestampMs, bool english);
    static QString formatMonthText(double timestampMs, bool english);
    static QString extractExtension(const QString& title, const QString& url);

signals:
    void countChanged();
    void englishChanged();
    void categoryCountsChanged();
    void linkPreviewsChanged();

private:
    void publishAll(QVector<ConversationSharedItem> next);
    template <typename Entry>
    ListDiffOps<Entry> mirrorOps(int start, const QVector<Entry>& cur);
    void updateCategoryCounts();

    QVector<ConversationSharedItem> m_items;
    std::array<int, 6> m_categoryCounts{};
    QHash<QString, int> m_customCategoryCounts;
    bool m_english{false};
    bool m_hasLinkPreviews{false};
};

class ConversationSharedFilterModel : public QSortFilterProxyModel {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Models::ConversationSharedModel* source READ source WRITE setSource NOTIFY sourceChanged FINAL)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY filterChanged FINAL)
    Q_PROPERTY(QString category READ category WRITE setCategory NOTIFY filterChanged FINAL)
    Q_PROPERTY(QString tab READ tab WRITE setTab NOTIFY filterChanged FINAL)
    Q_PROPERTY(int maxCount READ maxCount WRITE setMaxCount NOTIFY filterChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    Q_PROPERTY(int sourceCount READ sourceCount NOTIFY sourceCountChanged FINAL)

public:
    explicit ConversationSharedFilterModel(QObject* parent = nullptr);

    ConversationSharedModel* source() const { return m_sharedSource.data(); }
    void setSource(ConversationSharedModel* source);
    void setSourceModel(QAbstractItemModel* sourceModel) override;

    QString searchQuery() const { return m_searchQuery; }
    void setSearchQuery(const QString& query);

    QString category() const { return m_category; }
    void setCategory(const QString& category);

    QString tab() const { return m_tab; }
    void setTab(const QString& tab);

    int maxCount() const { return m_maxCount; }
    void setMaxCount(int maxCount);

    int count() const { return rowCount(); }
    int sourceCount() const;

signals:
    void sourceChanged();
    void filterChanged();
    void countChanged();
    void sourceCountChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;

private slots:
    void onSourceStructureChanged();
    void onSourceDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight, const QList<int>& roles);

private:
    bool matchesCategoryAndTabFor(const QAbstractItemModel* model,
                                  const ConversationSharedModel* shared,
                                  int sourceRow) const;
    bool matchesRowFor(const QAbstractItemModel* model,
                       const ConversationSharedModel* shared,
                       int sourceRow) const;
    QSet<int> computeLimitedRowsFor(const QAbstractItemModel* model,
                                    const ConversationSharedModel* shared) const;
    int computeSourceCount() const;
    void syncCounts();

    template <typename Fn>
    void applyFilterChange(Fn&& update);

    QPointer<ConversationSharedModel> m_sharedSource;
    QVector<QMetaObject::Connection> m_sourceConnections;
    QString m_searchQuery;
    QString m_trimmedQuery;
    QString m_foldedQuery;
    QStringList m_searchTerms;
    QString m_category;
    QString m_normCategory;
    SharedCategory m_categoryEnum{SharedCategory::None};
    QString m_tab;
    QString m_normTab;
    int m_maxCount{0};
    QSet<int> m_limitedRows;
    int m_lastCount{0};
    int m_lastSourceCount{0};
};

}
