#pragma once

#include <QList>
#include <QPointer>
#include <QQuickItem>
#include <QString>

#include "models/row_list_model.h"
#include "network/zalo_client.h"

namespace Zalos::Core::Views {

class InfoActionModel : public Models::RowListModel {
    Q_OBJECT
    Q_PROPERTY(int gridColumns READ gridColumns NOTIFY gridColumnsChanged FINAL)

public:
    explicit InfoActionModel(QObject* parent = nullptr);

    int gridColumns() const { return m_gridColumns; }

    Q_INVOKABLE void run(const QString& name, QQuickItem* anchor);

signals:
    void gridColumnsChanged();
    void reportRequested(QQuickItem* anchor);
    void leaveRequested();

private:
    struct Row {
        QString id;
        QString icon;
        QString caption;
        bool usable{true};
        bool lit{false};
        bool danger{false};
    };

    int rowTotal() const override { return int(m_rows.size()); }
    const void* rowAt(int row) const override { return &m_rows.at(row); }
    std::span<const Models::RowColumn> columns() const override;
    void refresh();
    QList<Row> currentRows() const;
    void toggleBlock(const QString& id);

    QPointer<Network::ZaloClient> m_client;
    QList<Row> m_rows;
    int m_gridColumns{1};
};

}
