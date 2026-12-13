#pragma once

#include <QtQml/qqmlregistration.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QVariant>
#include <QVariantList>

namespace Zalos::Core::Models {

class VariantRowModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QVariantList rows READ rows WRITE setRows NOTIFY rowsChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY rowsChanged FINAL)

public:
    explicit VariantRowModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QVariantList rows() const { return m_rows; }
    void setRows(const QVariantList& rows);
    int count() const { return m_rows.size(); }

signals:
    void rowsChanged();

private:
    void rebuildRoles();

    QVariantList m_rows;
    QList<QByteArray> m_names;
    QHash<QByteArray, QVariant> m_defaults;
};

}
