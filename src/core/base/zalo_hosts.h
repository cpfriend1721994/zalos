#pragma once

#include <QString>

namespace Zalos::Core {

inline constexpr QLatin1String kZaloMediaDomains[] = {
    QLatin1String("zdn.vn"),    QLatin1String("zadn.vn"),  QLatin1String("zaloapp.com"), QLatin1String("zalo.me"),
    QLatin1String("dlmd.me"),   QLatin1String("dlfl.vn"),  QLatin1String("dlfl.me"),     QLatin1String("dlfl.info"),
    QLatin1String("flchat.vn"), QLatin1String("pchat.vn"), QLatin1String("mdchat.me"),
};

inline bool isHostWithin(const QString& host, QLatin1String domain) {
    return host == domain || (host.endsWith(domain) && host.size() > domain.size()
                              && host.at(host.size() - domain.size() - 1) == QLatin1Char('.'));
}

inline bool isZaloMediaHost(const QString& rawHost) {
    const QString host = rawHost.toLower();
    for (const QLatin1String domain : kZaloMediaDomains) {
        if (isHostWithin(host, domain)) return true;
    }
    return false;
}

}
