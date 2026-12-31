#pragma once

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QVariant>

#include <span>
#include <utility>

#include "list_diff.h"

namespace Zalos::Core::Models {

struct RowColumn {
    const char* name;
    QVariant (*read)(const void* row);
    bool (*same)(const void* a, const void* b);
};

template <auto Member>
struct RowMember;

template <typename Row, typename Value, Value Row::*Member>
struct RowMember<Member> {
    static const Value& of(const void* row) { return static_cast<const Row*>(row)->*Member; }
};

template <auto Member>
constexpr RowColumn column(const char* name) {
    return {name, [](const void* row) { return QVariant::fromValue(RowMember<Member>::of(row)); },
            [](const void* a, const void* b) { return RowMember<Member>::of(a) == RowMember<Member>::of(b); }};
}

class RowListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    using QAbstractListModel::QAbstractListModel;

    static constexpr int kFirstRole = Qt::UserRole + 1;

    int count() const { return rowTotal(); }
    int rowCount(const QModelIndex& parent = QModelIndex()) const final;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const final;
    QHash<int, QByteArray> roleNames() const final;

signals:
    void countChanged();

protected:
    virtual int rowTotal() const = 0;
    virtual const void* rowAt(int row) const = 0;
    virtual std::span<const RowColumn> columns() const = 0;

    QList<int> changedRoles(const void* a, const void* b) const;

    template <typename Row>
    bool applyRows(QList<Row>& current, QList<Row> next) {
        if (current.isEmpty() && next.isEmpty()) return false;
        const qsizetype before = current.size();
        bool incremental = true;
        ListDiffOps<Row> ops;
        ops.reset = [this, &current, &incremental](QList<Row>&& rows) {
            incremental = false;
            beginResetModel();
            current = std::move(rows);
            endResetModel();
        };
        ops.removeRows = [this](int first, int last, const std::function<void()>& mutate) {
            beginRemoveRows(QModelIndex(), first, last);
            mutate();
            endRemoveRows();
        };
        ops.moveRow = [this](int from, int to, const std::function<void()>& mutate) {
            beginMoveRows(QModelIndex(), from, from, QModelIndex(), to);
            mutate();
            endMoveRows();
        };
        ops.insertRows = [this](int first, int last, const std::function<void()>& mutate) {
            beginInsertRows(QModelIndex(), first, last);
            mutate();
            endInsertRows();
        };
        ops.changed = [this](int row, const QList<int>& roles) { emit dataChanged(index(row), index(row), roles); };
        applyKeyedListDiff(current, std::move(next), [this](const Row& a, const Row& b) { return changedRoles(&a, &b); }, ops);
        if (current.size() != before) emit countChanged();
        return incremental;
    }

    template <typename Row, typename Changed>
    void replaceRows(QList<Row>& current, QList<Row> next, bool shown, Changed changed) {
        if (current == next) return;
        if (shown) beginResetModel();
        current = std::move(next);
        if (shown) endResetModel();
        changed();
        if (shown) emit countChanged();
    }

    template <typename Changed>
    void showRows(bool& shown, bool next, bool hasRows, Changed changed) {
        if (shown == next) return;
        if (hasRows) beginResetModel();
        shown = next;
        if (hasRows) endResetModel();
        changed();
        if (hasRows) emit countChanged();
    }

private:
    mutable QHash<int, QByteArray> m_roleNames;
};

}
