#pragma once

#include <QList>
#include <QPointer>
#include <QString>

#include "models/row_list_model.h"

namespace Zalos::Core::Network {

class ZaloClient;
class BackupPlan : public Models::RowListModel {
    Q_OBJECT
    Q_PROPERTY(int step READ step NOTIFY changed FINAL)
    Q_PROPERTY(bool anyPicked READ anyPicked NOTIFY changed FINAL)
    Q_PROPERTY(bool messagesPicked READ messagesPicked NOTIFY changed FINAL)
    Q_PROPERTY(bool toPc READ toPc WRITE setToPc NOTIFY changed FINAL)
    Q_PROPERTY(bool running READ running NOTIFY changed FINAL)
    Q_PROPERTY(bool done READ done NOTIFY changed FINAL)
    Q_PROPERTY(bool canContinue READ canContinue NOTIFY changed FINAL)
    Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY changed FINAL)
    Q_PROPERTY(QString stepText READ stepText NOTIFY changed FINAL)
    Q_PROPERTY(QString continueText READ continueText NOTIFY changed FINAL)
    Q_PROPERTY(QString totalSize READ totalSize NOTIFY changed FINAL)
    Q_PROPERTY(QString pickedNames READ pickedNames NOTIFY changed FINAL)
    Q_PROPERTY(QString resultText READ resultText NOTIFY changed FINAL)

public:
    explicit BackupPlan(QObject* parent = nullptr);

    int step() const { return m_step; }
    bool anyPicked() const { return m_picked != 0; }
    bool messagesPicked() const { return isPicked(0); }
    bool toPc() const { return m_wantsPc && messagesPicked(); }
    void setToPc(bool toPc);
    bool running() const { return m_phase == Phase::Running; }
    bool done() const { return m_phase == Phase::Done; }
    bool canContinue() const;
    bool canGoBack() const { return m_step > 1 && !running() && !done(); }
    QString stepText() const;
    QString continueText() const;
    QString totalSize() const { return sizeText(m_picked); }
    QString pickedNames() const;
    QString resultText() const { return m_resultText; }

    Q_INVOKABLE void restart();
    Q_INVOKABLE void pick(int row, bool picked);
    Q_INVOKABLE bool advance();
    Q_INVOKABLE void goBack();
    Q_INVOKABLE void begin();
    Q_INVOKABLE void exportTo(const QString& path);
    Q_INVOKABLE QString suggestedFile() const;

signals:
    void changed();

private:
    enum class Phase { Idle, Running, Done, Failed };
    struct Row {
        QString id;
        QString glyph;
        QString label;
        QString caption;
        bool picked{true};
    };

    int rowTotal() const override { return int(m_rows.size()); }
    const void* rowAt(int row) const override { return &m_rows.at(row); }
    std::span<const Models::RowColumn> columns() const override;
    bool isPicked(int row) const { return (m_picked >> row) & 1U; }
    QString sizeText(unsigned kinds) const;
    void goTo(int step);
    void refresh();
    void finish(bool ok, const QString& message);

    QPointer<ZaloClient> m_client;
    QList<Row> m_rows;
    QString m_resultText;
    Phase m_phase{Phase::Idle};
    unsigned m_picked{0};
    int m_step{1};
    bool m_wantsPc{false};
};

}
