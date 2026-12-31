#pragma once

#include <QList>
#include <QPointer>
#include <QString>

#include "models/row_list_model.h"
#include "network/zalo_client.h"

namespace Zalos::Core::Views {

class ComposerToolModel : public Models::RowListModel {
    Q_OBJECT
    Q_PROPERTY(bool english READ english WRITE setEnglish NOTIFY optionsChanged FINAL)
    Q_PROPERTY(bool formatting READ formatting WRITE setFormatting NOTIFY optionsChanged FINAL)

public:
    explicit ComposerToolModel(QObject* parent = nullptr);

    bool english() const { return m_english; }
    void setEnglish(bool english) { setOption(m_english, english); }
    bool formatting() const { return m_formatting; }
    void setFormatting(bool formatting) { setOption(m_formatting, formatting); }

    Q_INVOKABLE void run(const QString& toolId);

signals:
    void optionsChanged();
    void toolRequested(const QString& toolId);

private:
    struct Row {
        QString id;
        QString icon;
        QString title;
        QString tip;
        bool shown{true};
        bool pinned{false};
        bool usable{true};
        bool lit{false};
        int urgency{0};
    };

    int rowTotal() const override { return int(m_rows.size()); }
    const void* rowAt(int row) const override { return &m_rows.at(row); }
    std::span<const Models::RowColumn> columns() const override;

    void setOption(bool& option, bool value);
    void refresh();
    void describe(Row& row) const;
    void describeVoice(Row& row) const;
    QString L(const char* vi, const char* en) const { return QString::fromUtf8(m_english ? en : vi); }

    QPointer<Network::ZaloClient> m_client;
    QList<Row> m_rows;
    bool m_english{false};
    bool m_formatting{false};
};

}
