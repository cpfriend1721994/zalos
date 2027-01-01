// SPDX-License-Identifier: MIT
#pragma once

#include <QtQml/qqmlregistration.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>

namespace Zalos::Core::Models {

class EmojiCatalog : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QString searchQuery READ searchQuery NOTIFY itemsChanged FINAL)
    Q_PROPERTY(int revision READ revision NOTIFY itemsChanged FINAL)

public:
    static constexpr int kMaxRecent = 28;
    static constexpr int kMaxSearch = 120;

    struct RecentStore {
        std::function<QStringList()> load;
        std::function<void(const QStringList&)> save;
    };

    explicit EmojiCatalog(QObject* parent = nullptr);
    EmojiCatalog(RecentStore store, QObject* parent = nullptr);

    QString searchQuery() const { return m_searchQuery; }
    int revision() const { return m_revision; }

    Q_INVOKABLE void search(const QString& query);
    Q_INVOKABLE void recordRecent(const QString& entry);

    static int totalCount();
    static int categoryCount();

signals:
    void itemsChanged();

private:
    friend class EmojiRowModel;

    void ensureRecentLoaded() const;
    void saveRecent() const;

    RecentStore m_store;
    QString m_searchQuery;
    mutable bool m_recentLoaded{false};
    mutable QStringList m_recent;
    int m_revision{0};
};

class EmojiRowModel : public QAbstractListModel {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(Zalos::Core::Models::EmojiCatalog* catalog READ catalog WRITE setCatalog NOTIFY catalogChanged FINAL)
    Q_PROPERTY(int columns READ columns WRITE setColumns NOTIFY columnsChanged FINAL)
    Q_PROPERTY(bool empty READ empty NOTIFY countChanged FINAL)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged FINAL)
    Q_PROPERTY(int keyRow READ keyRow NOTIFY keyCellChanged FINAL)
    Q_PROPERTY(int keyCol READ keyCol NOTIFY keyCellChanged FINAL)

public:
    enum Roles {
        IsHeaderRole = Qt::UserRole + 1,
        NameViRole,
        NameEnRole,
        CellCountRole,
    };
    Q_ENUM(Roles)

    explicit EmojiRowModel(QObject* parent = nullptr);

    EmojiCatalog* catalog() const { return m_catalog.data(); }
    void setCatalog(EmojiCatalog* catalog);

    int columns() const { return m_columns; }
    void setColumns(int columns);

    bool empty() const { return m_rows.isEmpty(); }
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int cellCountAt(int row) const;
    QString glyphAt(int row, int col) const;
    QString codeAt(int row, int col) const;
    Q_INVOKABLE QStringList glyphsAt(int row) const;
    Q_INVOKABLE QStringList codesAt(int row) const;
    Q_INVOKABLE QStringList iconsAt(int row) const;
    Q_INVOKABLE QStringList insertsAt(int row) const;
    Q_INVOKABLE QString insertTextAt(int row, int col) const;
    QString iconAt(int row, int col) const;
    int nextContentRow(int start, int step) const;

    int keyRow() const { return m_keyRow; }
    int keyCol() const { return m_keyCol; }
    Q_INVOKABLE bool moveKey(int rowStep, int colStep);

signals:
    void catalogChanged();
    void columnsChanged();
    void countChanged();
    void keyCellChanged();

private:
    struct RowSlice {
        bool isHeader{false};
        QString nameVi;
        QString nameEn;
        int start{0};
        int count{0};
    };

    struct CellEntry {
        int emojiIndex{-1};
        int recentIndex{-1};
    };

    void rebuild();
    void setKeyCell(int row, int col);
    const CellEntry* cellAt(int row, int col) const;
    QStringList cellTexts(int row, QString (EmojiRowModel::*text)(int, int) const) const;

    QPointer<EmojiCatalog> m_catalog;
    int m_columns{8};
    int m_keyRow{-1};
    int m_keyCol{0};
    QVector<RowSlice> m_rows;
    QVector<CellEntry> m_cells;
    QVector<QString> m_recentGlyphs;
};

}
