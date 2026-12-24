#pragma once

#include <QtQml/qqmlregistration.h>

#include <QObject>
#include <QString>

#include "service_hooks.h"

namespace Zalos::Core::Network {

class SessionService : public QObject {
    Q_OBJECT
    QML_ANONYMOUS

protected:
    SessionService(const ServiceHooks& hooks, QObject* parent) : QObject(parent), m_service(hooks) {}

    ZaloSession* session() const { return m_service.session ? m_service.session() : nullptr; }
    QString t(const QString& vi, const QString& en) const { return m_service.tr ? m_service.tr(vi, en) : vi; }
    QString err(const QString& error, int code) const {
        return m_service.friendlyError ? m_service.friendlyError(error, code) : error;
    }
    void notice(const QString& text) const {
        if (m_service.notice) m_service.notice(text);
    }

private:
    ServiceHooks m_service;
};

}
