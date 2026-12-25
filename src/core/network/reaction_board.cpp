#include "reaction_board.h"

namespace Zalos::Core::Network {

ReactionBoard::ReactionBoard(Hooks hooks, QObject* parent) : SessionService(hooks, parent) {}

void ReactionBoard::reset() {
    dropPendingReplies();
}

}
