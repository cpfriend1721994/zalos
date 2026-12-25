#include "blocked_users.h"

namespace Zalos::Core::Network {

BlockedUsers::BlockedUsers(Hooks hooks, QObject* parent) : SessionService(hooks, parent) {}

void BlockedUsers::reset() {
    dropPendingReplies();
}

}
