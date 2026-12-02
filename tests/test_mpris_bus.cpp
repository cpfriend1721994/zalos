#include <QtTest>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QDBusVariant>
#include <QSignalSpy>

#include "core/platform/media_controls.h"

using Zalos::Core::Platform::MediaControls;

namespace {

const QString kService = QStringLiteral("org.mpris.MediaPlayer2.zalos");
const QString kObjectPath = QStringLiteral("/org/mpris/MediaPlayer2");
const QString kPlayerIface = QStringLiteral("org.mpris.MediaPlayer2.Player");
const QString kPropsIface = QStringLiteral("org.freedesktop.DBus.Properties");

QVariant playerProperty(const QString& name) {
    QDBusInterface props(kService, kObjectPath, kPropsIface, QDBusConnection::sessionBus());
    QDBusReply<QDBusVariant> reply = props.call(QStringLiteral("Get"), kPlayerIface, name);
    return reply.isValid() ? reply.value().variant() : QVariant();
}

}

class PropertyWatcher : public QObject {
    Q_OBJECT

public:
    QList<QVariantMap> changes;

public Q_SLOTS:
    void onChanged(const QString& iface, const QVariantMap& changed, const QStringList& invalidated) {
        Q_UNUSED(invalidated);
        if (iface == QLatin1String("org.mpris.MediaPlayer2.Player")) changes.append(changed);
    }
};

class TestMprisBus : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QVERIFY2(QDBusConnection::sessionBus().isConnected(), "session bus is not available");
    }

    void registersWellKnownNameOnSessionBus() {
        MediaControls controls;
        QVERIFY(controls.start());
        QVERIFY(controls.isRegistered());
        QVERIFY(QDBusConnection::sessionBus().interface()->isServiceRegistered(kService).value());
    }

    void statusTrackAndPositionAreReadableOverDBus() {
        MediaControls controls;
        QVERIFY(controls.start());

        controls.update(MediaControls::Status::Stopped, QString(), 0, 0);
        QCOMPARE(playerProperty(QStringLiteral("PlaybackStatus")).toString(), QStringLiteral("Stopped"));
        QCOMPARE(playerProperty(QStringLiteral("CanPlay")).toBool(), false);

        controls.update(MediaControls::Status::Playing, QStringLiteral("Fixture Track"), 180000, 2500);
        QCOMPARE(playerProperty(QStringLiteral("PlaybackStatus")).toString(), QStringLiteral("Playing"));
        QCOMPARE(playerProperty(QStringLiteral("Position")).toLongLong(), 2500000LL);
        QCOMPARE(playerProperty(QStringLiteral("CanPlay")).toBool(), true);
        QCOMPARE(playerProperty(QStringLiteral("CanPause")).toBool(), true);

        const QDBusArgument arg = playerProperty(QStringLiteral("Metadata")).value<QDBusArgument>();
        const QVariantMap metadata = qdbus_cast<QVariantMap>(arg);
        QCOMPARE(metadata.value(QStringLiteral("xesam:title")).toString(), QStringLiteral("Fixture Track"));
        QCOMPARE(metadata.value(QStringLiteral("mpris:length")).toLongLong(), 180000000LL);
        QCOMPARE(metadata.value(QStringLiteral("mpris:trackid")).value<QDBusObjectPath>().path(),
                 QStringLiteral("/org/mpris/MediaPlayer2/Track/current"));
    }

    void propertiesChangedIsEmittedOnStatusChange() {
        MediaControls controls;
        QVERIFY(controls.start());
        PropertyWatcher watcher;
        QVERIFY(QDBusConnection::sessionBus().connect(kService, kObjectPath, kPropsIface, QStringLiteral("PropertiesChanged"),
                                                      &watcher, SLOT(onChanged(QString, QVariantMap, QStringList))));

        controls.update(MediaControls::Status::Playing, QStringLiteral("Fixture Track"), 1000, 0);
        QTRY_VERIFY(!watcher.changes.isEmpty());
        QCOMPARE(watcher.changes.last().value(QStringLiteral("PlaybackStatus")).toString(), QStringLiteral("Playing"));

        const int before = watcher.changes.size();
        controls.update(MediaControls::Status::Playing, QStringLiteral("Fixture Track"), 1000, 900);
        QTest::qWait(200);
        QCOMPARE(watcher.changes.size(), before);

        controls.update(MediaControls::Status::Paused, QStringLiteral("Fixture Track"), 1000, 900);
        QTRY_VERIFY(watcher.changes.size() > before);
        QCOMPARE(watcher.changes.last().value(QStringLiteral("PlaybackStatus")).toString(), QStringLiteral("Paused"));

        QDBusConnection::sessionBus().disconnect(kService, kObjectPath, kPropsIface, QStringLiteral("PropertiesChanged"),
                                                 &watcher, SLOT(onChanged(QString, QVariantMap, QStringList)));
    }

    void methodCallsRaiseControlSignals() {
        MediaControls controls;
        QVERIFY(controls.start());
        controls.update(MediaControls::Status::Playing, QStringLiteral("Fixture Track"), 60000, 0);

        QSignalSpy play(&controls, &MediaControls::playRequested);
        QSignalSpy pause(&controls, &MediaControls::pauseRequested);
        QSignalSpy toggle(&controls, &MediaControls::playPauseRequested);
        QSignalSpy stop(&controls, &MediaControls::stopRequested);
        QSignalSpy seek(&controls, &MediaControls::seekRequested);
        QSignalSpy setPos(&controls, &MediaControls::setPositionRequested);

        QDBusInterface player(kService, kObjectPath, kPlayerIface, QDBusConnection::sessionBus());
        QVERIFY(player.call(QStringLiteral("Play")).type() == QDBusMessage::ReplyMessage);
        QVERIFY(player.call(QStringLiteral("Pause")).type() == QDBusMessage::ReplyMessage);
        QVERIFY(player.call(QStringLiteral("PlayPause")).type() == QDBusMessage::ReplyMessage);
        QVERIFY(player.call(QStringLiteral("Stop")).type() == QDBusMessage::ReplyMessage);
        QCOMPARE(play.count(), 1);
        QCOMPARE(pause.count(), 1);
        QCOMPARE(toggle.count(), 1);
        QCOMPARE(stop.count(), 1);

        QVERIFY(player.call(QStringLiteral("Seek"), qlonglong(3000000)).type() == QDBusMessage::ReplyMessage);
        QCOMPARE(seek.count(), 1);
        QCOMPARE(seek.at(0).at(0).toLongLong(), 3000LL);

        QVERIFY(player.call(QStringLiteral("SetPosition"), QVariant::fromValue(QDBusObjectPath(QStringLiteral("/org/mpris/MediaPlayer2/Track/current"))),
                            qlonglong(4000000)).type() == QDBusMessage::ReplyMessage);
        QCOMPARE(setPos.count(), 1);
        QCOMPARE(setPos.at(0).at(0).toLongLong(), 4000LL);

        QVERIFY(player.call(QStringLiteral("SetPosition"), QVariant::fromValue(QDBusObjectPath(QStringLiteral("/org/mpris/MediaPlayer2/Track/other"))),
                            qlonglong(5000000)).type() == QDBusMessage::ReplyMessage);
        QCOMPARE(setPos.count(), 1);
    }
};

QTEST_MAIN(TestMprisBus)
#include "test_mpris_bus.moc"
