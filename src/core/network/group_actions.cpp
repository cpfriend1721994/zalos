#include "group_actions.h"

namespace Zalos::Core::Network {

GroupActions::GroupActions(Hooks hooks, QObject* parent) : SessionService(hooks, parent) {}

void GroupActions::reset() {
    dropPendingReplies();
}

}
