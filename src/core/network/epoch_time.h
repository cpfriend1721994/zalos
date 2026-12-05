#pragma once

#include <QtGlobal>

namespace Zalos::Core::Network {

inline qint64 epochMs(qint64 value) {
    constexpr qint64 kSecondsLimit = 100000000000LL;
    return value > 0 && value < kSecondsLimit ? value * 1000 : value;
}

}
