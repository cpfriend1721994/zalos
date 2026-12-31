#pragma once

#include <QList>
#include <QString>

#include "models/row_list_model.h"

namespace Zalos::Core::Views {

struct PageSpec;

class PageList : public Models::RowListModel {
    Q_OBJECT
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY changed FINAL)
    Q_PROPERTY(int currentIndex READ currentIndex WRITE open NOTIFY changed FINAL)
    Q_PROPERTY(QString currentKey READ currentKey NOTIFY changed FINAL)
    Q_PROPERTY(QString currentPage READ currentPage NOTIFY changed FINAL)
    Q_PROPERTY(QString currentTitle READ currentTitle NOTIFY changed FINAL)

public:
    explicit PageList(QObject* parent = nullptr);

    QString name() const { return m_name; }
    void setName(const QString& name);
    int currentIndex() const { return m_current; }
    QString currentKey() const { return at(&Row::key); }
    QString currentPage() const { return at(&Row::page); }
    QString currentTitle() const { return at(&Row::label); }

    Q_INVOKABLE void open(int row);
    Q_INVOKABLE void openKey(const QString& key);
    Q_INVOKABLE void step(int delta);

signals:
    void changed();

private:
    struct Row {
        QString id;
        QString key;
        QString label;
        QString glyph;
        QString page;
        bool startsGroup{false};
    };

    int rowTotal() const override { return int(m_rows.size()); }
    const void* rowAt(int row) const override { return &m_rows.at(row); }
    std::span<const Models::RowColumn> columns() const override;
    QString at(QString Row::*field) const;
    void refresh();
    template <qsizetype Count>
    void use(const PageSpec (&specs)[Count]) {
        m_specs = specs;
        m_specCount = Count;
    }

    QString m_name;
    const PageSpec* m_specs{nullptr};
    qsizetype m_specCount{0};
    QList<Row> m_rows;
    int m_current{-1};
};

}
