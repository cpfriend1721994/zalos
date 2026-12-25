#include "people_finder.h"

namespace Zalos::Core::Network {

PeopleFinder::PeopleFinder(Hooks hooks, QObject* parent) : SessionService(hooks, parent) {}

void PeopleFinder::reset() {
    dropPendingReplies();
}

}
