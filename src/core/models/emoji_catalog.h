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
#include <QVariantList>
#include <QVector>

#include <functional>

namespace Zalos::Core::Models {

class EmojiCatalog : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QVariantList categories READ categories CONSTANT FINAL)
    Q_PROPERTY(QString currentCategory READ currentCategory NOTIFY itemsChanged FINAL)
    Q_PROPERTY(QString searchQuery READ searchQuery NOTIFY itemsChanged FINAL)
    Q_PROPERTY(QVariantList items READ items NOTIFY itemsChanged FINAL)
    Q_PROPERTY(QVariantList sections READ sections NOTIFY itemsChanged FINAL)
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

    QVariantList categories() const;
    QString currentCategory() const { return m_currentCategory; }
    QString searchQuery() const { return m_searchQuery; }
    QVariantList items() const;
    QVariantList sections() const;
    int revision() const { return m_revision; }

    Q_INVOKABLE void selectCategory(const QString& categoryId);
    Q_INVOKABLE void search(const QString& query);
    Q_INVOKABLE void recordRecent(const QString& entry);
    Q_INVOKABLE QVariantList flatRows(int columns, int revision = 0) const;

    static int totalCount();
    static int categoryCount();

signals:
    void itemsChanged();

private:
    friend class EmojiRowModel;

    void ensureRecentLoaded() const;
    void saveRecent() const;

    RecentStore m_store;
    QString m_currentCategory{QStringLiteral("zalo")};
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

    Q_INVOKABLE int cellCountAt(int row) const;
    Q_INVOKABLE QString glyphAt(int row, int col) const;
    Q_INVOKABLE QString codeAt(int row, int col) const;
    Q_INVOKABLE QString insertTextAt(int row, int col) const;
    Q_INVOKABLE QString iconAt(int row, int col) const;
    Q_INVOKABLE int nextContentRow(int start, int step) const;

signals:
    void catalogChanged();
    void columnsChanged();
    void countChanged();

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
        QString customGlyph;
    };

    void rebuild();
    const CellEntry* cellAt(int row, int col) const;

    QPointer<EmojiCatalog> m_catalog;
    int m_columns{8};
    QVector<RowSlice> m_rows;
    QVector<CellEntry> m_cells;
};

}
