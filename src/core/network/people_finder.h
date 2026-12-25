#pragma once

#include "session_service.h"

namespace Zalos::Core::Network {

class PeopleFinder : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS

public:
    struct Hooks : ServiceHooks {};

    explicit PeopleFinder(Hooks hooks, QObject* parent = nullptr);

    void reset();

private:
};

}
