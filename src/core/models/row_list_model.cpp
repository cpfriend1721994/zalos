#include "row_list_model.h"

namespace Zalos::Core::Models {

int RowListModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : rowTotal();
}

QVariant RowListModel::data(const QModelIndex& index, int role) const {
    const int slot = role - kFirstRole;
    const auto table = columns();
    if (!index.isValid() || index.row() < 0 || index.row() >= rowTotal() || slot < 0 || slot >= int(table.size())) return {};
    return table[size_t(slot)].read(rowAt(index.row()));
}

QHash<int, QByteArray> RowListModel::roleNames() const {
    QHash<int, QByteArray> names;
    int role = kFirstRole;
    for (const RowColumn& column : columns()) names.insert(role++, column.name);
    return names;
}

QList<int> RowListModel::changedRoles(const void* a, const void* b) const {
    QList<int> roles;
    int role = kFirstRole;
    for (const RowColumn& column : columns()) {
        if (!column.same(a, b)) roles.append(role);
        ++role;
    }
    return roles;
}

}
