#pragma once

#include <QtQml/qqmlregistration.h>

#include <QAbstractListModel>
#include <QTimer>
#include <QVariantList>
#include <QVector>

#include <functional>
#include <utility>

#include "base/stop_flag.h"
#include "row_list_model.h"

namespace Zalos::Core::Models {

class MessageSearchModel : public RowListModel {
    Q_OBJECT
    QML_ANONYMOUS

public:
    struct Hit {
        QString msgId;
        QString convId;
        QString convName;
        QString avatar;
        bool isGroup{false};
        QString senderName;
        QString text;
        qint64 ts{0};
        QVariantList memberAvatars;
        int memberCount{0};
    };
    enum Roles { MsgIdRole = Qt::UserRole + 1, ConvIdRole, ConvNameRole, AvatarRole, IsGroupRole, SenderNameRole,
                 TextRole, TsRole, MemberAvatarsRole, MemberCountRole };

    using Provider = std::function<QVector<Hit>(const QString& query)>;
    using AsyncProvider = std::function<void(const QString& query, const StopFlag& stop, std::function<void(QVector<Hit>)> done)>;
    struct Async {};
    explicit MessageSearchModel(Provider provider, QObject* parent = nullptr, int minLength = 2);
    MessageSearchModel(Async, AsyncProvider provider, QObject* parent = nullptr, int minLength = 2);

    void setQuery(const QString& query);
    Q_INVOKABLE void clear();
    QVariantMap firstHitSummary() const;
    void runNow();
    void setGroupPicture(std::function<void(Hit&)> fill) { m_groupPicture = std::move(fill); }
    void setMemberAvatars(const QString& convId, const QVariantList& members);

private:
    int rowTotal() const override { return int(m_hits.size()); }
    const void* rowAt(int row) const override { return &m_hits.at(row); }
    std::span<const RowColumn> columns() const override;

    void run(std::function<void()> onDone = {});
    void apply(QVector<Hit>&& hits);
    AsyncProvider m_provider;
    std::function<void(Hit&)> m_groupPicture;
    QVector<Hit> m_hits;
    QString m_query;
    QTimer m_debounce;
    StopSource m_running;
    quint64 m_generation{0};
    int m_minLength{2};
};

}
