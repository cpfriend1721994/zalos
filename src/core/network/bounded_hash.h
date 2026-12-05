#pragma once

#include <QHash>
#include <QList>

namespace Zalos::Core::Network {

constexpr int kMaxTrackedIds = 2000;

struct BoundedUnit {};

template <typename Key, typename T>
class BoundedHash {
public:
    using const_iterator = typename QHash<Key, T>::const_iterator;
    using iterator = typename QHash<Key, T>::iterator;

    qsizetype size() const { return m_map.size(); }
    bool isEmpty() const { return m_map.isEmpty(); }
    bool contains(const Key& key) const { return m_map.contains(key); }
    T value(const Key& key) const { return m_map.value(key); }
    T value(const Key& key, const T& fallback) const { return m_map.value(key, fallback); }
    QList<Key> keys() const { return m_order; }

    void insert(const Key& key, const T& mapped = T()) {
        if (m_map.contains(key)) {
            m_map.insert(key, mapped);
            return;
        }
        if (m_map.size() >= kMaxTrackedIds) removeOldest();
        m_map.insert(key, mapped);
        m_order.append(key);
    }

    T& operator[](const Key& key) {
        if (!m_map.contains(key)) insert(key);
        return m_map[key];
    }

    qsizetype remove(const Key& key) {
        if (!m_map.contains(key)) return 0;
        m_order.removeOne(key);
        return m_map.remove(key);
    }

    T take(const Key& key) {
        if (!m_map.contains(key)) return T();
        m_order.removeOne(key);
        return m_map.take(key);
    }

    void clear() {
        m_map.clear();
        m_order.clear();
    }

    void removeOldest() {
        if (m_order.isEmpty()) return;
        m_map.remove(m_order.takeFirst());
    }

    const_iterator constFind(const Key& key) const { return m_map.constFind(key); }
    iterator find(const Key& key) { return m_map.find(key); }
    const_iterator cbegin() const { return m_map.cbegin(); }
    const_iterator cend() const { return m_map.cend(); }
    const_iterator begin() const { return m_map.cbegin(); }
    const_iterator end() const { return m_map.cend(); }
    iterator begin() { return m_map.begin(); }
    iterator end() { return m_map.end(); }

private:
    QHash<Key, T> m_map;
    QList<Key> m_order;
};

template <typename Key>
using BoundedSet = BoundedHash<Key, BoundedUnit>;

}
