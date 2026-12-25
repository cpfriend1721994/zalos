#pragma once

#include <QPair>
#include <QSet>
#include <QVariantList>

#include <functional>

#include "session_service.h"

namespace Zalos::Core::Network {

class BlockedUsers : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS

public:
    struct Hooks : ServiceHooks {
        std::function<QString()> myUid;
        std::function<QPair<QString, QString>(const QString& uid)> person;
        std::function<void(const QString& uid, const QString& name, const QString& avatar)> rememberPerson;
    };

    explicit BlockedUsers(Hooks hooks, QObject* parent = nullptr);

    bool contains(const QString& uid) const { return m_ids.contains(uid); }
    bool note(const QString& uid, bool blocked);
    QVariantList list() const { return m_list; }
    void refresh();
    void reset();

    Q_INVOKABLE void block(const QString& uid);
    Q_INVOKABLE void unblock(const QString& uid);

signals:
    void userChanged(const QString& uid, bool blocked);
    void idsReplaced();
    void listChanged();

private:
    void setBlocked(const QString& uid, bool block);
    void applyLocal(const QString& uid, bool blocked);
    void fetchPage(int page, quint64 gen);

    Hooks m_hooks;
    QSet<QString> m_ids;
    QVariantList m_list;
    quint64 m_fetchGen{0};
    QVariantList m_pending;
    QSet<QString> m_pendingIds;
};

}
