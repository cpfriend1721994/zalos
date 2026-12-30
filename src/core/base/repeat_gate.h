#pragma once

#include <QHash>
#include <QString>

namespace Zalos::Core {

class RepeatGate {
public:
    explicit RepeatGate(qint64 quietMs) : m_quietMs(quietMs) {}

    bool pass(const QString& key, qint64 nowMs) {
        m_last.removeIf([this, nowMs](const auto& entry) { return nowMs - entry.value() >= m_quietMs; });
        const bool fresh = !m_last.contains(key);
        m_last.insert(key, nowMs);
        return fresh;
    }
    int size() const { return int(m_last.size()); }

private:
    qint64 m_quietMs;
    QHash<QString, qint64> m_last;
};

}
