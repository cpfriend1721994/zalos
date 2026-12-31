#include "confirm_service.h"

#include <utility>

namespace Zalos::Core::Platform {

void ConfirmService::ask(ConfirmRequest request, Action onAccepted) {
    dismiss();
    m_request = std::move(request);
    m_onAccepted = std::move(onAccepted);
    emit requested();
}

void ConfirmService::accept() {
    if (const Action action = std::exchange(m_onAccepted, {})) action();
}

void ConfirmService::dismiss() {
    if (!std::exchange(m_onAccepted, {})) return;
    emit dismissed();
}

}
