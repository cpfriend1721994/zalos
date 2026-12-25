#include "shared_media.h"

namespace Zalos::Core::Network {

SharedMedia::SharedMedia(Hooks hooks, QObject* parent) : SessionService(hooks, parent) {}

void SharedMedia::reset() {
    dropPendingReplies();
}

}
