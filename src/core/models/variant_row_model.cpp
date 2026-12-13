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
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) return {};
    if (slot < 0 || slot >= m_names.size()) return {};
    const QByteArray& name = m_names.at(slot);
    const QVariantMap row = m_rows.at(index.row()).toMap();
    const QVariant value = row.value(QString::fromLatin1(name));
    if (value.isValid() && !value.isNull()) return value;
    return m_defaults.value(name);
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
    m_names.clear();
    m_defaults.clear();
    for (const QVariant& rowValue : std::as_const(m_rows)) {
        const QVariantMap row = rowValue.toMap();
        for (auto it = row.cbegin(); it != row.cend(); ++it) {
            const QByteArray name = it.key().toLatin1();
            if (!m_defaults.contains(name)) {
                m_names.append(name);
                m_defaults.insert(name, QVariant());
            }
            if (!it.value().isNull() && !m_defaults.value(name).isValid())
                m_defaults.insert(name, emptyLike(it.value()));
        }
    }
}

}
