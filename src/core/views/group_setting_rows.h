#pragma once

#include <QtQml/qqmlregistration.h>

#include <QPointer>
#include <QString>

#include "models/row_list_model.h"

namespace Zalos::Core::Network {
class ZaloClient;
}

namespace Zalos::Core::Views {

class GroupSettingRows : public Models::RowListModel {
    Q_OBJECT
    QML_NAMED_ELEMENT(GroupSettingRows)
    Q_PROPERTY(Zalos::Core::Views::GroupSettingRows::Part part READ part WRITE setPart NOTIFY partChanged FINAL)

public:
    enum Part { MemberRights, GroupModes };
    Q_ENUM(Part)

    explicit GroupSettingRows(QObject* parent = nullptr);

    Part part() const { return m_part; }
    void setPart(Part part);

    Q_INVOKABLE void choose(int row, bool on) const;

signals:
    void partChanged();

private:
    struct Row {
        QString id;
        QString label;
        bool picked{false};
    };

    int rowTotal() const override { return int(m_rows.size()); }
    const void* rowAt(int row) const override { return &m_rows.at(row); }
    std::span<const Models::RowColumn> columns() const override;
    void refresh();

    QPointer<Network::ZaloClient> m_client;
    QList<Row> m_rows;
    Part m_part{MemberRights};
};

}
