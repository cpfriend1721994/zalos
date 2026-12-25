#include "user_profile.h"

namespace Zalos::Core::Network {

UserProfile::UserProfile(Hooks hooks, QObject* parent) : SessionService(hooks, parent) {}

void UserProfile::reset() {
    dropPendingReplies();
}

}
