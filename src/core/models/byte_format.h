#pragma once

#include <QString>

namespace Zalos::Core::Models {

inline QString formatByteCount(double bytes) {
    if (bytes < 1024.0) return QString::number(qint64(bytes)) + QStringLiteral(" B");
    if (bytes < 1048576.0) return QString::number(bytes / 1024.0, 'f', 1) + QStringLiteral(" KB");
    if (bytes < 1073741824.0) return QString::number(bytes / 1048576.0, 'f', 1) + QStringLiteral(" MB");
    return QString::number(bytes / 1073741824.0, 'f', 2) + QStringLiteral(" GB");
}

}
