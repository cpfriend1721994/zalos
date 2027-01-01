#pragma once

#include "platform/shortcut_portal.h"

#include <QByteArray>
#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <memory>

namespace Zalos::Core::Platform::Detail {

struct PortalShortcut {
    QString id;
    QVariantMap data;
};

using PortalShortcutList = QList<PortalShortcut>;

inline QDBusArgument& operator<<(QDBusArgument& arg, const PortalShortcut& shortcut) {
    arg.beginStructure();
    arg << shortcut.id << shortcut.data;
    arg.endStructure();
    return arg;
}

inline const QDBusArgument& operator>>(const QDBusArgument& arg, PortalShortcut& shortcut) {
    arg.beginStructure();
    arg >> shortcut.id >> shortcut.data;
    arg.endStructure();
    return arg;
}

}

Q_DECLARE_METATYPE(Zalos::Core::Platform::Detail::PortalShortcut)

namespace Zalos::Core::Platform {

class DbusShortcutPortal : public ShortcutPortal {
    Q_OBJECT

public:
    explicit DbusShortcutPortal(QObject* parent = nullptr);
    ~DbusShortcutPortal() override;

    static void registerTypes();
    static void setDesktopEntrySettleMsForTesting(int ms);

    void probe() override;
    void bind(const ShortcutRequest& request) override;
    bool configure() override;
    void release() override;

private slots:
    void onSessionCreated(uint response, const QVariantMap& results, const QDBusMessage& message);
    void onShortcutsBound(uint response, const QVariantMap& results, const QDBusMessage& message);
    void onActivated(const QDBusMessage& message);
    void onShortcutsChanged(const QDBusMessage& message);
    void onSessionClosed(const QDBusMessage& message);

private:
    bool connectBus();
    void closeBus();
    void registerApplication(const QString& appId);
    void createSession();
    void request(const QString& method, QVariantList arguments, QVariantMap options, const char* slot);
    bool takeResponse(const QDBusMessage& message);
    void forget();
    void fail(Outcome outcome);
    void onOwnerChanged(const QString& oldOwner, const QString& newOwner);
    bool ownsSession(const QDBusMessage& message) const;

    std::unique_ptr<QDBusServiceWatcher> m_watcher;
    QTimer m_patience;
    ShortcutRequest m_request;
    QString m_busName;
    QString m_requestPath;
    QByteArray m_requestSlot;
    QString m_sessionPath;
    quint64 m_attempt{0};
    uint m_version{0};
    int m_sessions{0};
    bool m_binding{false};
    bool m_registered{false};
    bool m_registering{false};
};

}
