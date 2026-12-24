#pragma once

namespace Zalos::Core::Network::Timeouts {

inline constexpr int kRequestMs = 15000;
inline constexpr int kPongWatchdogMs = 15000;
inline constexpr int kNetworkChangePongMs = 5000;
inline constexpr int kMediaTransferMs = 45000;
inline constexpr int kAvatarTransferMs = 30000;
inline constexpr int kWsHealthyResetMs = 10000;

}
