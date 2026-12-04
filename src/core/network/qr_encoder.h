#pragma once

#include <QByteArray>
#include <cstdint>
#include <optional>
#include <vector>

namespace Zalos::Core::Network::QrEncoder {

struct Matrix {
    int size = 0;
    std::vector<uint8_t> modules;
};

std::optional<Matrix> encodeBytes(const QByteArray& data);

}
