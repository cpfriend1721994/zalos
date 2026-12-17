#include "message_search_model.h"

#include <QEventLoop>

namespace Zalos::Core::Models {

MessageSearchModel::MessageSearchModel(Provider provider, QObject* parent, int minLength)
    : MessageSearchModel(Async{},
                         [provider = std::move(provider)](const QString& query, std::function<void(QVector<Hit>)> done) {
                             done(provider(query));
                         },
                         parent, minLength) {}

MessageSearchModel::MessageSearchModel(Async, AsyncProvider provider, QObject* parent, int minLength)
    : QAbstractListModel(parent), m_provider(std::move(provider)), m_minLength(qMax(1, minLength)) {
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(250);
    connect(&m_debounce, &QTimer::timeout, this, [this]() { run(); });
}

int MessageSearchModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : int(m_hits.size());
}

QVariant MessageSearchModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= m_hits.size()) return {};
    const Hit& h = m_hits.at(index.row());
    switch (role) {
    case MsgIdRole: return h.msgId;
    case ConvIdRole: return h.convId;
    case ConvNameRole: return h.convName;
    case AvatarRole: return h.avatar;
    case IsGroupRole: return h.isGroup;
    case SenderNameRole: return h.senderName;
    case TextRole: return h.text;
    case TsRole: return h.ts;
    default: return {};
    }
}

QHash<int, QByteArray> MessageSearchModel::roleNames() const {
    static const QHash<int, QByteArray> kRoles{
        {MsgIdRole, "msgId"}, {ConvIdRole, "convId"}, {ConvNameRole, "convName"}, {AvatarRole, "avatar"},
        {IsGroupRole, "isGroup"}, {SenderNameRole, "senderName"}, {TextRole, "text"}, {TsRole, "ts"}};
    return kRoles;
}

void MessageSearchModel::setQuery(const QString& query) {
    m_query = query.trimmed();
    ++m_generation;
    if (m_query.size() < m_minLength) {
        m_debounce.stop();
        clear();
        return;
    }
    m_debounce.start();
}

void MessageSearchModel::clear() {
    ++m_generation;
    if (m_hits.isEmpty()) return;
    beginResetModel();
    m_hits.clear();
    endResetModel();
    emit countChanged();
}

void MessageSearchModel::runNow() {
    m_debounce.stop();
    bool finished = false;
    QEventLoop loop;
    run([&finished, &loop]() {
        finished = true;
        loop.quit();
    });
    if (!finished) loop.exec();
}

void MessageSearchModel::run(std::function<void()> onDone) {
    const quint64 generation = ++m_generation;
    if (!m_provider || m_query.size() < m_minLength) {
        apply({});
        if (onDone) onDone();
        return;
    }
    m_provider(m_query, [this, generation, onDone](QVector<Hit> hits) {
        if (generation == m_generation) apply(std::move(hits));
        if (onDone) onDone();
    });
}

void MessageSearchModel::apply(QVector<Hit>&& hits) {
    beginResetModel();
    m_hits = std::move(hits);
    endResetModel();
    emit countChanged();
}

QVariantMap MessageSearchModel::firstHitSummary() const {
    if (m_hits.isEmpty()) return {};
    const Hit& h = m_hits.constFirst();
    return QVariantMap{{QStringLiteral("convId"), h.convId},
                       {QStringLiteral("convName"), h.convName},
                       {QStringLiteral("avatar"), h.avatar},
                       {QStringLiteral("isGroup"), h.isGroup}};
}

}
