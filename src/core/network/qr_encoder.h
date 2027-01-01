#pragma once

#include <QByteArray>
#include <cstdint>
#include <optional>
#include <vector>

namespace Zalos::Core::Network::QrEncoder {

enum class Ecc { Medium, High };

struct Matrix {
    int size = 0;
    std::vector<uint8_t> modules;
};

std::optional<Matrix> encodeBytes(const QByteArray& data, Ecc ecc = Ecc::Medium);

}
