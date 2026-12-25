#include "qr_login.h"

namespace Zalos::Core::Network {

QrLogin::QrLogin(Hooks hooks, QObject* parent) : SessionService(hooks, parent) {}

void QrLogin::reset() {
    dropPendingReplies();
}

}
