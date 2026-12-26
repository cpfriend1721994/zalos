#pragma once

#include <QSet>
#include <QString>

namespace Zalos::Core::Network {

class InFlightKeys {
public:
    bool claim(const QString& key) {
        if (m_keys.contains(key)) return false;
        m_keys.insert(key);
        return true;
    }

    void release(const QString& key) { m_keys.remove(key); }

    bool contains(const QString& key) const { return m_keys.contains(key); }

    void clear() { m_keys.clear(); }

private:
    QSet<QString> m_keys;
};

}
