// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include <QByteArray>
#include <QHash>

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace zcall {

struct SrtpKeys {
    QByteArray enc;
    QByteArray auth;
    QByteArray salt;

    SrtpKeys() = default;
    SrtpKeys(const SrtpKeys&) = default;
    SrtpKeys(SrtpKeys&& other) noexcept
        : enc(std::move(other.enc)), auth(std::move(other.auth)), salt(std::move(other.salt)) {}
    SrtpKeys& operator=(const SrtpKeys& other);
    SrtpKeys& operator=(SrtpKeys&& other) noexcept;
    ~SrtpKeys();

    void wipe();
};

struct RtpView {
    uint16_t seq{0};
    uint32_t ssrc{0};
    int headerLen{0};
};

struct Unprotected {
    uint16_t seq{0};
    uint32_t ssrc{0};
    QByteArray payload;
};

QByteArray aesCmExpand(const QByteArray& key, const QByteArray& iv16, int n);
std::optional<SrtpKeys> sessionKeys(const QByteArray& master30);
std::vector<uint32_t> rocCandidates(uint32_t guessed);
std::optional<QByteArray> masterFromSessId(const QByteArray& sessIdUtf8);
QByteArray packetIv(const QByteArray& sessionSalt, uint32_t ssrc, uint16_t seq, uint32_t roc = 0);
std::optional<RtpView> parseRtp(const QByteArray& buf);
std::optional<Unprotected> unprotectRtp(const QByteArray& rtp, const SrtpKeys& keys, uint32_t roc = 0);
QByteArray protectRtp(const QByteArray& headerAndExt, const QByteArray& payload, const SrtpKeys& keys, uint16_t seq,
                      uint32_t ssrc, uint32_t roc = 0);
std::optional<Unprotected> unprotectRtpIndexZero(const QByteArray& rtp, const SrtpKeys& keys);
QByteArray protectRtpIndexZero(const QByteArray& headerAndExt, const QByteArray& payload, const SrtpKeys& keys,
                               uint32_t ssrc);

class IndexZeroStreams {
public:
    explicit IndexZeroStreams(SrtpKeys keys);
    std::optional<Unprotected> unprotect(const QByteArray& rtp);
    QByteArray protect(const QByteArray& headerAndExt, const QByteArray& payload, uint32_t ssrc);
    int cachedStreams() const { return int(m_keystreams.size()); }

    static constexpr int kMaxStreams = 64;
    static constexpr int kMinKeystream = 1504;

    ~IndexZeroStreams();

private:
    const QByteArray& keystream(uint32_t ssrc, int n);
    void wipeStreams();

    SrtpKeys m_keys;
    QHash<uint32_t, QByteArray> m_keystreams;
};

}
