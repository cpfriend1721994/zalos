#include "message_search_model.h"

#include <QEventLoop>

namespace Zalos::Core::Models {

MessageSearchModel::MessageSearchModel(Provider provider, QObject* parent, int minLength)
    : MessageSearchModel(Async{},
                         [provider = std::move(provider)](const QString& query, const StopFlag&, std::function<void(QVector<Hit>)> done) {
                             done(provider(query));
                         },
                         parent, minLength) {}

MessageSearchModel::MessageSearchModel(Async, AsyncProvider provider, QObject* parent, int minLength)
    : RowListModel(parent), m_provider(std::move(provider)), m_minLength(qMax(1, minLength)) {
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(250);
    connect(&m_debounce, &QTimer::timeout, this, [this]() { run(); });
}

std::span<const RowColumn> MessageSearchModel::columns() const {
    static constexpr RowColumn kColumns[] = {
        column<&Hit::msgId>("msgId"),
        column<&Hit::convId>("convId"),
        column<&Hit::convName>("convName"),
        column<&Hit::avatar>("avatar"),
        column<&Hit::isGroup>("isGroup"),
        column<&Hit::senderName>("senderName"),
        column<&Hit::text>("text"),
        column<&Hit::ts>("ts"),
        column<&Hit::memberAvatars>("memberAvatars"),
        column<&Hit::memberCount>("memberCount"),
    };
    return kColumns;
}

void MessageSearchModel::setQuery(const QString& query) {
    m_query = query.trimmed();
    ++m_generation;
    m_running.stop();
    if (m_query.size() < m_minLength) {
        m_debounce.stop();
        clear();
        return;
    }
    m_debounce.start();
}

void MessageSearchModel::clear() {
    ++m_generation;
    m_running.stop();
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
    m_provider(m_query, m_running.renew(), [this, generation, onDone](QVector<Hit> hits) {
        if (generation == m_generation) apply(std::move(hits));
        if (onDone) onDone();
    });
}

void MessageSearchModel::apply(QVector<Hit>&& hits) {
    if (m_groupPicture) {
        for (Hit& hit : hits) {
            if (hit.isGroup) m_groupPicture(hit);
        }
    }
    beginResetModel();
    m_hits = std::move(hits);
    endResetModel();
    emit countChanged();
}

void MessageSearchModel::setMemberAvatars(const QString& convId, const QVariantList& members) {
    for (int row = 0; row < m_hits.size(); ++row) {
        const Hit& hit = m_hits.at(row);
        if (hit.convId != convId || !hit.isGroup || !hit.avatar.isEmpty() || hit.memberAvatars == members) continue;
        m_hits[row].memberAvatars = members;
        emit dataChanged(index(row), index(row), {MemberAvatarsRole});
    }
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
