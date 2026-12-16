#pragma once

#include <QtQml/qqmlregistration.h>

#include <QAbstractListModel>
#include <QList>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include <functional>

namespace Zalos::Core::Models {

class CloudItemsModel : public QAbstractListModel {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(int count READ count NOTIFY viewChanged FINAL)
    Q_PROPERTY(int sourceCount READ sourceCount NOTIFY viewChanged FINAL)
    Q_PROPERTY(int activeTab READ activeTab WRITE setActiveTab NOTIFY viewChanged FINAL)
    Q_PROPERTY(int sortMode READ sortMode WRITE setSortMode NOTIFY viewChanged FINAL)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY viewChanged FINAL)
    Q_PROPERTY(bool groupedByDay READ groupedByDay NOTIFY viewChanged FINAL)
    Q_PROPERTY(QList<int> tabCounts READ tabCounts NOTIFY countsChanged FINAL)
    Q_PROPERTY(QStringList selectedIds READ selectedIds NOTIFY selectionChanged FINAL)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged FINAL)
    Q_PROPERTY(int menuCount READ menuCount NOTIFY menuChanged FINAL)
    Q_PROPERTY(QStringList menuTargets READ menuTargets NOTIFY menuChanged FINAL)

public:
    using Provider = std::function<QVariantList(const QString& kind)>;

    enum Roles {
        MsgIdRole = Qt::UserRole + 1,
        ItemTypeRole,
        TitleRole,
        UrlRole,
        ThumbRole,
        IsVideoRole,
        FileSizeRole,
        BinBankRole,
        LabelRole,
        TimeTextRole,
        DayKeyRole,
        PickedRole
    };

    explicit CloudItemsModel(Provider provider, QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return int(m_view.size()); }
    int sourceCount() const { return int(m_source.size()); }
    int activeTab() const { return m_activeTab; }
    void setActiveTab(int tab);
    int sortMode() const { return m_sortMode; }
    void setSortMode(int mode);
    QString searchText() const { return m_searchText; }
    void setSearchText(const QString& text);
    bool groupedByDay() const { return m_sortMode <= 1; }
    QList<int> tabCounts() const { return m_tabCounts; }
    QStringList selectedIds() const { return m_selected; }
    int selectedCount() const { return int(m_selected.size()); }
    int menuCount() const { return int(m_menuTargets.size()); }
    QStringList menuTargets() const { return m_menuTargets; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void reset();
    Q_INVOKABLE void toggleSelected(const QString& msgId);
    Q_INVOKABLE void prepareMenu(const QString& msgId);
    Q_INVOKABLE QVariantMap rowAt(int row) const;
    Q_INVOKABLE void clearSelection();
    void dropItems(const QStringList& msgIds);

signals:
    void viewChanged();
    void countsChanged();
    void selectionChanged();
    void menuChanged();

private:
    struct SourceKeys {
        QString foldedTitle;
        QString foldedUrl;
        double ts{0.0};
        double fileSize{0.0};
    };
    void setSource(QVector<QVariantMap> source);
    void rebuildView();
    void notifySelectionChanged();
    const QVector<int>& titleRanks();

    Provider m_provider;
    QVector<QVariantMap> m_source;
    QVector<SourceKeys> m_keys;
    QVector<int> m_titleRank;
    QVector<int> m_view;
    QList<int> m_tabCounts{0, 0, 0, 0, 0, 0, 0, 0};
    QStringList m_selected;
    QStringList m_menuTargets;
    int m_activeTab{0};
    int m_sortMode{0};
    QString m_searchText;
};

}
