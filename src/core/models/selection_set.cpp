#include "selection_set.h"

#include <utility>

namespace Zalos::Core::Models {

SelectionSet::SelectionSet(QObject* parent) : QObject(parent) {}

void SelectionSet::setMaxCount(int maxCount) {
    const int clamped = maxCount < 0 ? 0 : maxCount;
    if (m_maxCount == clamped) return;
    m_maxCount = clamped;
    emit maxCountChanged();
}

bool SelectionSet::contains(const QString& id) const {
    return !id.isEmpty() && m_ids.contains(id);
}

bool SelectionSet::toggle(const QString& id) {
    if (id.isEmpty()) return false;
    if (m_ids.erase(id) > 0) {
        emit changed();
        return true;
    }
    if (m_maxCount > 0 && static_cast<int>(m_ids.size()) >= m_maxCount) return false;
    m_ids.insert(id);
    emit changed();
    return true;
}

bool SelectionSet::add(const QString& id) {
    if (id.isEmpty() || m_ids.contains(id)) return false;
    if (m_maxCount > 0 && static_cast<int>(m_ids.size()) >= m_maxCount) return false;
    m_ids.insert(id);
    emit changed();
    return true;
}

bool SelectionSet::addAll(const QStringList& ids) {
    bool inserted = false;
    bool complete = true;
    for (const QString& id : ids) {
        if (id.isEmpty() || m_ids.contains(id)) continue;
        if (m_maxCount > 0 && static_cast<int>(m_ids.size()) >= m_maxCount) {
            complete = false;
            break;
        }
        m_ids.insert(id);
        inserted = true;
    }
    if (inserted) emit changed();
    return complete;
}

bool SelectionSet::remove(const QString& id) {
    if (id.isEmpty() || m_ids.erase(id) == 0) return false;
    emit changed();
    return true;
}

void SelectionSet::clear() {
    if (m_ids.empty()) return;
    m_ids.clear();
    emit changed();
}

void SelectionSet::replace(const QStringList& ids) {
    StringSet next;
    next.reserve(static_cast<size_t>(ids.size()));
    for (const QString& id : ids) {
        if (id.isEmpty()) continue;
        if (m_maxCount > 0 && static_cast<int>(next.size()) >= m_maxCount && !next.contains(id)) break;
        next.insert(id);
    }
    if (next == m_ids) return;
    m_ids = std::move(next);
    emit changed();
}

QStringList SelectionSet::ids() const {
    QStringList out;
    out.reserve(static_cast<qsizetype>(m_ids.size()));
    for (const QString& id : m_ids) out.append(id);
    return out;
}

}
