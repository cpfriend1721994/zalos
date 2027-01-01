#pragma once

#include <QtQml/qqmlregistration.h>

#include <QJsonValue>
#include <QObject>
#include <QPointer>
#include <QString>

#include <type_traits>
#include <utility>

#include "service_hooks.h"

namespace Zalos::Core::Network {

class SessionService : public QObject {
    Q_OBJECT
    QML_ANONYMOUS

public:
    virtual void reset() {}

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
    void failNotice(const QString& vi, const QString& en, const QString& error, int code = 0) const {
        notice(t(vi, en) + err(error, code));
    }

    void dropPendingReplies() { ++m_epoch; }
    template <typename Reply>
    auto whileCurrent(Reply reply) const {
        return [self = QPointer<const SessionService>(this), epoch = m_epoch, reply = std::move(reply)](const auto&... args) {
            if (self && self->m_epoch == epoch) reply(args...);
        };
    }
    template <typename Done>
    auto orFail(const QString& vi, const QString& en, Done done) const {
        return whileCurrent([this, vi, en, done = std::move(done)](bool ok, const QJsonValue& data, const QString& error, int code) {
            if (!ok) failNotice(vi, en, error, code);
            else if constexpr (std::is_invocable_v<const Done&>) done();
            else done(data);
        });
    }

private:
    ServiceHooks m_service;
    quint64 m_epoch{0};
};

}
