#include "counted_proxy_model.h"

namespace Zalos::Core::Models {

CountedProxyModel::CountedProxyModel(QObject* parent) : QSortFilterProxyModel(parent) {
    connect(this, &QAbstractItemModel::rowsInserted, this, &CountedProxyModel::syncCount);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &CountedProxyModel::syncCount);
    connect(this, &QAbstractItemModel::modelReset, this, &CountedProxyModel::syncCount);
    connect(this, &QAbstractItemModel::layoutChanged, this, &CountedProxyModel::syncCount);
}

void CountedProxyModel::syncCount() {
    const int current = rowCount();
    if (m_count == current) return;
    m_count = current;
    emit countChanged();
}

}
