#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QDBusVirtualObject>
#include <QFile>
#include <QGuiApplication>
#include <QHash>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

#include <memory>
#include <utility>

#include "core/base/app_settings.h"
#include "core/platform/linux/shortcut_portal_dbus.h"
#include "core/platform/screenshot_key.h"

namespace AppSettings = Zalos::Core::AppSettings;
using Zalos::Core::Platform::DbusShortcutPortal;
using Zalos::Core::Platform::ScreenshotKey;
using Zalos::Core::Platform::Detail::PortalShortcut;
using Zalos::Core::Platform::Detail::PortalShortcutList;

namespace {

const QString kService = QStringLiteral("org.freedesktop.portal.Desktop");
const QString kPath = QStringLiteral("/org/freedesktop/portal/desktop");
const QString kInterface = QStringLiteral("org.freedesktop.portal.GlobalShortcuts");
const QString kSetting = QStringLiteral("settings/screenshotKeyEverywhere");

}

class FakePortal : public QDBusVirtualObject {
    Q_OBJECT

public:
    explicit FakePortal(const QDBusConnection& connection) : m_bus(connection) {
        m_bus.registerVirtualObject(kPath, this, QDBusConnection::SubPath);
    }
    ~FakePortal() override {
        m_bus.unregisterObject(kPath);
        m_bus.unregisterService(kService);
    }

    bool appear() { return m_bus.registerService(kService); }
    void vanish() {
        known.clear();
        m_bus.unregisterService(kService);
    }

    QString introspect(const QString&) const override { return {}; }

    bool handleMessage(const QDBusMessage& message, const QDBusConnection&) override {
        const QString method = message.member();
        const QVariantList arguments = message.arguments();
        if (method == QLatin1String("Register") && message.service() == QDBusConnection::sessionBus().baseService())
            return m_bus.send(message.createReply());
        calls << method;
        if (method == QLatin1String("Get")) {
            if (version == 0) return fail(message, QStringLiteral("org.freedesktop.DBus.Error.UnknownInterface"));
            return m_bus.send(message.createReply(QVariant::fromValue(QDBusVariant(QVariant(version)))));
        }
        if (method == QLatin1String("Register")) {
            appId = arguments.value(0).toString();
            if (std::exchange(known[message.service()], true) || refuseApp) return fail(message, QStringLiteral("org.freedesktop.portal.Error.Failed"));
            return m_bus.send(message.createReply());
        }
        if (method == QLatin1String("CreateSession")) {
            const QVariantMap options = qdbus_cast<QVariantMap>(arguments.value(0));
            client = message.service();
            session = objectPath(QStringLiteral("session"), options.value(QStringLiteral("session_handle_token")).toString());
            return respond(message, options, 0, {{QStringLiteral("session_handle"), session}});
        }
        if (method == QLatin1String("BindShortcuts")) {
            requested = qdbus_cast<PortalShortcutList>(arguments.value(1));
            PortalShortcutList bound;
            for (const PortalShortcut& item : std::as_const(requested))
                bound.append(PortalShortcut{item.id, QVariantMap{{QStringLiteral("trigger_description"), trigger}}});
            if (bindsNothing) bound.clear();
            return respond(message, qdbus_cast<QVariantMap>(arguments.value(3)), bindResponse,
                           {{QStringLiteral("shortcuts"), QVariant::fromValue(bound)}});
        }
        if (method == QLatin1String("Close")) closed << message.path();
        return true;
    }

    void press(const QString& sessionPath, const QString& id, const QString& token) {
        signal(kPath, kInterface, QStringLiteral("Activated"),
               {QVariant::fromValue(QDBusObjectPath(sessionPath)), id, QVariant::fromValue(qulonglong(1)),
                QVariantMap{{QStringLiteral("activation_token"), token}}});
    }

    void change(const QString& id, const QString& text) {
        const PortalShortcutList list{PortalShortcut{id, QVariantMap{{QStringLiteral("trigger_description"), text}}}};
        signal(kPath, kInterface, QStringLiteral("ShortcutsChanged"),
               {QVariant::fromValue(QDBusObjectPath(session)), QVariant::fromValue(list)});
    }

    void closeSession() {
        signal(session, QStringLiteral("org.freedesktop.portal.Session"), QStringLiteral("Closed"), {QVariantMap()});
    }

    uint version{2};
    uint bindResponse{0};
    bool bindsNothing{false};
    bool refuseApp{false};
    QString trigger{QStringLiteral("Ctrl+Alt+S")};
    QString appId;
    QHash<QString, bool> known;
    QString client;
    QString session;
    QStringList calls;
    QStringList closed;
    PortalShortcutList requested;

private:
    bool fail(const QDBusMessage& message, const QString& name) {
        return m_bus.send(message.createErrorReply(name, QStringLiteral("fixture")));
    }

    QString objectPath(const QString& kind, const QString& token) const {
        QString sender = client.mid(1);
        sender.replace(QLatin1Char('.'), QLatin1Char('_'));
        return QStringLiteral("%1/%2/%3/%4").arg(kPath, kind, sender, token);
    }

    bool respond(const QDBusMessage& message, const QVariantMap& options, uint response, const QVariantMap& results) {
        const QString path = objectPath(QStringLiteral("request"), options.value(QStringLiteral("handle_token")).toString());
        m_bus.send(message.createReply(QVariant::fromValue(QDBusObjectPath(path))));
        signal(path, QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Response"), {response, results});
        return true;
    }

    void signal(const QString& path, const QString& interface, const QString& name, const QVariantList& arguments) {
        QDBusMessage message = QDBusMessage::createTargetedSignal(client, path, interface, name);
        message.setArguments(arguments);
        m_bus.send(message);
    }

    QDBusConnection m_bus;
};

class TestShortcutBus : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<FakePortal> m_portal;

    static std::unique_ptr<ScreenshotKey> makeKey() {
        auto key = std::make_unique<ScreenshotKey>([](const QString&, const QString& en) { return en; });
        key->setPreferredKeys(QStringLiteral("Ctrl+Alt+S"));
        key->setRetryDelayForTesting(50);
        return key;
    }

    static QString launcherPath() {
        return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications/zalos-fixture-local.desktop");
    }

private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QGuiApplication::setDesktopFileName(QStringLiteral("zalos-fixture"));
        QVERIFY2(QDBusConnection::sessionBus().isConnected(), "session bus is not available");
        QVERIFY(QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("fixture_portal")).isConnected());
        DbusShortcutPortal::registerTypes();
        DbusShortcutPortal::setDesktopEntrySettleMsForTesting(10);
    }

    void init() {
        AppSettings::removeKey(kSetting);
        m_portal = std::make_unique<FakePortal>(QDBusConnection(QStringLiteral("fixture_portal")));
        QVERIFY(m_portal->appear());
    }

    void cleanup() {
        m_portal.reset();
        AppSettings::removeKey(kSetting);
    }

    void cleanupTestCase() {
        QFile::remove(launcherPath());
        DbusShortcutPortal::setDesktopEntrySettleMsForTesting(1000);
        QDBusConnection::disconnectFromBus(QStringLiteral("fixture_portal"));
    }

    void staysOffTheBusWhenOff() {
        const auto key = makeKey();
        key->restore();
        QTest::qWait(100);
        QVERIFY(m_portal->calls.isEmpty());
        QVERIFY(!key->enabled() && !key->available());
    }

    void isOfferedOnlyWhereTheDesktopHasIt() {
        const auto key = makeKey();
        QSignalSpy changed(key.get(), &ScreenshotKey::changed);
        key->probe();
        QTRY_VERIFY(key->available());
        QCOMPARE(changed.count(), 1);
        m_portal->version = 0;
        key->probe();
        QTRY_VERIFY(!key->available());
    }

    void bindsReportsTheTriggerAndComesBackAtNextStart() {
        {
            const auto key = makeKey();
            QSignalSpy pressed(key.get(), &ScreenshotKey::pressed);
            key->setEnabled(true);
            QCOMPARE(key->state(), ScreenshotKey::State::Asking);
            QVERIFY(!AppSettings::readBool(kSetting));
            QTRY_COMPARE(key->state(), ScreenshotKey::State::Active);
            QVERIFY(AppSettings::readBool(kSetting));
            QCOMPARE(key->hint(), QStringLiteral("Ctrl+Alt+S"));
            QCOMPARE(m_portal->calls, (QStringList{QStringLiteral("Register"), QStringLiteral("CreateSession"), QStringLiteral("BindShortcuts")}));
            QCOMPARE(m_portal->appId, QStringLiteral("zalos-fixture-local"));
            QCOMPARE(m_portal->requested.size(), 1);
            QCOMPARE(m_portal->requested.constFirst().data.value(QStringLiteral("preferred_trigger")).toString(), QStringLiteral("CTRL+ALT+s"));
            const QString id = m_portal->requested.constFirst().id;

            m_portal->press(m_portal->session + QStringLiteral("x"), id, QStringLiteral("other-session"));
            m_portal->press(m_portal->session, QStringLiteral("other"), QStringLiteral("other-shortcut"));
            m_portal->press(m_portal->session, id, QStringLiteral("token-1"));
            QTRY_COMPARE(pressed.count(), 1);
            QCOMPARE(pressed.constFirst().constFirst().toString(), QStringLiteral("token-1"));

            m_portal->change(id, QStringLiteral("Meta+P"));
            QTRY_COMPARE(key->hint(), QStringLiteral("Meta+P"));
        }
        m_portal->calls.clear();
        const auto next = makeKey();
        next->restore();
        QCOMPARE(next->state(), ScreenshotKey::State::Restoring);
        QTRY_COMPARE(next->state(), ScreenshotKey::State::Active);
        const QString session = m_portal->session;
        next->setEnabled(false);
        QVERIFY(!AppSettings::readBool(kSetting));
        QTRY_VERIFY(m_portal->closed.contains(session));
        QVERIFY(!QFile::exists(launcherPath()));
        next->setEnabled(true);
        QVERIFY(QFile::exists(launcherPath()));
        QTRY_COMPARE(next->state(), ScreenshotKey::State::Active);
    }

    void aFailedStartIsTriedAgainFromScratch() {
        AppSettings::writeBool(kSetting, true);
        m_portal->refuseApp = true;
        const auto key = makeKey();
        key->setRetryDelayForTesting(300);
        key->restore();
        QTRY_COMPARE(key->state(), ScreenshotKey::State::Lost);
        QVERIFY(AppSettings::readBool(kSetting));
        m_portal->refuseApp = false;
        QTRY_COMPARE(key->state(), ScreenshotKey::State::Active);
        QCOMPARE(m_portal->known.size(), 2);
    }

    void refusalTurnsTheSettingBackOff_data() {
        QTest::addColumn<uint>("response");
        QTest::addColumn<bool>("nothingBound");
        QTest::addColumn<bool>("appRefused");
        QTest::addColumn<int>("notices");
        QTest::newRow("cancelled") << 1u << false << false << 0;
        QTest::newRow("denied") << 2u << false << false << 1;
        QTest::newRow("nothing bound") << 0u << true << false << 1;
        QTest::newRow("app not accepted") << 0u << false << true << 1;
    }

    void refusalTurnsTheSettingBackOff() {
        QFETCH(uint, response);
        QFETCH(bool, nothingBound);
        QFETCH(bool, appRefused);
        QFETCH(int, notices);
        m_portal->bindResponse = response;
        m_portal->bindsNothing = nothingBound;
        m_portal->refuseApp = appRefused;
        const auto key = makeKey();
        QSignalSpy notice(key.get(), &ScreenshotKey::notice);
        key->setEnabled(true);
        QTRY_VERIFY(!key->enabled());
        QCOMPARE(notice.count(), notices);
        QVERIFY(!AppSettings::readBool(kSetting));
        QVERIFY(key->hint().isEmpty());
        QCOMPARE(m_portal->calls.contains(QStringLiteral("CreateSession")), !appRefused);
    }

    void withoutKeysTheSystemSettingsOpenOnceWhenAsked() {
        m_portal->trigger.clear();
        const auto key = makeKey();
        key->probe();
        QTRY_VERIFY(key->available());
        key->setEnabled(true);
        QTRY_COMPARE(m_portal->calls.count(QStringLiteral("ConfigureShortcuts")), 1);
        QCOMPARE(key->hint(), QStringLiteral("Choose the keys in the system's shortcut settings"));

        const auto next = makeKey();
        next->probe();
        next->restore();
        QTRY_COMPARE(next->state(), ScreenshotKey::State::Active);
        QTest::qWait(100);
        QCOMPARE(m_portal->calls.count(QStringLiteral("ConfigureShortcuts")), 1);
    }

    void recoversWhenTheServiceGoesAway() {
        const auto key = makeKey();
        QSignalSpy pressed(key.get(), &ScreenshotKey::pressed);
        QSignalSpy notice(key.get(), &ScreenshotKey::notice);
        key->setRetryDelayForTesting(60000);
        key->setEnabled(true);
        QTRY_COMPARE(key->state(), ScreenshotKey::State::Active);

        m_portal->vanish();
        QTRY_COMPARE(key->state(), ScreenshotKey::State::Lost);
        QVERIFY(key->enabled());
        QVERIFY(AppSettings::readBool(kSetting));
        m_portal->calls.clear();
        QVERIFY(m_portal->appear());
        QTRY_COMPARE(key->state(), ScreenshotKey::State::Active);
        QVERIFY(m_portal->calls.contains(QStringLiteral("Register")));
        m_portal->press(m_portal->session, m_portal->requested.constFirst().id, QString());
        QTRY_COMPARE(pressed.count(), 1);
        QCOMPARE(notice.count(), 0);
    }

    void asksAgainOnceWhenTheSessionIsClosed() {
        const auto key = makeKey();
        key->setEnabled(true);
        QTRY_COMPARE(key->state(), ScreenshotKey::State::Active);
        const QString first = m_portal->session;
        m_portal->closeSession();
        QTRY_VERIFY(key->state() == ScreenshotKey::State::Active && m_portal->session != first);
        m_portal->closeSession();
        QTRY_COMPARE(key->state(), ScreenshotKey::State::Lost);
        QTest::qWait(200);
        QCOMPARE(key->state(), ScreenshotKey::State::Lost);
    }

    void preferredKeysFollowTheShortcutFormat() {
        QCOMPARE(ScreenshotKey::portalTrigger(QStringLiteral("Ctrl+Alt+S")), QStringLiteral("CTRL+ALT+s"));
        QCOMPARE(ScreenshotKey::portalTrigger(QStringLiteral("Meta+Shift+F12")), QStringLiteral("LOGO+SHIFT+F12"));
        QCOMPARE(ScreenshotKey::portalTrigger(QStringLiteral("Print")), QStringLiteral("Print"));
        for (const char* unusable : {"", "S", "Ctrl++", "Hyper+S", "Ctrl+K, Ctrl+S"})
            QVERIFY2(ScreenshotKey::portalTrigger(QString::fromLatin1(unusable)).isEmpty(), unusable);
    }
};

QTEST_MAIN(TestShortcutBus)
#include "test_shortcut_bus.moc"
