#pragma once

#include <QList>
#include <QString>

namespace Zalos::Core::Platform {

struct LeftoverMount {
    QString path;
    quint32 connection{0};

    bool operator==(const LeftoverMount&) const = default;
};

class LeftoverMounts {
public:
    static constexpr int kCheckDelayMs = 30 * 1000;

    static QList<LeftoverMount> find(const QString& procRoot, const QString& ownAppDir);
    static int release(const QString& ownAppDir);
};

}
