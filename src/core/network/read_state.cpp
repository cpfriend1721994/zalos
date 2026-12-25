#include "read_state.h"

namespace Zalos::Core::Network {

ReadState::ReadState(Hooks hooks, QObject* parent) : SessionService(hooks, parent) {}

void ReadState::reset() {
    dropPendingReplies();
}

}
