#pragma once

#include "session_service.h"

namespace Zalos::Core::Network {

class BlockedUsers : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS

public:
    struct Hooks : ServiceHooks {};

    explicit BlockedUsers(Hooks hooks, QObject* parent = nullptr);

    void reset();

private:
};

}
