#include "message_removal.h"

namespace Zalos::Core::Network {

MessageRemoval::MessageRemoval(Hooks hooks, QObject* parent) : SessionService(hooks, parent) {}

void MessageRemoval::reset() {
    dropPendingReplies();
}

}
