#pragma once

#include <ankerl/unordered_dense.h>

#include <QByteArray>
#include <QHashFunctions>
#include <QString>
#include <QStringView>
#include <functional>
#include <type_traits>
#include <utility>

namespace Zalos::Core::Models {

struct QStringHash {
    using is_avalanching = void;
    using is_transparent = void;

    [[nodiscard]] size_t operator()(const QString& key) const noexcept {
        return qHash(key);
    }

    [[nodiscard]] size_t operator()(QStringView key) const noexcept {
        return qHash(key);
    }
};

struct QByteArrayHash {
    using is_avalanching = void;

    [[nodiscard]] size_t operator()(const QByteArray& key) const noexcept {
        return qHash(key);
    }
};

template <typename Key, typename Value, typename Hash = ankerl::unordered_dense::hash<Key>,
          typename KeyEqual = std::equal_to<>>
using DenseMap = ankerl::unordered_dense::map<Key, Value, Hash, KeyEqual>;

template <typename Key, typename Hash = ankerl::unordered_dense::hash<Key>,
          typename KeyEqual = std::equal_to<>>
using DenseSet = ankerl::unordered_dense::set<Key, Hash, KeyEqual>;

template <typename Value>
using StringMap = ankerl::unordered_dense::map<QString, Value, QStringHash, std::equal_to<>>;

using StringSet = ankerl::unordered_dense::set<QString, QStringHash, std::equal_to<>>;

template <typename Value>
using ByteArrayMap = ankerl::unordered_dense::map<QByteArray, Value, QByteArrayHash, std::equal_to<>>;

using ByteArraySet = ankerl::unordered_dense::set<QByteArray, QByteArrayHash, std::equal_to<>>;

template <typename Map, typename Key, typename Fallback>
[[nodiscard]] inline typename Map::mapped_type denseValue(const Map& map, const Key& key, Fallback&& fallback) {
    const auto it = map.find(key);
    return it != map.end() ? it->second : typename Map::mapped_type(std::forward<Fallback>(fallback));
}

template <typename Map, typename Key>
[[nodiscard]] inline typename Map::mapped_type denseValue(const Map& map, const Key& key) {
    const auto it = map.find(key);
    return it != map.end() ? it->second : typename Map::mapped_type{};
}

}
