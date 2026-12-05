// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include <QAbstractSocket>
#include <QHostAddress>
#include <QString>
#include <qtenvironmentvariables.h>

namespace zcall {

inline bool isPublicIPv4(const QString& host) {
    QHostAddress addr;
    if (!addr.setAddress(host) || addr.protocol() != QAbstractSocket::IPv4Protocol) return false;
    struct Net {
        quint32 base;
        int bits;
    };
    static constexpr Net kBlocked[] = {
        {0x00000000u, 8},  {0x0A000000u, 8},  {0x64400000u, 10}, {0x7F000000u, 8},
        {0xA9FE0000u, 16}, {0xAC100000u, 12}, {0xC0000000u, 24}, {0xC0A80000u, 16},
        {0xC6120000u, 15}, {0xE0000000u, 4},  {0xF0000000u, 4},
    };
    const quint32 value = addr.toIPv4Address();
    for (const Net& net : kBlocked) {
        const quint32 mask = ~quint32(0) << (32 - net.bits);
        if ((value & mask) == (net.base & mask)) return false;
    }
    return true;
}

inline bool isAllowedIPv6Relay(const QHostAddress& addr) {
    const Q_IPV6ADDR v6 = addr.toIPv6Address();
    bool mapped = v6[10] == 0xFF && v6[11] == 0xFF;
    for (int i = 0; i < 10 && mapped; ++i) mapped = v6[i] == 0;
    if (mapped) {
        const quint32 embedded = (quint32(v6[12]) << 24) | (quint32(v6[13]) << 16) | (quint32(v6[14]) << 8) | quint32(v6[15]);
        return isPublicIPv4(QHostAddress(embedded).toString());
    }
    bool unspecifiedOrLoopback = true;
    for (int i = 0; i < 15 && unspecifiedOrLoopback; ++i) unspecifiedOrLoopback = v6[i] == 0;
    if (unspecifiedOrLoopback && (v6[15] == 0 || v6[15] == 1)) return false;
    if (v6[0] == 0xFE && (v6[1] & 0xC0) == 0x80) return false;
    if ((v6[0] & 0xFE) == 0xFC) return false;
    if (v6[0] == 0xFF) return false;
    return true;
}

inline bool relayAddressAllowed(const QString& host) {
#ifdef ZCALL_TEST_HOOKS
    static const bool allowPrivate = qgetenv("ZCALL_TEST_ALLOW_PRIVATE_RELAYS") == "1";
    if (allowPrivate) return true;
#endif
    QHostAddress addr;
    if (!addr.setAddress(host)) return false;
    if (addr.protocol() == QAbstractSocket::IPv4Protocol) return isPublicIPv4(host);
    if (addr.protocol() == QAbstractSocket::IPv6Protocol) return isAllowedIPv6Relay(addr);
    return false;
}

}
