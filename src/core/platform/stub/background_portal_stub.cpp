#include "platform/background_portal.h"

namespace Zalos::Core::Platform {

void BackgroundPortal::clearRequest() {
    m_requestPath.clear();
}

void BackgroundPortal::cancel() {
    clearRequest();
}

void BackgroundPortal::send(bool, const QString&) {
    emit finished(Result::Failed, false);
}

void BackgroundPortal::onResponse(uint, const QVariantMap&) {
    clearRequest();
}

}
