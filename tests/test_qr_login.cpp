#include <QTest>
#include <QJsonObject>
#include <QSignalSpy>

#include "network/zalo_api_client.h"
#include "test_support_loopback.h"

using Zalos::Core::Network::ZaloApiClient;
using TestSupport::jsonEnvelope;
using TestSupport::LoopbackApi;

namespace {

const QByteArray kLoadPage = QByteArrayLiteral("<html><script src=\"https://stc-zlogin.zdn.vn/main-2.4.7.js\"></script></html>");

struct Script {
    QString base;
    QList<QByteArray> scan;
    QList<QByteArray> confirm;
};

QByteArray nextReply(QList<QByteArray>& queue) {
    if (queue.isEmpty()) return jsonEnvelope(1);
    return queue.size() > 1 ? queue.takeFirst() : queue.first();
}

LoopbackApi::Responder responderFor(Script* script) {
    return [script](const LoopbackApi::Request& request) -> QByteArray {
        const QString& t = request.target;
        if (t.startsWith(QLatin1String("/account?"))) return kLoadPage;
        if (t.startsWith(QLatin1String("/account/logininfo"))) return jsonEnvelope(0, QJsonObject{});
        if (t.startsWith(QLatin1String("/account/authen/qr/generate"))) {
            return jsonEnvelope(0, QJsonObject{{"code", "code-1"}, {"token", "token-1"}, {"image", "aW1n"}});
        }
        if (t.startsWith(QLatin1String("/account/authen/qr/waiting-scan"))) return nextReply(script->scan);
        if (t.startsWith(QLatin1String("/account/authen/qr/waiting-confirm"))) return nextReply(script->confirm);
        if (t.startsWith(QLatin1String("/account/checksession"))) return QByteArrayLiteral("ok");
        return jsonEnvelope(1);
    };
}

QByteArray scanStatus(int status, const QJsonObject& extra = {}) {
    QJsonObject data{{"status", status}};
    for (auto it = extra.constBegin(); it != extra.constEnd(); ++it) data.insert(it.key(), it.value());
    return jsonEnvelope(0, data);
}

QByteArray codeError(int errorCode) { return jsonEnvelope(errorCode); }

}

class TestQrLogin : public QObject {
    Q_OBJECT

private:
    struct Rig {
        Script script;
        LoopbackApi loop{responderFor(&script)};
        ZaloApiClient api;
        Rig() {
            script.base = loop.baseUrl();
            api.setQrHostForTesting(loop.baseUrl());
        }
    };

    static int waitFor(QSignalSpy& spy, int ms = 5000) { return spy.count() > 0 || spy.wait(ms) ? spy.count() : 0; }

private slots:
    void happyPathScansThenConfirms() {
        Rig rig;
        rig.script.scan = {codeError(8), scanStatus(1, {{"display_name", "Fixture Scanner"}, {"avatar", ""}})};
        rig.script.confirm = {codeError(8), jsonEnvelope(0, QJsonObject{{"url", rig.script.base + "/account/checksession?ticket=1"}})};

        QSignalSpy token(&rig.api, &ZaloApiClient::qrTokenGenerated);
        QSignalSpy scanned(&rig.api, &ZaloApiClient::qrScanned);
        QSignalSpy confirmed(&rig.api, &ZaloApiClient::qrConfirmed);
        QSignalSpy expired(&rig.api, &ZaloApiClient::qrExpired);
        QSignalSpy declined(&rig.api, &ZaloApiClient::qrDeclined);

        rig.api.generateQrToken();
        QVERIFY(waitFor(confirmed) == 1);
        QTRY_COMPARE(rig.loop.count(QStringLiteral("/account/checksession")), 1);
        QTRY_VERIFY(!rig.api.session()->imei().isEmpty());
        QVERIFY(!rig.api.session()->userAgent().isEmpty());

        QCOMPARE(token.count(), 1);
        QCOMPARE(token.at(0).at(1).toString(), QStringLiteral("token-1"));
        QCOMPARE(scanned.count(), 1);
        QCOMPARE(scanned.at(0).at(0).toString(), QStringLiteral("Fixture Scanner"));
        QCOMPARE(declined.count(), 0);
        QCOMPARE(expired.count(), 0);
        QCOMPARE(rig.loop.count(QStringLiteral("/account/authen/qr/waiting-scan")), 2);
        QCOMPARE(rig.loop.count(QStringLiteral("/account/authen/qr/waiting-confirm")), 2);
    }

    void refreshedCodeIsOfferedAgain() {
        Rig rig;
        rig.script.scan = {
            scanStatus(4, {{"code", "code-2"}, {"token", "token-2"}, {"image", "aW1n"}}),
            scanStatus(1, {{"display_name", "Fixture"}, {"avatar", ""}}),
        };
        rig.script.confirm = {jsonEnvelope(-13)};

        QSignalSpy token(&rig.api, &ZaloApiClient::qrTokenGenerated);
        QSignalSpy declined(&rig.api, &ZaloApiClient::qrDeclined);
        QSignalSpy expired(&rig.api, &ZaloApiClient::qrExpired);

        rig.api.generateQrToken();
        QVERIFY(waitFor(declined) == 1);

        QCOMPARE(token.count(), 2);
        QCOMPARE(token.at(0).at(1).toString(), QStringLiteral("token-1"));
        QCOMPARE(token.at(1).at(1).toString(), QStringLiteral("token-2"));
        QCOMPARE(expired.count(), 0);
        QCOMPARE(rig.loop.count(QStringLiteral("/account/checksession")), 0);
    }

    void expiredCodeEndsTheFlow() {
        Rig rig;
        rig.script.scan = {scanStatus(5)};

        QSignalSpy expired(&rig.api, &ZaloApiClient::qrExpired);
        QSignalSpy scanned(&rig.api, &ZaloApiClient::qrScanned);

        rig.api.generateQrToken();
        QVERIFY(waitFor(expired) == 1);
        QTest::qWait(200);

        QCOMPARE(scanned.count(), 0);
        QCOMPARE(rig.loop.count(QStringLiteral("/account/authen/qr/waiting-confirm")), 0);
    }

    void unknownConfirmErrorExpires() {
        Rig rig;
        rig.script.scan = {scanStatus(1, {{"display_name", "Fixture"}, {"avatar", ""}})};
        rig.script.confirm = {codeError(42)};

        QSignalSpy expired(&rig.api, &ZaloApiClient::qrExpired);
        QSignalSpy confirmed(&rig.api, &ZaloApiClient::qrConfirmed);

        rig.api.generateQrToken();
        QVERIFY(waitFor(expired) == 1);
        QCOMPARE(confirmed.count(), 0);
    }

    void cancelStopsPolling() {
        Rig rig;
        rig.script.scan = {codeError(8)};

        QSignalSpy token(&rig.api, &ZaloApiClient::qrTokenGenerated);
        rig.api.generateQrToken();
        QVERIFY(waitFor(token) == 1);
        QTRY_VERIFY(rig.loop.count(QStringLiteral("/account/authen/qr/waiting-scan")) >= 1);

        rig.api.cancelQrLogin();
        QTest::qWait(300);
        const int settled = rig.loop.total();
        QTest::qWait(600);
        QCOMPARE(rig.loop.total(), settled);
    }
};

QTEST_MAIN(TestQrLogin)
#include "test_qr_login.moc"
