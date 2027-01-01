#include "platform/linux/shortcut_portal_dbus.h"

#include "fs/file_utils.h"
#include "platform/desktop_entry.h"
#include "platform/portal_request.h"

#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QGuiApplication>
#include <QMetaType>

#include <algorithm>
#include <atomic>
#include <utility>

namespace Zalos::Core::Platform {

namespace {

const QString kShortcutService = QStringLiteral("org.freedesktop.portal.Desktop");
const QString kShortcutObject = QStringLiteral("/org/freedesktop/portal/desktop");
const QString kShortcutInterface = QStringLiteral("org.freedesktop.portal.GlobalShortcuts");
const QString kShortcutSessionInterface = QStringLiteral("org.freedesktop.portal.Session");
constexpr int kShortcutSessionWaitMs = 30000;
constexpr int kDesktopEntrySettleMs = 1000;
std::atomic<int> g_desktopEntrySettleMs{kDesktopEntrySettleMs};
std::atomic<quint64> g_shortcutSeq{0};

QDBusMessage shortcutCall(const QString& path, const QString& interface, const QString& method) {
    return QDBusMessage::createMethodCall(kShortcutService, path, interface, method);
}

void closeQuietly(const QString& busName, const QString& path, const QString& interface) {
    QDBusMessage call = shortcutCall(path, interface, QStringLiteral("Close"));
    call.setAutoStartService(false);
    QDBusConnection(busName).send(call);
}

QString shortcutDesktopId() {
    const QString id = QGuiApplication::desktopFileName();
    return id.isEmpty() ? QStringLiteral("zalos") : id;
}

const Detail::PortalShortcut* findShortcut(const Detail::PortalShortcutList& list, const QString& id) {
    const auto found = std::find_if(list.cbegin(), list.cend(), [&id](const Detail::PortalShortcut& item) { return item.id == id; });
    return found == list.cend() ? nullptr : &*found;
}

QString triggerText(const Detail::PortalShortcut& shortcut) {
    return shortcut.data.value(QStringLiteral("trigger_description")).toString().trimmed();
}

}

ShortcutPortal* ShortcutPortal::create(QObject* parent) {
    return new DbusShortcutPortal(parent);
}

DbusShortcutPortal::DbusShortcutPortal(QObject* parent) : ShortcutPortal(parent) {
    m_patience.setSingleShot(true);
    m_patience.setInterval(kShortcutSessionWaitMs);
    connect(&m_patience, &QTimer::timeout, this, [this]() { fail(Outcome::Unreachable); });
}

DbusShortcutPortal::~DbusShortcutPortal() {
    if (m_busName.isEmpty()) return;
    forget();
    m_watcher.reset();
    QDBusConnection::disconnectFromBus(m_busName);
}

void DbusShortcutPortal::setDesktopEntrySettleMsForTesting(int ms) {
    g_desktopEntrySettleMs.store(ms, std::memory_order_relaxed);
}

void DbusShortcutPortal::registerTypes() {
    static const bool done = [] {
        qDBusRegisterMetaType<Detail::PortalShortcut>();
        qDBusRegisterMetaType<Detail::PortalShortcutList>();
        return true;
    }();
    Q_UNUSED(done);
}

void DbusShortcutPortal::probe() {
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        emit probed(false);
        return;
    }
    QDBusMessage call = shortcutCall(kShortcutObject, QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
    call << kShortcutInterface << QStringLiteral("version");
    auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher* w) {
        w->deleteLater();
        const QDBusPendingReply<QDBusVariant> reply = *w;
        m_version = reply.isError() ? 0 : reply.value().variant().toUInt();
        emit probed(m_version > 0);
    });
}

bool DbusShortcutPortal::connectBus() {
    if (!m_busName.isEmpty()) {
        if (!m_registering && QDBusConnection(m_busName).isConnected()) return true;
        closeBus();
    }
    m_busName = QStringLiteral("zalos_shortcut_%1").arg(++g_shortcutSeq);
    QDBusConnection bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, m_busName);
    if (!bus.isConnected()) {
        QDBusConnection::disconnectFromBus(m_busName);
        m_busName.clear();
        return false;
    }
    registerTypes();
    bus.connect(kShortcutService, kShortcutObject, kShortcutInterface, QStringLiteral("Activated"), this,
                SLOT(onActivated(QDBusMessage)));
    bus.connect(kShortcutService, kShortcutObject, kShortcutInterface, QStringLiteral("ShortcutsChanged"), this,
                SLOT(onShortcutsChanged(QDBusMessage)));
    m_watcher = std::make_unique<QDBusServiceWatcher>(kShortcutService, bus, QDBusServiceWatcher::WatchForOwnerChange);
    connect(m_watcher.get(), &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString&, const QString& oldOwner, const QString& newOwner) { onOwnerChanged(oldOwner, newOwner); });
    return true;
}

void DbusShortcutPortal::closeBus() {
    if (m_watcher) m_watcher.release()->deleteLater();
    QDBusConnection::disconnectFromBus(m_busName);
    m_busName.clear();
    m_registered = false;
    m_registering = false;
}

void DbusShortcutPortal::onOwnerChanged(const QString& oldOwner, const QString& newOwner) {
    if (!oldOwner.isEmpty()) {
        m_registered = false;
        const bool inUse = m_binding || !m_sessionPath.isEmpty();
        forget();
        if (inUse) emit lost();
    }
    if (!newOwner.isEmpty()) emit returned();
}

void DbusShortcutPortal::bind(const ShortcutRequest& request) {
    if (!m_busName.isEmpty()) forget();
    m_request = request;
    if (!connectBus()) {
        emit finished(Outcome::Unreachable, QString());
        return;
    }
    m_binding = true;
    m_patience.start();
    if (m_registered || Fs::FileUtils::sandboxed()) {
        createSession();
        return;
    }
    const DesktopIdentity identity = ensureDesktopIdentity(shortcutDesktopId());
    QTimer::singleShot(identity.fresh ? g_desktopEntrySettleMs.load(std::memory_order_relaxed) : 0, this, [this, attempt = m_attempt, id = identity.id]() {
        if (attempt == m_attempt && m_binding) registerApplication(id);
    });
}

void DbusShortcutPortal::registerApplication(const QString& appId) {
    QDBusMessage call = shortcutCall(kShortcutObject, QStringLiteral("org.freedesktop.host.portal.Registry"), QStringLiteral("Register"));
    call << appId << QVariantMap();
    m_registering = true;
    auto* watcher = new QDBusPendingCallWatcher(QDBusConnection(m_busName).asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, attempt = m_attempt](QDBusPendingCallWatcher* w) {
        w->deleteLater();
        if (attempt != m_attempt || !m_binding) return;
        const QDBusError::ErrorType error = w->isError() ? w->error().type() : QDBusError::NoError;
        const bool olderDesktop = error == QDBusError::UnknownInterface || error == QDBusError::UnknownMethod;
        if (error != QDBusError::NoError && !olderDesktop) {
            qWarning("Screenshot shortcut: the desktop did not accept the app id: %s", qPrintable(w->error().message()));
            fail(Outcome::Unreachable);
            return;
        }
        m_registering = false;
        m_registered = true;
        createSession();
    });
}

void DbusShortcutPortal::request(const QString& method, QVariantList arguments, QVariantMap options, const char* slot) {
    const QString token = QStringLiteral("zalos_key_%1").arg(++g_shortcutSeq);
    m_requestPath = PortalRequest::objectPath(token, m_busName);
    m_requestSlot = slot;
    PortalRequest::listen(m_requestPath, this, slot, m_busName);
    options.insert(QStringLiteral("handle_token"), token);
    arguments.append(options);
    QDBusMessage call = shortcutCall(kShortcutObject, kShortcutInterface, method);
    call.setArguments(arguments);
    auto* watcher = new QDBusPendingCallWatcher(QDBusConnection(m_busName).asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, path = m_requestPath](QDBusPendingCallWatcher* w) {
        w->deleteLater();
        if (path != m_requestPath || !w->isError()) return;
        qWarning("Screenshot shortcut: %s", qPrintable(w->error().message()));
        fail(Outcome::Unreachable);
    });
}

bool DbusShortcutPortal::takeResponse(const QDBusMessage& message) {
    if (m_requestPath.isEmpty() || message.path() != m_requestPath) return false;
    PortalRequest::unlisten(m_requestPath, this, m_requestSlot.constData(), m_busName);
    m_requestPath.clear();
    return true;
}

void DbusShortcutPortal::createSession() {
    ++m_sessions;
    const QString token = m_sessions == 1 ? QStringLiteral("zalos") : QStringLiteral("zalos_%1").arg(m_sessions);
    request(QStringLiteral("CreateSession"), {}, QVariantMap{{QStringLiteral("session_handle_token"), token}},
            SLOT(onSessionCreated(uint,QVariantMap,QDBusMessage)));
}

void DbusShortcutPortal::onSessionCreated(uint response, const QVariantMap& results, const QDBusMessage& message) {
    if (!takeResponse(message)) return;
    m_patience.stop();
    const QVariant handle = results.value(QStringLiteral("session_handle"));
    const QString path = handle.metaType() == QMetaType::fromType<QDBusObjectPath>() ? handle.value<QDBusObjectPath>().path() : handle.toString();
    if (response != 0 || path.isEmpty()) {
        fail(Outcome::Unreachable);
        return;
    }
    m_sessionPath = path;
    QDBusConnection(m_busName).connect(kShortcutService, m_sessionPath, kShortcutSessionInterface, QStringLiteral("Closed"), this,
                                       SLOT(onSessionClosed(QDBusMessage)));
    Detail::PortalShortcut shortcut{m_request.id, QVariantMap{{QStringLiteral("description"), m_request.description}}};
    if (!m_request.trigger.isEmpty()) shortcut.data.insert(QStringLiteral("preferred_trigger"), m_request.trigger);
    request(QStringLiteral("BindShortcuts"),
            {QVariant::fromValue(QDBusObjectPath(m_sessionPath)), QVariant::fromValue(Detail::PortalShortcutList{shortcut}), QString()},
            {}, SLOT(onShortcutsBound(uint,QVariantMap,QDBusMessage)));
}

void DbusShortcutPortal::onShortcutsBound(uint response, const QVariantMap& results, const QDBusMessage& message) {
    if (!takeResponse(message)) return;
    const auto bound = qdbus_cast<Detail::PortalShortcutList>(results.value(QStringLiteral("shortcuts")));
    const Detail::PortalShortcut* shortcut = findShortcut(bound, m_request.id);
    if (response != 0 || !shortcut) {
        fail(response == 1 ? Outcome::Cancelled : Outcome::Denied);
        return;
    }
    m_binding = false;
    emit finished(Outcome::Bound, triggerText(*shortcut));
}

bool DbusShortcutPortal::ownsSession(const QDBusMessage& message) const {
    const QVariantList arguments = message.arguments();
    return !m_sessionPath.isEmpty() && !arguments.isEmpty()
           && arguments.constFirst().value<QDBusObjectPath>().path() == m_sessionPath;
}

void DbusShortcutPortal::onActivated(const QDBusMessage& message) {
    const QVariantList arguments = message.arguments();
    if (!ownsSession(message) || arguments.size() < 2 || arguments.at(1).toString() != m_request.id) return;
    const QVariantMap options = arguments.size() > 3 ? qdbus_cast<QVariantMap>(arguments.at(3)) : QVariantMap();
    emit activated(options.value(QStringLiteral("activation_token")).toString());
}

void DbusShortcutPortal::onShortcutsChanged(const QDBusMessage& message) {
    const QVariantList arguments = message.arguments();
    if (m_binding || !ownsSession(message) || arguments.size() < 2) return;
    const auto current = qdbus_cast<Detail::PortalShortcutList>(arguments.at(1));
    const Detail::PortalShortcut* shortcut = findShortcut(current, m_request.id);
    emit triggerChanged(shortcut ? triggerText(*shortcut) : QString());
}

void DbusShortcutPortal::onSessionClosed(const QDBusMessage& message) {
    if (m_sessionPath.isEmpty() || message.path() != m_sessionPath) return;
    forget();
    emit lost();
}

bool DbusShortcutPortal::configure() {
    if (m_version < 2 || m_sessionPath.isEmpty()) return false;
    QDBusMessage call = shortcutCall(kShortcutObject, kShortcutInterface, QStringLiteral("ConfigureShortcuts"));
    call << QVariant::fromValue(QDBusObjectPath(m_sessionPath)) << QString() << QVariantMap();
    return QDBusConnection(m_busName).send(call);
}

void DbusShortcutPortal::release() {
    if (!m_busName.isEmpty()) {
        forget();
        closeBus();
    }
    if (!Fs::FileUtils::sandboxed()) dropDesktopIdentity(shortcutDesktopId());
}

void DbusShortcutPortal::forget() {
    ++m_attempt;
    m_binding = false;
    m_patience.stop();
    if (!m_requestPath.isEmpty()) {
        PortalRequest::unlisten(m_requestPath, this, m_requestSlot.constData(), m_busName);
        closeQuietly(m_busName, m_requestPath, QStringLiteral("org.freedesktop.portal.Request"));
        m_requestPath.clear();
    }
    if (!m_sessionPath.isEmpty()) {
        QDBusConnection(m_busName).disconnect(kShortcutService, m_sessionPath, kShortcutSessionInterface, QStringLiteral("Closed"), this,
                                              SLOT(onSessionClosed(QDBusMessage)));
        closeQuietly(m_busName, m_sessionPath, kShortcutSessionInterface);
        m_sessionPath.clear();
    }
}

void DbusShortcutPortal::fail(Outcome outcome) {
    forget();
    emit finished(outcome, QString());
}

}
