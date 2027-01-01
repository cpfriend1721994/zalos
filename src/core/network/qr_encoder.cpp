#include "qr_encoder.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <utility>

namespace Zalos::Core::Network::QrEncoder {
namespace {

constexpr int kMaxVersion = 40;
constexpr int kMaskCount = 8;
constexpr int kFormatBitsEccM = 0;
constexpr int kFormatBitsEccH = 2;
constexpr int kReedSolomonPoly = 0x11D;
constexpr int kFormatGenerator = 0x537;
constexpr int kFormatMask = 0x5412;
constexpr int kVersionGenerator = 0x1F25;

constexpr std::array<uint8_t, 41> kEccPerBlock{
    0, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26, 30, 22, 22, 24, 24,
    28, 28, 26, 26, 26, 26, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28};

constexpr std::array<uint8_t, 41> kBlockCount{
    0, 1, 1, 1, 2, 2, 4, 4, 4, 5, 5, 5, 8, 9, 9, 10,
    10, 11, 13, 14, 16, 17, 17, 18, 20, 21, 23, 25, 26, 28, 29, 31,
    33, 35, 37, 38, 40, 43, 45, 47, 49};

constexpr std::array<uint8_t, 41> kEccPerBlockH{
    0, 17, 28, 22, 16, 22, 28, 26, 26, 24, 28, 24, 28, 22, 24, 24,
    30, 28, 28, 26, 28, 30, 24, 30, 30, 30, 30, 30, 30, 30, 30, 30,
    30, 30, 30, 30, 30, 30, 30, 30, 30};

constexpr std::array<uint8_t, 41> kBlockCountH{
    0, 1, 1, 2, 4, 4, 4, 5, 6, 8, 8, 11, 11, 16, 16, 18,
    16, 19, 21, 25, 25, 25, 34, 30, 32, 35, 37, 40, 42, 45, 48, 51,
    54, 57, 60, 63, 66, 70, 74, 77, 81};

static_assert(kEccPerBlock.size() == kMaxVersion + 1);
static_assert(kBlockCount.size() == kMaxVersion + 1);
static_assert(kEccPerBlockH.size() == kMaxVersion + 1);
static_assert(kBlockCountH.size() == kMaxVersion + 1);

int eccPerBlock(int version, Ecc ecc)
{
    return ecc == Ecc::High ? kEccPerBlockH[version] : kEccPerBlock[version];
}

int blockCountFor(int version, Ecc ecc)
{
    return ecc == Ecc::High ? kBlockCountH[version] : kBlockCount[version];
}

int formatBitsFor(Ecc ecc)
{
    return ecc == Ecc::High ? kFormatBitsEccH : kFormatBitsEccM;
}

int rawCodewords(int version)
{
    int modules = (16 * version + 128) * version + 64;
    if (version >= 2) {
        const int align = version / 7 + 2;
        modules -= (25 * align - 10) * align - 55;
        if (version >= 7)
            modules -= 36;
    }
    return modules / 8;
}

int dataCodewords(int version, Ecc ecc)
{
    return rawCodewords(version) - blockCountFor(version, ecc) * eccPerBlock(version, ecc);
}

int countBits(int version)
{
    return version <= 9 ? 8 : 16;
}

uint8_t gfMultiply(uint8_t x, uint8_t y)
{
    int z = 0;
    for (int i = 7; i >= 0; --i) {
        z = (z << 1) ^ ((z >> 7) * kReedSolomonPoly);
        z ^= ((y >> i) & 1) * x;
    }
    return static_cast<uint8_t>(z);
}

std::vector<uint8_t> reedSolomonDivisor(int degree)
{
    std::vector<uint8_t> result(static_cast<size_t>(degree), 0);
    result.back() = 1;
    uint8_t root = 1;
    for (int i = 0; i < degree; ++i) {
        for (size_t j = 0; j < result.size(); ++j) {
            result[j] = gfMultiply(result[j], root);
            if (j + 1 < result.size())
                result[j] = static_cast<uint8_t>(result[j] ^ result[j + 1]);
        }
        root = gfMultiply(root, 2);
    }
    return result;
}

std::vector<uint8_t> reedSolomonRemainder(const std::vector<uint8_t>& data, const std::vector<uint8_t>& divisor)
{
    std::vector<uint8_t> rem(divisor.size(), 0);
    for (uint8_t byte : data) {
        const uint8_t factor = static_cast<uint8_t>(byte ^ rem.front());
        rem.erase(rem.begin());
        rem.push_back(0);
        for (size_t i = 0; i < divisor.size(); ++i)
            rem[i] = static_cast<uint8_t>(rem[i] ^ gfMultiply(divisor[i], factor));
    }
    return rem;
}

void appendBits(std::vector<uint8_t>& bits, uint32_t value, int count)
{
    for (int i = count - 1; i >= 0; --i)
        bits.push_back(static_cast<uint8_t>((value >> i) & 1U));
}

int selectVersion(size_t byteCount, Ecc ecc)
{
    for (int version = 1; version <= kMaxVersion; ++version) {
        const size_t used = 4 + static_cast<size_t>(countBits(version)) + 8 * byteCount;
        if (used <= static_cast<size_t>(dataCodewords(version, ecc) * 8))
            return version;
    }
    return 0;
}

std::vector<uint8_t> makeDataCodewords(const QByteArray& data, int version, Ecc ecc)
{
    const int capacityBits = dataCodewords(version, ecc) * 8;
    std::vector<uint8_t> bits;
    appendBits(bits, 0x4, 4);
    appendBits(bits, static_cast<uint32_t>(data.size()), countBits(version));
    for (char c : data)
        appendBits(bits, static_cast<uint8_t>(c), 8);
    const int terminator = std::min(4, capacityBits - static_cast<int>(bits.size()));
    bits.insert(bits.end(), static_cast<size_t>(terminator), uint8_t{0});
    bits.resize((bits.size() + 7) / 8 * 8, 0);

    std::vector<uint8_t> bytes;
    bytes.reserve(bits.size() / 8);
    for (size_t i = 0; i < bits.size(); i += 8) {
        uint8_t byte = 0;
        for (size_t k = 0; k < 8; ++k)
            byte = static_cast<uint8_t>((byte << 1) | bits[i + k]);
        bytes.push_back(byte);
    }
    uint8_t pad = 0xEC;
    while (static_cast<int>(bytes.size()) < dataCodewords(version, ecc)) {
        bytes.push_back(pad);
        pad = pad == 0xEC ? 0x11 : 0xEC;
    }
    return bytes;
}

std::vector<uint8_t> interleaveWithEcc(const std::vector<uint8_t>& data, int version, Ecc ecc)
{
    const int blockCount = blockCountFor(version, ecc);
    const int eccLen = eccPerBlock(version, ecc);
    const int raw = rawCodewords(version);
    const int shortLen = raw / blockCount;
    const int shortBlocks = blockCount - raw % blockCount;
    const auto divisor = reedSolomonDivisor(eccLen);

    std::vector<std::vector<uint8_t>> dataBlocks;
    std::vector<std::vector<uint8_t>> eccBlocks;
    size_t offset = 0;
    for (int i = 0; i < blockCount; ++i) {
        const size_t len = static_cast<size_t>(shortLen - eccLen + (i < shortBlocks ? 0 : 1));
        std::vector<uint8_t> block(data.begin() + static_cast<std::ptrdiff_t>(offset),
                                   data.begin() + static_cast<std::ptrdiff_t>(offset + len));
        offset += len;
        eccBlocks.push_back(reedSolomonRemainder(block, divisor));
        dataBlocks.push_back(std::move(block));
    }

    std::vector<uint8_t> out;
    out.reserve(static_cast<size_t>(raw));
    size_t maxLen = 0;
    for (const auto& block : dataBlocks)
        maxLen = std::max(maxLen, block.size());
    for (size_t i = 0; i < maxLen; ++i)
        for (const auto& block : dataBlocks)
            if (i < block.size())
                out.push_back(block[i]);
    for (int i = 0; i < eccLen; ++i)
        for (const auto& block : eccBlocks)
            out.push_back(block[static_cast<size_t>(i)]);
    return out;
}

struct Grid {
    int size = 0;
    std::vector<uint8_t> dark;
    std::vector<uint8_t> fn;

    explicit Grid(int n)
        : size(n)
        , dark(static_cast<size_t>(n * n), 0)
        , fn(static_cast<size_t>(n * n), 0)
    {
    }

    size_t index(int x, int y) const
    {
        return static_cast<size_t>(y * size + x);
    }

    bool isFunction(int x, int y) const
    {
        return fn[index(x, y)] != 0;
    }

    void setFunction(int x, int y, bool value)
    {
        dark[index(x, y)] = value ? 1 : 0;
        fn[index(x, y)] = 1;
    }
};

std::vector<int> alignmentPositions(int version, int size)
{
    std::vector<int> positions;
    if (version == 1)
        return positions;
    const int align = version / 7 + 2;
    const int step = version == 32 ? 26 : (version * 4 + align * 2 + 1) / (align * 2 - 2) * 2;
    int pos = size - 7;
    for (int i = 0; i < align - 1; ++i) {
        positions.push_back(pos);
        pos -= step;
    }
    positions.push_back(6);
    std::sort(positions.begin(), positions.end());
    return positions;
}

void drawFormat(Grid& g, int mask, Ecc ecc)
{
    const int data = (formatBitsFor(ecc) << 3) | mask;
    int rem = data;
    for (int i = 0; i < 10; ++i)
        rem = (rem << 1) ^ ((rem >> 9) * kFormatGenerator);
    const int bits = ((data << 10) | rem) ^ kFormatMask;
    const auto bit = [bits](int i) { return ((bits >> i) & 1) != 0; };
    const int n = g.size;

    for (int i = 0; i < 6; ++i)
        g.setFunction(8, i, bit(i));
    g.setFunction(8, 7, bit(6));
    g.setFunction(8, 8, bit(7));
    g.setFunction(7, 8, bit(8));
    for (int i = 9; i < 15; ++i)
        g.setFunction(14 - i, 8, bit(i));
    for (int i = 0; i < 8; ++i)
        g.setFunction(n - 1 - i, 8, bit(i));
    for (int i = 8; i < 15; ++i)
        g.setFunction(8, n - 15 + i, bit(i));
    g.setFunction(8, n - 8, true);
}

void drawVersion(Grid& g, int version)
{
    if (version < 7)
        return;
    int rem = version;
    for (int i = 0; i < 12; ++i)
        rem = (rem << 1) ^ ((rem >> 11) * kVersionGenerator);
    const int bits = (version << 12) | rem;
    const int n = g.size;
    for (int i = 0; i < 18; ++i) {
        const bool value = ((bits >> i) & 1) != 0;
        const int a = n - 11 + i % 3;
        const int b = i / 3;
        g.setFunction(a, b, value);
        g.setFunction(b, a, value);
    }
}

Grid makeFunctionGrid(int version)
{
    const int n = version * 4 + 17;
    Grid g(n);

    for (int i = 8; i < n - 8; ++i) {
        g.setFunction(6, i, i % 2 == 0);
        g.setFunction(i, 6, i % 2 == 0);
    }

    const std::array<std::array<int, 2>, 3> finderCenters{{{3, 3}, {n - 4, 3}, {3, n - 4}}};
    for (const auto& center : finderCenters) {
        for (int dy = -4; dy <= 4; ++dy) {
            for (int dx = -4; dx <= 4; ++dx) {
                const int x = center[0] + dx;
                const int y = center[1] + dy;
                if (x < 0 || y < 0 || x >= n || y >= n)
                    continue;
                const int dist = std::max(std::abs(dx), std::abs(dy));
                g.setFunction(x, y, dist != 2 && dist != 4);
            }
        }
    }

    const auto positions = alignmentPositions(version, n);
    const int last = static_cast<int>(positions.size()) - 1;
    for (int i = 0; i <= last; ++i) {
        for (int j = 0; j <= last; ++j) {
            if ((i == 0 && j == 0) || (i == 0 && j == last) || (i == last && j == 0))
                continue;
            const int cx = positions[static_cast<size_t>(i)];
            const int cy = positions[static_cast<size_t>(j)];
            for (int dy = -2; dy <= 2; ++dy)
                for (int dx = -2; dx <= 2; ++dx)
                    g.setFunction(cx + dx, cy + dy, std::max(std::abs(dx), std::abs(dy)) != 1);
        }
    }

    drawFormat(g, 0, Ecc::Medium);
    drawVersion(g, version);
    return g;
}

void placeCodewords(Grid& g, const std::vector<uint8_t>& codewords)
{
    const int n = g.size;
    const size_t total = codewords.size() * 8;
    size_t index = 0;
    for (int right = n - 1; right >= 1; right -= 2) {
        if (right == 6)
            right = 5;
        for (int vert = 0; vert < n; ++vert) {
            for (int j = 0; j < 2; ++j) {
                const int x = right - j;
                const bool upward = ((right + 1) & 2) == 0;
                const int y = upward ? n - 1 - vert : vert;
                if (!g.isFunction(x, y) && index < total) {
                    const bool value = ((codewords[index >> 3] >> (7 - (index & 7))) & 1) != 0;
                    g.dark[g.index(x, y)] = value ? 1 : 0;
                    ++index;
                }
            }
        }
    }
}

bool maskApplies(int mask, int x, int y)
{
    switch (mask) {
    case 0:
        return (x + y) % 2 == 0;
    case 1:
        return y % 2 == 0;
    case 2:
        return x % 3 == 0;
    case 3:
        return (x + y) % 3 == 0;
    case 4:
        return (x / 3 + y / 2) % 2 == 0;
    case 5:
        return (x * y) % 2 + (x * y) % 3 == 0;
    case 6:
        return ((x * y) % 2 + (x * y) % 3) % 2 == 0;
    default:
        return ((x + y) % 2 + (x * y) % 3) % 2 == 0;
    }
}

template <typename Get>
int linePenalty(int n, Get get)
{
    int score = 0;
    int run = 1;
    for (int i = 1; i < n; ++i) {
        if (get(i) == get(i - 1)) {
            ++run;
            if (run == 5)
                score += 3;
            else if (run > 5)
                score += 1;
        } else {
            run = 1;
        }
    }

    const auto light = [&](int i) { return i < 0 || i >= n || !get(i); };
    constexpr std::array<bool, 7> pattern{true, false, true, true, true, false, true};
    for (int i = 0; i + 7 <= n; ++i) {
        bool match = true;
        for (int k = 0; k < 7 && match; ++k)
            match = get(i + k) == pattern[static_cast<size_t>(k)];
        if (!match)
            continue;
        bool before = true;
        bool after = true;
        for (int k = 1; k <= 4; ++k) {
            before = before && light(i - k);
            after = after && light(i + 6 + k);
        }
        if (before)
            score += 40;
        if (after)
            score += 40;
    }
    return score;
}

int penalty(const Grid& g)
{
    const int n = g.size;
    int score = 0;
    for (int y = 0; y < n; ++y)
        score += linePenalty(n, [&g, y](int x) { return g.dark[g.index(x, y)] != 0; });
    for (int x = 0; x < n; ++x)
        score += linePenalty(n, [&g, x](int y) { return g.dark[g.index(x, y)] != 0; });

    for (int y = 0; y + 1 < n; ++y) {
        for (int x = 0; x + 1 < n; ++x) {
            const bool c = g.dark[g.index(x, y)] != 0;
            if (c == (g.dark[g.index(x + 1, y)] != 0) && c == (g.dark[g.index(x, y + 1)] != 0)
                && c == (g.dark[g.index(x + 1, y + 1)] != 0))
                score += 3;
        }
    }

    int darkCount = 0;
    for (uint8_t module : g.dark)
        darkCount += module != 0 ? 1 : 0;
    const int total = n * n;
    const int steps = (std::abs(darkCount * 20 - total * 10) + total - 1) / total - 1;
    return score + steps * 10;
}

}

std::optional<Matrix> encodeBytes(const QByteArray& data, Ecc ecc)
{
    const int version = selectVersion(static_cast<size_t>(data.size()), ecc);
    if (version == 0)
        return std::nullopt;

    const auto codewords = interleaveWithEcc(makeDataCodewords(data, version, ecc), version, ecc);
    Grid base = makeFunctionGrid(version);
    placeCodewords(base, codewords);

    const int n = base.size;
    Grid best = base;
    int bestPenalty = std::numeric_limits<int>::max();
    for (int mask = 0; mask < kMaskCount; ++mask) {
        Grid candidate = base;
        for (int y = 0; y < n; ++y) {
            for (int x = 0; x < n; ++x) {
                const size_t i = candidate.index(x, y);
                if (!candidate.isFunction(x, y) && maskApplies(mask, x, y))
                    candidate.dark[i] ^= 1;
            }
        }
        drawFormat(candidate, mask, ecc);
        const int p = penalty(candidate);
        if (p < bestPenalty) {
            bestPenalty = p;
            best = std::move(candidate);
        }
    }

    Matrix out;
    out.size = n;
    out.modules = std::move(best.dark);
    return out;
}

}
