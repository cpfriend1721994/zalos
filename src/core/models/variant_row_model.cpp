#include "variant_row_model.h"

#include <QMetaType>
#include <QVariantMap>

#include <utility>

namespace Zalos::Core::Models {

namespace {

constexpr int kFirstRole = Qt::UserRole + 1;

QVariant emptyLike(const QVariant& sample) {
    switch (sample.typeId()) {
    case QMetaType::QString:
        return QVariant(QString());
    case QMetaType::Bool:
        return QVariant(false);
    case QMetaType::Int:
    case QMetaType::UInt:
    case QMetaType::LongLong:
    case QMetaType::ULongLong:
        return QVariant(0);
    case QMetaType::Double:
        return QVariant(0.0);
    default:
        return QVariant();
    }
}

}

VariantRowModel::VariantRowModel(QObject* parent) : QAbstractListModel(parent) {}

int VariantRowModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant VariantRowModel::data(const QModelIndex& index, int role) const {
    const int slot = role - kFirstRole;
    if (!index.isValid() || index.row() < 0 || index.row() >= m_maps.size()) return {};
    if (slot < 0 || slot >= m_keys.size()) return {};
    const QVariantMap& row = m_maps.at(index.row());
    const auto it = row.constFind(m_keys.at(slot));
    if (it != row.cend() && it->isValid() && !it->isNull()) return *it;
    return m_defaults.at(slot);
}

QHash<int, QByteArray> VariantRowModel::roleNames() const {
    QHash<int, QByteArray> names;
    for (int i = 0; i < m_names.size(); ++i) names.insert(kFirstRole + i, m_names.at(i));
    return names;
}

void VariantRowModel::setRows(const QVariantList& rows) {
    beginResetModel();
    m_rows = rows;
    rebuildRoles();
    endResetModel();
    emit rowsChanged();
}

void VariantRowModel::rebuildRoles() {
    m_maps.clear();
    m_names.clear();
    m_keys.clear();
    m_defaults.clear();
    m_maps.reserve(m_rows.size());
    QHash<QString, int> slotOf;
    for (const QVariant& rowValue : std::as_const(m_rows)) {
        m_maps.append(rowValue.toMap());
        const QVariantMap& row = m_maps.constLast();
        for (auto it = row.cbegin(); it != row.cend(); ++it) {
            auto slot = slotOf.constFind(it.key());
            if (slot == slotOf.cend()) {
                slot = slotOf.insert(it.key(), int(m_keys.size()));
                m_keys.append(it.key());
                m_names.append(it.key().toLatin1());
                m_defaults.append(QVariant());
            }
            if (!it.value().isNull() && !m_defaults.at(*slot).isValid())
                m_defaults[*slot] = emptyLike(it.value());
        }
    }
}

}
