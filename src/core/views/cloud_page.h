#pragma once

#include <QtQml/qqmlregistration.h>

#include <QPointer>
#include <QString>
#include <QStringList>

#include "models/row_list_model.h"

namespace Zalos::Core::Network {
class ZaloClient;
}

namespace Zalos::Core::Views {

class CloudPage : public Models::RowListModel {
    Q_OBJECT
    QML_NAMED_ELEMENT(CloudPage)
    Q_PROPERTY(QStringList sorts READ sorts NOTIFY languageChanged FINAL)
    Q_PROPERTY(bool loading READ loading NOTIFY changed FINAL)
    Q_PROPERTY(QString emptyTitle READ emptyTitle NOTIFY changed FINAL)
    Q_PROPERTY(QString emptyHint READ emptyHint NOTIFY changed FINAL)
    Q_PROPERTY(QString emptyAction READ emptyAction NOTIFY changed FINAL)

public:
    explicit CloudPage(QObject* parent = nullptr);

    QStringList sorts() const;
    bool loading() const;
    QString emptyTitle() const;
    QString emptyHint() const;
    QString emptyAction() const;

signals:
    void changed();
    void languageChanged();

private:
    struct Row {
        QString id;
        QString label;
    };

    int rowTotal() const override { return int(m_rows.size()); }
    const void* rowAt(int row) const override { return &m_rows.at(row); }
    std::span<const Models::RowColumn> columns() const override;
    bool filtered() const;
    void refreshTabs();

    QPointer<Network::ZaloClient> m_client;
    QList<Row> m_rows;
};

}
