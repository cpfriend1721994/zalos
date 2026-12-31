// SPDX-License-Identifier: BSD-3-Clause
#include "call_ui.h"
#include "engine_core.h"
#include "media.h"
#include "wire/bytes.h"
#include "wire/ipc_crypto.h"
#include "wire/zrtp_packet.h"
#include "zrtc_media.h"

#include <qtenvironmentvariables.h>

#include <QFile>
#include <QUdpSocket>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QScopeGuard>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>

using namespace zcall;

namespace {
const char* kToken = "TKN-test";

static QProcessEnvironment engineEnv(const char* uiToken = nullptr) {
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("ZCALL_TOKEN"), QLatin1String(kToken));
    if (uiToken) env.insert(QStringLiteral("ZCALL_UI_TOKEN"), QLatin1String(uiToken));
    return env;
}
const char* kKeyB64 = "AAECAwQFBgcICQoLDA0ODw==";

struct EngineRun {
    QTcpServer recv;
    QTcpServer send;
    QProcess proc;
    QTcpSocket* out{nullptr};
    QByteArray key;
    QList<QJsonObject> frames;
    std::unique_ptr<FrameParser> parser;

    bool hasUpdate(const QString& command) const {
        for (const QJsonObject& f : frames)
            if (f.value("type").toString() == QLatin1String("update") && f.value("command").toString() == command) return true;
        return false;
    }
    bool hasSignal(int cmd) const {
        for (const QJsonObject& f : frames)
            if (f.value("type").toString() == QLatin1String("sendSignal") && f.value("command").toInt() == cmd) return true;
        return false;
    }
    void write(const QJsonObject& frame) {
        out->write(ipcEncrypt(QJsonDocument(frame).toJson(QJsonDocument::Compact), key) + '$');
        out->flush();
    }
};

class MuteProbe : public MediaBackend {
public:
    void onNegotiated(const NegotiatedParams& params) override { muted = params.muted; }
    void prepare(const QString&, std::function<void(std::optional<InitReply>)> done) override { ready = std::move(done); }
    void start(const QString&, const QString&) override { started = true; }
    void stop() override {}
    void setMute(bool on) override { muted = on; }

    bool muted{false};
    bool started{false};
    std::function<void(std::optional<InitReply>)> ready;
};

class GroupUiProbe : public HeadlessUi {
public:
    bool rich() const override { return true; }
    void incoming(const UiIncoming&, AcceptFn onAccept, RejectFn) override { accept = std::move(onAccept); }
    void members(const QJsonArray& list) override { shown = list; }
    void notice(const QString& code, const QJsonObject& params) override { notices << code + QLatin1Char(':') + params.value("inviter").toString(); }
    void extra(const QString& key, const QJsonValue& value) override {
        if (key == QLatin1String("invite")) invite = value.toObject();
    }
    QString stateOf(const QString& name) const {
        for (const QJsonValue& v : shown)
            if (v.toObject().value("name").toString() == name) return v.toObject().value("state").toString();
        return {};
    }

    AcceptFn accept;
    QJsonArray shown;
    QStringList notices;
    QJsonObject invite;
};

struct GroupHost {
    const QString a{QStringLiteral("1111111111111111111")};
    const QString b{QStringLiteral("2222222222222222222")};
    const QString c{QStringLiteral("3333333333333333333")};
    double time{100000};
    QList<QJsonObject> frames;
    MuteProbe media;
    GroupUiProbe ui;
    EngineCore core{[this](const QJsonObject& f) { frames.append(f); }, &media, &ui, true};
    double callId{0};

    static QJsonObject person(const QString& id, const char* name) { return {{"id", id}, {"name", QLatin1String(name)}, {"avatar", ""}}; }
    QList<QJsonObject> signalsOf(int command) const {
        QList<QJsonObject> out;
        for (const QJsonObject& f : frames)
            if (f.value("type").toString() == QLatin1String("sendSignal") && f.value("command").toInt() == command)
                out.append(f.value("data").toObject());
        return out;
    }
    void reply(int command, const QJsonObject& data) {
        core.onZaloFrame(QJsonObject{{"type", "recvSignal"}, {"command", command}, {"data", data}});
    }
    void control(const char* act, int uid, QJsonObject data = {}) {
        data.insert("id", callId);
        data.insert("userId", uid);
        core.onZaloFrame(QJsonObject{{"type", "control"}, {"data", QJsonObject{{"act", QLatin1String(act)}, {"data", data}}}});
    }
    void begin(int maxUsers) {
        core.setClock(EngineClock{[this] { return time; }, [this] { return time; }});
        core.onZaloFrame(QJsonObject{
            {"type", "request"},
            {"command", "makeCall"},
            {"data", QJsonObject{{"type", 6},
                                 {"groupInfo", QJsonObject{{"id", "g-1"}, {"name", "Fixture Group"}, {"maxUsers", maxUsers}}},
                                 {"partner", QJsonArray{person(a, "Fixture A")}}}}});
        callId = signalsOf(12433).value(0).value("callId").toDouble();
        reply(12433, QJsonObject{{"hostCall", 900},
                                 {"params", QJsonObject{{"status", 0}, {"toId", QJsonArray{501}}, {"noise", QJsonObject{{a, 501}}},
                                                        {"callSetting", QJsonObject{{"session", "s-1"},
                                                                                    {"servers", QJsonArray{QJsonObject{{"rtpaddr", "10.0.0.1:4200"}}}}}}}}});
        if (media.ready) media.ready(std::nullopt);
        control("group_answer", 501);
    }
    void matched(const QString& id, int uid) {
        reply(12435, QJsonObject{{"calleeId", id}, {"status", 0},
                                 {"params", QJsonObject{{"status", 1}, {"toId", QJsonArray()}, {"noise", QJsonObject{{id, uid}}}}}});
    }
};
}

class TestCallEngine : public QObject {
    Q_OBJECT

private:
    bool sawSignal(int cmd) const {
        for (const QJsonObject& f : m_frames)
            if (f.value("type").toString() == QLatin1String("sendSignal") && f.value("command").toInt() == cmd) return true;
        return false;
    }
    bool sawUpdate(const QString& command) const {
        for (const QJsonObject& f : m_frames)
            if (f.value("type").toString() == QLatin1String("update") && f.value("command").toString() == command) return true;
        return false;
    }
    void sendToEngine(const QJsonObject& frame) {
        m_engineSend->write(ipcEncrypt(QJsonDocument(frame).toJson(QJsonDocument::Compact), m_key) + '$');
        m_engineSend->flush();
    }

    QTemporaryDir m_dir;
    QTcpServer m_recvSrv;
    QTcpServer m_sendSrv;
    QProcess m_proc;
    QTcpSocket* m_engineSend{nullptr};
    QByteArray m_key;
    QList<QJsonObject> m_frames;
    QList<QByteArray> m_tokens;
    std::unique_ptr<FrameParser> m_parser;

private Q_SLOTS:
    void initTestCase() {
        qputenv("ZCALL_TEST_ALLOW_PRIVATE_RELAYS", "1");
        QVERIFY(m_dir.isValid());
        m_key = QByteArray::fromBase64(QByteArray(kKeyB64));
        QFile keyFile(m_dir.filePath(QStringLiteral("transport.key")));
        QVERIFY(keyFile.open(QIODevice::WriteOnly));
        keyFile.write(kKeyB64);
        keyFile.close();

        m_parser = std::make_unique<FrameParser>(m_key, true, [this](const IpcFrame& f) {
            if (f.isToken) m_tokens.append(f.token);
            if (!f.isToken && !f.isError && f.json.isObject()) m_frames.append(f.json.toObject());
        });
        QVERIFY(m_recvSrv.listen(QHostAddress::LocalHost, 0));
        QVERIFY(m_sendSrv.listen(QHostAddress::LocalHost, 0));
        connect(&m_recvSrv, &QTcpServer::newConnection, this, [this] {
            QTcpSocket* s = m_recvSrv.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, this, [this, s] { m_parser->push(s->readAll()); });
        });
        connect(&m_sendSrv, &QTcpServer::newConnection, this, [this] {
            m_engineSend = m_sendSrv.nextPendingConnection();
            m_engineSend->setParent(this);
        });

        m_proc.setProcessChannelMode(QProcess::ForwardedErrorChannel);
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("ZCALL_TOKEN"), QLatin1String(kToken));
        m_proc.setProcessEnvironment(env);
        m_proc.start(QStringLiteral(ZCALL_ENGINE_BIN),
                     {QStringLiteral("--key-file"), m_dir.filePath(QStringLiteral("transport.key")),
                      QStringLiteral("--recv"), QString::number(m_recvSrv.serverPort()),
                      QStringLiteral("--send"), QString::number(m_sendSrv.serverPort()),
                      QStringLiteral("--media"), QStringLiteral("stub"),
                      QStringLiteral("--no-window")});
        QVERIFY(m_proc.waitForStarted(5000));
    }

    bool frameSince(int from, int cmd, const QString& type) const {
        for (int i = from; i < m_frames.size(); ++i)
            if (m_frames.at(i).value("type").toString() == type && m_frames.at(i).value("command").toInt() == cmd) return true;
        return false;
    }

    void tokenFromEnvironmentAuthenticates() {
        QTRY_VERIFY_WITH_TIMEOUT(!m_tokens.isEmpty(), 5000);
        QCOMPARE(m_tokens.first(), QByteArray(kToken));
        QVERIFY(!m_proc.arguments().contains(QLatin1String(kToken)));
    }

    void staleSignalReplyIgnored() {
        QTRY_VERIFY_WITH_TIMEOUT(m_engineSend != nullptr, 10000);
        QTRY_VERIFY_WITH_TIMEOUT(sawUpdate(QStringLiteral("native-ready")), 10000);
        const int base = m_frames.size();

        sendToEngine(QJsonObject{{"type", "request"}, {"command", "makeCall"},
                                 {"data", QJsonObject{{"type", 1}, {"partner", QJsonArray{QJsonObject{{"id", "123456"}, {"name", "Người thử"}}}}}}});
        QTRY_VERIFY_WITH_TIMEOUT(frameSince(base, 401, QStringLiteral("sendSignal")), 5000);
        double callId = 0;
        for (int i = base; i < m_frames.size(); ++i) {
            if (m_frames.at(i).value("command").toInt() == 401 && m_frames.at(i).value("type").toString() == "sendSignal")
                callId = m_frames.at(i).value("data").toObject().value("callId").toDouble();
        }
        QVERIFY(callId >= 1000000000);

        const QJsonObject servers{{"servers", QJsonArray{QJsonObject{{"rtpaddr", "10.0.0.1:4200"}, {"rtcpaddr", "10.0.0.1:4201"}}}}};
        auto reply401 = [&servers](double id) {
            QJsonObject data = servers;
            data.insert("status", 0);
            data.insert("sessId", "S" + QString(40, QLatin1Char('x')));
            data.insert("fromId", "111111111");
            data.insert("toId", "222222222");
            data.insert("id", id);
            return QJsonObject{{"type", "recvSignal"}, {"command", 401}, {"data", data}};
        };
        sendToEngine(reply401(callId + 1));
        QTest::qWait(800);
        QVERIFY(!frameSince(base, 416, QStringLiteral("sendSignal")));

        sendToEngine(reply401(callId));
        QTRY_VERIFY_WITH_TIMEOUT(frameSince(base, 416, QStringLiteral("sendSignal")), 5000);
        sendToEngine(QJsonObject{{"type", "request"}, {"command", "endCall"}});
        QTRY_VERIFY_WITH_TIMEOUT(frameSince(base, 409, QStringLiteral("sendSignal"))
                                 || frameSince(base, 405, QStringLiteral("sendSignal")), 5000);
    }

    void callSetupContract() {
        QTRY_VERIFY_WITH_TIMEOUT(m_engineSend != nullptr, 10000);
        QTRY_VERIFY_WITH_TIMEOUT(sawUpdate(QStringLiteral("native-ready")), 10000);

        sendToEngine(QJsonObject{{"type", "request"}, {"command", "makeCall"},
                                 {"data", QJsonObject{{"type", 1}, {"partner", QJsonArray{QJsonObject{{"id", "123456"}, {"name", "Người thử"}}}}}}});
        QTRY_VERIFY_WITH_TIMEOUT(sawSignal(401), 5000);

        QJsonObject callFrame;
        for (const QJsonObject& f : m_frames)
            if (f.value("command").toInt() == 401 && f.value("type").toString() == "sendSignal") callFrame = f;
        const double callId = callFrame.value("data").toObject().value("callId").toDouble();
        QVERIFY(callId >= 1000000000);

        sendToEngine(QJsonObject{{"type", "recvSignal"}, {"command", 401},
                                 {"data", QJsonObject{{"status", 0}, {"sessId", "S" + QString(40, QLatin1Char('x'))},
                                                      {"fromId", "111111111"}, {"toId", "222222222"},
                                                      {"servers", QJsonArray{QJsonObject{{"rtpaddr", "10.0.0.1:4200"}, {"rtcpaddr", "10.0.0.1:4201"}}}}}}});
        QTRY_VERIFY_WITH_TIMEOUT(sawSignal(416), 5000);
    }

    void relayInitHandshake() {
        QUdpSocket relay;
        QVERIFY(relay.bind(QHostAddress::LocalHost, 0));
        QByteArray lastInit;
        int initCount = 0;
        connect(&relay, &QUdpSocket::readyRead, this, [&] {
            while (relay.hasPendingDatagrams()) {
                QByteArray buf(int(relay.pendingDatagramSize()), Qt::Uninitialized);
                QHostAddress addr;
                quint16 port = 0;
                relay.readDatagram(buf.data(), buf.size(), &addr, &port);
                if (buf.size() < kControlHeaderLen || u8at(buf, 0) != MsgType::Control || u8at(buf, 1) != kMagicByte) continue;
                if (rd16le(buf, 18) != Cmd::InitCallCaller && rd16le(buf, 18) != Cmd::InitCallCallee) continue;
                lastInit = buf;
                ++initCount;
                ControlHeader h;
                h.msgType = MsgType::ServerReply;
                h.magic = kMagicByte;
                h.cmd = rd16le(buf, 18);
                h.subCmd = u8at(buf, 20);
                QByteArray reply = buildControlHeader(h) + le32(0) + le32(rd32le(buf, kControlHeaderLen + 0)) +
                                   le32(0xabcdef01u) + u16String(QByteArray("203.0.113.9|5"));
                relay.writeDatagram(reply, addr, port);
            }
        });

        EngineRun run;
        QVERIFY(run.recv.listen(QHostAddress::LocalHost, 0));
        QVERIFY(run.send.listen(QHostAddress::LocalHost, 0));
        run.key = m_key;
        run.parser = std::make_unique<FrameParser>(run.key, true, [&run](const IpcFrame& f) {
            if (!f.isToken && !f.isError && f.json.isObject()) run.frames.append(f.json.toObject());
        });
        connect(&run.recv, &QTcpServer::newConnection, this, [&run] {
            QTcpSocket* s = run.recv.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [&run, s] { run.parser->push(s->readAll()); });
        });
        connect(&run.send, &QTcpServer::newConnection, this, [&run] { run.out = run.send.nextPendingConnection(); });

        run.proc.setProcessEnvironment(engineEnv(nullptr));
        run.proc.start(QStringLiteral(ZCALL_ENGINE_BIN),
                       {QStringLiteral("--key-file"), m_dir.filePath(QStringLiteral("transport.key")),
                        QStringLiteral("--recv"), QString::number(run.recv.serverPort()),
                        QStringLiteral("--send"), QString::number(run.send.serverPort()),
                        QStringLiteral("--media"), QStringLiteral("zrtc"), QStringLiteral("--send-udp"),
                        QStringLiteral("--no-window")});
        QVERIFY(run.proc.waitForStarted(5000));
        QTRY_VERIFY_WITH_TIMEOUT(run.out != nullptr, 10000);
        QTRY_VERIFY_WITH_TIMEOUT(run.hasUpdate(QStringLiteral("native-ready")), 10000);

        run.write(QJsonObject{{"type", "request"}, {"command", "makeCall"},
                              {"data", QJsonObject{{"type", 1}, {"partner", QJsonArray{QJsonObject{{"id", "123456"}, {"name", "Người thử"}}}}}}});
        QTRY_VERIFY_WITH_TIMEOUT(run.hasSignal(401), 5000);

        run.write(QJsonObject{{"type", "recvSignal"}, {"command", 401},
                              {"data", QJsonObject{{"status", 0}, {"sessId", "S" + QString(40, QLatin1Char('x'))},
                                                   {"fromId", "111111111"}, {"toId", "222222222"},
                                                   {"servers", QJsonArray{QJsonObject{{"rtpaddr", QStringLiteral("127.0.0.1:%1").arg(relay.localPort())},
                                                                                       {"rtcpaddr", QStringLiteral("127.0.0.1:%1").arg(relay.localPort())}}}}}}});
        QTRY_VERIFY_WITH_TIMEOUT(run.hasSignal(416), 8000);
        QVERIFY(initCount >= 1);
        QCOMPARE(int(u8at(lastInit, 0)), int(MsgType::Control));
        QCOMPARE(int(u8at(lastInit, 1)), kMagicByte);
        QCOMPARE(int(rd16le(lastInit, 18)), Cmd::InitCallCaller);
        QVERIFY(run.proc.state() != QProcess::NotRunning);

        run.proc.terminate();
        if (!run.proc.waitForFinished(3000)) run.proc.kill();
    }

    void ringPingWhileRingingStopsOnAnswer() {
        QUdpSocket relay;
        QVERIFY(relay.bind(QHostAddress::LocalHost, 0));
        int pingCount = 0;
        int endCallCount = 0;
        connect(&relay, &QUdpSocket::readyRead, this, [&] {
            while (relay.hasPendingDatagrams()) {
                QByteArray buf(int(relay.pendingDatagramSize()), Qt::Uninitialized);
                QHostAddress addr;
                quint16 port = 0;
                relay.readDatagram(buf.data(), buf.size(), &addr, &port);
                if (buf.size() < kControlHeaderLen || u8at(buf, 0) != MsgType::Control) continue;
                const int cmd = rd16le(buf, 18);
                ControlHeader h;
                h.msgType = MsgType::ServerReply;
                h.magic = u8at(buf, 1);
                h.cmd = cmd;
                h.subCmd = u8at(buf, 20);
                if (cmd == Cmd::InitCallCaller || cmd == Cmd::InitCallCallee) {
                    const QByteArray reply = buildControlHeader(h) + le32(0) + le32(rd32le(buf, kControlHeaderLen + 0))
                                             + le32(0x11223344u) + u16String(QByteArray("203.0.113.9|5"));
                    relay.writeDatagram(reply, addr, port);
                } else if (cmd == Cmd::Ping) {
                    ++pingCount;
                    relay.writeDatagram(buildControlHeader(h), addr, port);
                } else if (cmd == Cmd::EndCall) {
                    ++endCallCount;
                }
            }
        });

        EngineRun run;
        QVERIFY(run.recv.listen(QHostAddress::LocalHost, 0));
        QVERIFY(run.send.listen(QHostAddress::LocalHost, 0));
        run.key = m_key;
        run.parser = std::make_unique<FrameParser>(run.key, true, [&run](const IpcFrame& f) {
            if (!f.isToken && !f.isError && f.json.isObject()) run.frames.append(f.json.toObject());
        });
        connect(&run.recv, &QTcpServer::newConnection, this, [&run] {
            QTcpSocket* s = run.recv.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [&run, s] { run.parser->push(s->readAll()); });
        });
        connect(&run.send, &QTcpServer::newConnection, this, [&run] { run.out = run.send.nextPendingConnection(); });

        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("ZCALL_PING_MS"), QStringLiteral("40"));
        env.insert(QStringLiteral("ZCALL_TOKEN"), QLatin1String(kToken));
        run.proc.setProcessEnvironment(env);
        run.proc.start(QStringLiteral(ZCALL_ENGINE_BIN),
                       {QStringLiteral("--key-file"), m_dir.filePath(QStringLiteral("transport.key")),
                        QStringLiteral("--recv"), QString::number(run.recv.serverPort()),
                        QStringLiteral("--send"), QString::number(run.send.serverPort()),
                        QStringLiteral("--media"), QStringLiteral("zrtc"), QStringLiteral("--send-udp"),
                        QStringLiteral("--no-window")});
        QVERIFY(run.proc.waitForStarted(5000));
        QTRY_VERIFY_WITH_TIMEOUT(run.out != nullptr, 10000);
        QTRY_VERIFY_WITH_TIMEOUT(run.hasUpdate(QStringLiteral("native-ready")), 10000);

        run.write(QJsonObject{{"type", "request"}, {"command", "makeCall"},
                              {"data", QJsonObject{{"type", 1}, {"partner", QJsonArray{QJsonObject{{"id", "123456"}, {"name", "Người thử"}}}}}}});
        QTRY_VERIFY_WITH_TIMEOUT(run.hasSignal(401), 5000);

        double callId = 0;
        for (const QJsonObject& f : run.frames) {
            if (f.value("type").toString() == "sendSignal" && f.value("command").toInt() == 401) {
                callId = f.value("data").toObject().value("callId").toDouble();
            }
        }
        const QString relayAddr = QStringLiteral("127.0.0.1:%1").arg(relay.localPort());
        run.write(QJsonObject{{"type", "recvSignal"}, {"command", 401},
                              {"data", QJsonObject{{"status", 0}, {"sessId", "S" + QString(40, QLatin1Char('r'))},
                                                   {"fromId", "111111111"}, {"toId", "222222222"},
                                                   {"servers", QJsonArray{QJsonObject{{"rtpaddr", relayAddr},
                                                                                       {"rtcpaddr", relayAddr}}}}}}});
        QTRY_VERIFY_WITH_TIMEOUT(run.hasSignal(416), 8000);
        QTRY_VERIFY_WITH_TIMEOUT(pingCount >= 2, 3000);

        const int pingsBeforeAnswer = pingCount;
        run.write(QJsonObject{{"type", "control"},
                              {"data", QJsonObject{{"act", "answer"},
                                                   {"data", QJsonObject{{"callId", callId}, {"status", 0},
                                                                        {"params", QJsonObject{{"status", 0}, {"rtpSerIp", relayAddr}}}}}}}});
        QTRY_VERIFY_WITH_TIMEOUT(run.hasSignal(408), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(pingCount > pingsBeforeAnswer, 3000);

        run.write(QJsonObject{{"type", "control"},
                              {"data", QJsonObject{{"act", "end_call"}, {"data", QJsonObject{{"callId", callId}}}}}});
        QTRY_VERIFY_WITH_TIMEOUT(endCallCount >= 1, 5000);
        const int pingsAtEnd = pingCount;
        QTest::qWait(150);
        QCOMPARE(pingCount, pingsAtEnd);

        run.proc.terminate();
        if (!run.proc.waitForFinished(3000)) run.proc.kill();
    }

    void uiHangupAfterAcceptAndOutgoing() {
        QTcpServer recvSrv;
        QTcpServer sendSrv;
        QTcpServer uiSrv;
        QVERIFY(recvSrv.listen(QHostAddress::LocalHost, 0));
        QVERIFY(sendSrv.listen(QHostAddress::LocalHost, 0));
        QVERIFY(uiSrv.listen(QHostAddress::LocalHost, 0));

        QList<QJsonObject> frames;
        QList<QJsonObject> uiMsgs;
        QTcpSocket* engineSend = nullptr;
        QTcpSocket* uiSock = nullptr;
        QByteArray uiBuf;
        bool uiAuthed = false;
        FrameParser parser(m_key, true, [&frames](const IpcFrame& f) {
            if (!f.isToken && !f.isError && f.json.isObject()) frames.append(f.json.toObject());
        });

        connect(&recvSrv, &QTcpServer::newConnection, this, [&] {
            QTcpSocket* s = recvSrv.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [&parser, s] { parser.push(s->readAll()); });
        });
        connect(&sendSrv, &QTcpServer::newConnection, this, [&] { engineSend = sendSrv.nextPendingConnection(); });
        connect(&uiSrv, &QTcpServer::newConnection, this, [&] {
            uiSock = uiSrv.nextPendingConnection();
            connect(uiSock, &QTcpSocket::readyRead, uiSock, [&] {
                uiBuf += uiSock->readAll();
                for (;;) {
                    const int nl = uiBuf.indexOf('\n');
                    if (nl < 0) break;
                    const QByteArray line = uiBuf.left(nl);
                    uiBuf.remove(0, nl + 1);
                    if (!uiAuthed) {
                        if (line == "TKN-ui") uiAuthed = true;
                        continue;
                    }
                    const QJsonDocument d = QJsonDocument::fromJson(line);
                    if (d.isObject()) uiMsgs.append(d.object());
                }
            });
        });

        QProcess proc;
        proc.setProcessChannelMode(QProcess::ForwardedErrorChannel);
        proc.setProcessEnvironment(engineEnv("TKN-ui"));
        proc.start(QStringLiteral(ZCALL_ENGINE_BIN),
                   {QStringLiteral("--key-file"), m_dir.filePath(QStringLiteral("transport.key")),
                    QStringLiteral("--recv"), QString::number(recvSrv.serverPort()),
                    QStringLiteral("--send"), QString::number(sendSrv.serverPort()),
                    QStringLiteral("--ui-port"), QString::number(uiSrv.serverPort()),
                    QStringLiteral("--media"), QStringLiteral("stub"),
                    QStringLiteral("--group")});
        QVERIFY(proc.waitForStarted(5000));
        QTRY_VERIFY_WITH_TIMEOUT(engineSend != nullptr && uiSock != nullptr && uiAuthed, 10000);

        auto sendFrame = [&](const QJsonObject& f) {
            engineSend->write(ipcEncrypt(QJsonDocument(f).toJson(QJsonDocument::Compact), m_key) + '$');
            engineSend->flush();
        };
        auto sendUi = [&](const QJsonObject& a) {
            uiSock->write(QJsonDocument(a).toJson(QJsonDocument::Compact) + '\n');
            uiSock->flush();
        };
        auto hasSignal = [&](int cmd) {
            for (const QJsonObject& f : frames)
                if (f.value("type").toString() == "sendSignal" && f.value("command").toInt() == cmd) return true;
            return false;
        };
        auto findSignal = [&](int cmd) -> QJsonObject {
            for (const QJsonObject& f : frames)
                if (f.value("type").toString() == "sendSignal" && f.value("command").toInt() == cmd) return f;
            return {};
        };
        auto hasUpdate = [&](const QString& cmd, const QString& stateVal = QString()) {
            for (const QJsonObject& f : frames) {
                if (f.value("type").toString() == "update" && f.value("command").toString() == cmd) {
                    if (stateVal.isEmpty() || f.value("data").toObject().value("state").toString() == stateVal) return true;
                }
            }
            return false;
        };
        auto hasUiPhase = [&](const QString& phase) {
            for (const QJsonObject& m : uiMsgs)
                if (m.value("type").toString() == "state" && m.value("phase").toString() == phase) return true;
            return false;
        };
        auto hasUiClose = [&]() {
            for (const QJsonObject& m : uiMsgs)
                if (m.value("type").toString() == "close") return true;
            return false;
        };

        QTRY_VERIFY_WITH_TIMEOUT(hasUpdate(QStringLiteral("native-ready")), 10000);

        frames.clear();
        uiMsgs.clear();
        sendFrame(QJsonObject{
            {"type", "control"},
            {"data", QJsonObject{
                {"act", "request"},
                {"data", QJsonObject{
                    {"callId", 1234567890},
                    {"uidN", "999001"},
                    {"uidFrom", 999001},
                    {"uidTo", 111111},
                    {"session", "S" + QString(40, QLatin1Char('a'))},
                    {"rtpAddress", "10.0.0.1:4200"},
                    {"rtcpAddress", "10.0.0.1:4201"},
                    {"params", QJsonObject{{"Dname", "Caller One"}, {"extendData", QJsonObject{{"callType", 1}}}}}
                }}
            }}
        });
        auto hasUiMicAutoGain = [&](bool expected) {
            for (const QJsonObject& m : uiMsgs) {
                if (m.value("type").toString() == "state" && m.contains("micAutoGain")
                    && m.value("micAutoGain").toBool() == expected) {
                    return true;
                }
            }
            return false;
        };
        QTRY_VERIFY_WITH_TIMEOUT(hasUiPhase(QStringLiteral("incoming")) && hasUiMicAutoGain(true), 5000);
        uiMsgs.clear();
        sendUi(QJsonObject{{"action", "micAutoGain"}, {"on", false}});
        sendUi(QJsonObject{{"action", "accept"}, {"camStartOff", false}});
        QTRY_VERIFY_WITH_TIMEOUT(hasSignal(402) && hasUiPhase(QStringLiteral("connected")) && hasUiMicAutoGain(false), 5000);

        frames.clear();
        uiMsgs.clear();
        sendUi(QJsonObject{{"action", "hangup"}});
        QTRY_VERIFY_WITH_TIMEOUT(hasSignal(409), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(hasSignal(406) && hasUpdate(QStringLiteral("callState"), QStringLiteral("free")) && hasUiClose(), 5000);
        const QJsonObject sig409 = findSignal(409).value("data").toObject();
        QCOMPARE(sig409.value("toId").toString(), QStringLiteral("999001"));
        QCOMPARE(sig409.value("callId").toDouble(), 1234567890.0);

        frames.clear();
        uiMsgs.clear();
        sendFrame(QJsonObject{
            {"type", "request"},
            {"command", "makeCall"},
            {"data", QJsonObject{{"type", 1}, {"partner", QJsonArray{QJsonObject{{"id", "999002"}, {"name", "Callee Two"}}}}}}
        });
        QTRY_VERIFY_WITH_TIMEOUT(hasSignal(401), 5000);
        sendFrame(QJsonObject{
            {"type", "recvSignal"},
            {"command", 401},
            {"data", QJsonObject{
                {"status", 0},
                {"sessId", "S" + QString(40, QLatin1Char('b'))},
                {"fromId", "111111"},
                {"toId", "999002"},
                {"servers", QJsonArray{QJsonObject{{"rtpaddr", "10.0.0.1:4200"}, {"rtcpaddr", "10.0.0.1:4201"}}}}
            }}
        });
        QTRY_VERIFY_WITH_TIMEOUT(hasSignal(416), 5000);
        uiMsgs.clear();
        sendUi(QJsonObject{{"action", "hangup"}});
        QTRY_VERIFY_WITH_TIMEOUT(hasSignal(405) && hasSignal(406) && hasUiClose(), 5000);

        frames.clear();
        uiMsgs.clear();
        sendFrame(QJsonObject{
            {"type", "request"},
            {"command", "makeCall"},
            {"data", QJsonObject{{"type", 1}, {"partner", QJsonArray{QJsonObject{{"id", "999003"}, {"name", "Callee Three"}}}}}}
        });
        QTRY_VERIFY_WITH_TIMEOUT(hasSignal(401), 5000);
        const double outCallId = findSignal(401).value("data").toObject().value("callId").toDouble();
        sendFrame(QJsonObject{
            {"type", "recvSignal"},
            {"command", 401},
            {"data", QJsonObject{
                {"status", 0},
                {"sessId", "S" + QString(40, QLatin1Char('c'))},
                {"fromId", "111111"},
                {"toId", "999003"},
                {"servers", QJsonArray{QJsonObject{{"rtpaddr", "10.0.0.1:4200"}, {"rtcpaddr", "10.0.0.1:4201"}}}}
            }}
        });
        QTRY_VERIFY_WITH_TIMEOUT(hasSignal(416), 5000);
        sendFrame(QJsonObject{
            {"type", "control"},
            {"data", QJsonObject{
                {"act", "answer"},
                {"data", QJsonObject{
                    {"callId", outCallId},
                    {"status", 0},
                    {"params", QJsonObject{{"status", 0}, {"rtpSerIp", "10.0.0.1:4200"}}}
                }}
            }}
        });
        QTRY_VERIFY_WITH_TIMEOUT(hasSignal(408) && hasUiPhase(QStringLiteral("connected")), 5000);
        frames.clear();
        uiMsgs.clear();
        sendUi(QJsonObject{{"action", "hangup"}});
        QTRY_VERIFY_WITH_TIMEOUT(hasSignal(409) && hasSignal(406) && hasUiClose(), 5000);
        QCOMPARE(findSignal(409).value("data").toObject().value("toId").toString(), QStringLiteral("999003"));

        frames.clear();
        uiMsgs.clear();
        sendFrame(QJsonObject{
            {"type", "control"},
            {"data", QJsonObject{
                {"act", "group_request"},
                {"data", QJsonObject{
                    {"id", 1456789012},
                    {"hostCall", 777001},
                    {"groupId", 888001},
                    {"receiverId", 111111},
                    {"callType", 1},
                    {"groupName", "Group Test"},
                    {"callSetting", QJsonObject{
                        {"session", "S" + QString(40, QLatin1Char('g'))},
                        {"servers", QJsonArray{QJsonObject{{"rtpaddr", "10.0.0.1:4200"}, {"rtcpaddr", "10.0.0.1:4201"}}}}
                    }}
                }}
            }}
        });
        QTRY_VERIFY_WITH_TIMEOUT(hasUiPhase(QStringLiteral("incoming")), 5000);
        sendUi(QJsonObject{{"action", "accept"}, {"camStartOff", false}});
        QTRY_VERIFY_WITH_TIMEOUT(hasSignal(12436) && hasUiPhase(QStringLiteral("connecting")), 5000);
        sendFrame(QJsonObject{
            {"type", "control"},
            {"data", QJsonObject{
                {"act", "group_broadcast"},
                {"data", QJsonObject{{"callId", 1456789012}, {"userId", 777001}, {"callState", 3}, {"audioState", 0}, {"videoState", 1}}}
            }}
        });
        QTRY_VERIFY_WITH_TIMEOUT(hasUiPhase(QStringLiteral("connected")), 5000);
        frames.clear();
        uiMsgs.clear();
        sendUi(QJsonObject{{"action", "hangup"}});
        QTRY_VERIFY_WITH_TIMEOUT(hasSignal(12438) && hasSignal(12446) && hasUiClose(), 5000);

        frames.clear();
        uiMsgs.clear();
        sendUi(QJsonObject{{"action", "hangup"}});
        QTRY_VERIFY_WITH_TIMEOUT(hasUiClose() && hasUpdate(QStringLiteral("callState"), QStringLiteral("free")), 5000);

        frames.clear();
        uiMsgs.clear();
        sendFrame(QJsonObject{
            {"type", "control"},
            {"data", QJsonObject{
                {"act", "request"},
                {"data", QJsonObject{
                    {"callId", 1357924680},
                    {"uidN", "999004"},
                    {"uidFrom", "999004"},
                    {"uidTo", "111111"},
                    {"session", "S" + QString(40, QLatin1Char('d'))},
                    {"rtpAddress", "10.0.0.1:4200"},
                    {"rtcpAddress", "10.0.0.1:4201"},
                    {"params", QJsonObject{
                        {"Dname", "Caller Four"},
                        {"extendData", QJsonObject{{"callType", 0}}}
                    }}
                }}
            }}
        });
        QTRY_VERIFY_WITH_TIMEOUT(hasUiPhase(QStringLiteral("incoming")), 5000);
        uiMsgs.clear();
        sendFrame(QJsonObject{
            {"type", "control"},
            {"data", QJsonObject{
                {"act", "end_call"},
                {"data", QJsonObject{{"callId", QJsonValue::Null}}}
            }}
        });
        QTRY_VERIFY_WITH_TIMEOUT(hasUiClose() && hasUpdate(QStringLiteral("callState"), QStringLiteral("free")), 5000);

        frames.clear();
        uiMsgs.clear();
        sendFrame(QJsonObject{
            {"type", "request"},
            {"command", "makeCall"},
            {"data", QJsonObject{{"type", 1}, {"partner", QJsonArray{QJsonObject{{"id", "999005"}, {"name", "Callee Five"}}}}}}
        });
        QTRY_VERIFY_WITH_TIMEOUT(hasSignal(401), 5000);
        sendFrame(QJsonObject{
            {"type", "recvSignal"},
            {"command", 401},
            {"data", QJsonObject{
                {"status", 0},
                {"sessId", "S" + QString(40, QLatin1Char('e'))},
                {"fromId", "111111"},
                {"toId", "999005"},
                {"servers", QJsonArray{QJsonObject{{"rtpaddr", "10.0.0.1:4200"}, {"rtcpaddr", "10.0.0.1:4201"}}}}
            }}
        });
        QTRY_VERIFY_WITH_TIMEOUT(hasSignal(416), 5000);
        uiMsgs.clear();
        sendFrame(QJsonObject{
            {"type", "control"},
            {"data", QJsonObject{
                {"act", "endcall"},
                {"data", QJsonObject{{"callId", QJsonValue::Null}}}
            }}
        });
        QTRY_VERIFY_WITH_TIMEOUT(hasUiClose() && hasUpdate(QStringLiteral("callState"), QStringLiteral("free")), 5000);

        proc.terminate();
        if (!proc.waitForFinished(3000)) proc.kill();
    }

    void groupShareStopKeepsMediaSessionOpen() {
        constexpr uint32_t kLocalUid = 111111111;
        constexpr uint32_t kShareUid = 777;
        constexpr uint32_t kCallId = 1234567890;
        constexpr uint32_t kCallToken = 0x11223344u;
        constexpr uint32_t kFirstShareToken = 0x55660001u;
        constexpr uint32_t kSecondShareToken = 0x55660002u;

        qputenv("ZCALL_GROUP_PING_MS", "40");
        const auto restoreEnv = qScopeGuard([] { qunsetenv("ZCALL_GROUP_PING_MS"); });

        uint32_t shareToken = kFirstShareToken;
        QList<Unwrapped> packets;
        QUdpSocket relay;
        QVERIFY(relay.bind(QHostAddress::LocalHost, 0));
        connect(&relay, &QUdpSocket::readyRead, this, [&] {
            while (relay.hasPendingDatagrams()) {
                QByteArray buf(int(relay.pendingDatagramSize()), Qt::Uninitialized);
                QHostAddress addr;
                quint16 port = 0;
                relay.readDatagram(buf.data(), buf.size(), &addr, &port);
                const auto p = unwrapPacket(buf);
                if (!p) continue;
                packets.append(*p);
                if (p->msgType != MsgType::Control || (p->cmd != Cmd::InitCallCaller && p->cmd != Cmd::InitCallCallee)) continue;
                ControlHeader h;
                h.msgType = MsgType::ServerReply;
                h.magic = kMagicByte;
                h.cmd = p->cmd;
                h.subCmd = p->subCmd;
                const uint32_t token = p->uid == kShareUid ? shareToken : kCallToken;
                relay.writeDatagram(buildControlHeader(h) + le32(0) + le32(p->callId.value_or(0)) + le32(token)
                                        + u16String(QByteArray("203.0.113.9|5")),
                                    addr, port);
            }
        });
        const auto saw = [&packets](int msgType, uint32_t token, int cmd) {
            return std::any_of(packets.cbegin(), packets.cend(), [=](const Unwrapped& p) {
                return p.msgType == msgType && p.token == token && p.cmd == cmd;
            });
        };
        const auto endCalls = [&packets] {
            QList<Unwrapped> out;
            for (const Unwrapped& p : std::as_const(packets))
                if (p.msgType == MsgType::Control && p.cmd == Cmd::EndCall) out.append(p);
            return out;
        };
        const auto sharePackets = [&packets] {
            return int(std::count_if(packets.cbegin(), packets.cend(), [](const Unwrapped& p) {
                return p.uid == kShareUid || p.token == kFirstShareToken || p.token == kSecondShareToken;
            }));
        };
        const OutVideoFrame keyFrame{true, QByteArray::fromHex("0000000165888421a0"), true, 640, 360};

        ZrtcMedia media(true);
        const QString relayAddr = QStringLiteral("127.0.0.1:%1").arg(relay.localPort());
        NegotiatedParams params;
        params.group = true;
        params.host = true;
        params.role = QStringLiteral("caller");
        params.sessId = QString(41, QLatin1Char('g'));
        params.callId = kCallId;
        params.hostCall = kLocalUid;
        params.localUid = kLocalUid;
        params.servers = QJsonArray{QJsonObject{{"rtpaddr", relayAddr}}};
        media.onNegotiated(params);
        bool ready = false;
        media.prepare(params.role, [&ready](std::optional<InitReply> reply) { ready = reply.has_value(); });
        QTRY_VERIFY_WITH_TIMEOUT(ready, 5000);
        media.start(params.role, relayAddr);
        QTRY_VERIFY_WITH_TIMEOUT(saw(MsgType::Control, kCallToken, Cmd::InitZaviPing), 5000);

        media.startShare(kShareUid);
        QTRY_VERIFY_WITH_TIMEOUT(saw(MsgType::Control, kFirstShareToken, Cmd::InitZaviPing), 5000);
        media.sendVideoFrame(keyFrame);
        QTRY_VERIFY_WITH_TIMEOUT(saw(MsgType::VideoRtp, kFirstShareToken, -1), 5000);

        media.stopShare();
        QTest::qWait(100);
        const int afterStop = sharePackets();
        QTest::qWait(200);
        QCOMPARE(sharePackets(), afterStop);
        QVERIFY(endCalls().isEmpty());

        shareToken = kSecondShareToken;
        media.startShare(kShareUid);
        QTRY_VERIFY_WITH_TIMEOUT(saw(MsgType::Control, kSecondShareToken, Cmd::InitZaviPing), 5000);
        media.sendVideoFrame(keyFrame);
        QTRY_VERIFY_WITH_TIMEOUT(saw(MsgType::VideoRtp, kSecondShareToken, -1), 5000);

        media.stop();
        QTRY_VERIFY_WITH_TIMEOUT(!endCalls().isEmpty(), 5000);
        QTest::qWait(100);
        const QList<Unwrapped> ends = endCalls();
        QCOMPARE(int(ends.size()), 1);
        QCOMPARE(ends.first().uid, kLocalUid);
        QCOMPARE(ends.first().token, kCallToken);
        QCOMPARE(ends.first().callId.value_or(0), kCallId);
    }

    void zrtcHangupAfterInitDoesNotCrash() {
        QUdpSocket relay;
        QVERIFY(relay.bind(QHostAddress::LocalHost, 0));
        connect(&relay, &QUdpSocket::readyRead, this, [&] {
            while (relay.hasPendingDatagrams()) {
                QByteArray buf(int(relay.pendingDatagramSize()), Qt::Uninitialized);
                QHostAddress addr;
                quint16 port = 0;
                relay.readDatagram(buf.data(), buf.size(), &addr, &port);
                if (buf.size() < kControlHeaderLen || u8at(buf, 0) != MsgType::Control) continue;
                const int cmd = rd16le(buf, 18);
                if (cmd == Cmd::InitCallCaller || cmd == Cmd::InitCallCallee) {
                    ControlHeader h;
                    h.msgType = MsgType::ServerReply;
                    h.magic = u8at(buf, 1);
                    h.cmd = cmd;
                    h.subCmd = u8at(buf, 20);
                    QByteArray reply = buildControlHeader(h) + le32(0) + le32(rd32le(buf, kControlHeaderLen + 0)) +
                                       le32(0x44556677u) + u16String(QByteArray("203.0.113.9|5"));
                    relay.writeDatagram(reply, addr, port);
                }
            }
        });

        EngineRun run;
        QTcpServer uiSrv;
        QVERIFY(run.recv.listen(QHostAddress::LocalHost, 0));
        QVERIFY(run.send.listen(QHostAddress::LocalHost, 0));
        QVERIFY(uiSrv.listen(QHostAddress::LocalHost, 0));
        run.key = m_key;
        run.parser = std::make_unique<FrameParser>(run.key, true, [&run](const IpcFrame& f) {
            if (!f.isToken && !f.isError && f.json.isObject()) run.frames.append(f.json.toObject());
        });
        connect(&run.recv, &QTcpServer::newConnection, this, [&run] {
            QTcpSocket* s = run.recv.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [&run, s] { run.parser->push(s->readAll()); });
        });
        connect(&run.send, &QTcpServer::newConnection, this, [&run] { run.out = run.send.nextPendingConnection(); });

        QTcpSocket* uiSock = nullptr;
        QByteArray uiBuf;
        QList<QJsonObject> uiMsgs;
        bool uiAuthed = false;
        connect(&uiSrv, &QTcpServer::newConnection, this, [&] {
            uiSock = uiSrv.nextPendingConnection();
            uiSock->setParent(&uiSrv);
            connect(uiSock, &QTcpSocket::readyRead, this, [&] {
                uiBuf += uiSock->readAll();
                if (!uiAuthed) {
                    const int nl = uiBuf.indexOf('\n');
                    if (nl < 0) return;
                    uiBuf.remove(0, nl + 1);
                    uiAuthed = true;
                }
                for (int nl = uiBuf.indexOf('\n'); nl >= 0; nl = uiBuf.indexOf('\n')) {
                    const QByteArray line = uiBuf.left(nl).trimmed();
                    uiBuf.remove(0, nl + 1);
                    if (!line.isEmpty()) uiMsgs.append(QJsonDocument::fromJson(line).object());
                }
            });
        });

        run.proc.setProcessEnvironment(engineEnv("UI-zrtc"));
        run.proc.start(QStringLiteral(ZCALL_ENGINE_BIN),
                       {QStringLiteral("--key-file"), m_dir.filePath(QStringLiteral("transport.key")),
                        QStringLiteral("--recv"), QString::number(run.recv.serverPort()),
                        QStringLiteral("--send"), QString::number(run.send.serverPort()),
                        QStringLiteral("--ui-port"), QString::number(uiSrv.serverPort()),
                        QStringLiteral("--media"), QStringLiteral("zrtc"),
                        QStringLiteral("--send-udp"),
                        QStringLiteral("--group")});
        QVERIFY(run.proc.waitForStarted(5000));
        QTRY_VERIFY_WITH_TIMEOUT(run.out != nullptr && uiSock != nullptr && uiAuthed, 10000);
        QTRY_VERIFY_WITH_TIMEOUT(run.hasUpdate(QStringLiteral("native-ready")), 10000);

        run.write(QJsonObject{
            {"type", "request"},
            {"command", "makeCall"},
            {"data", QJsonObject{{"type", 1}, {"partner", QJsonArray{QJsonObject{{"id", "999777"}, {"name", "Peer ZRTC"}}}}}}
        });
        QTRY_VERIFY_WITH_TIMEOUT(run.hasSignal(401), 5000);
        double callId = 0;
        for (const QJsonObject& f : run.frames)
            if (f.value("type") == QLatin1String("sendSignal") && f.value("command").toInt() == 401)
                callId = f.value("data").toObject().value("callId").toDouble();
        QVERIFY(callId > 0);

        const QString relayEp = QStringLiteral("127.0.0.1:%1").arg(relay.localPort());
        run.write(QJsonObject{
            {"type", "recvSignal"},
            {"command", 401},
            {"data", QJsonObject{
                {"status", 0},
                {"sessId", "S" + QString(40, QLatin1Char('z'))},
                {"fromId", "111111"},
                {"toId", "999777"},
                {"servers", QJsonArray{QJsonObject{{"rtpaddr", relayEp}, {"rtcpaddr", relayEp}}}}
            }}
        });
        QTRY_VERIFY_WITH_TIMEOUT(run.hasSignal(416), 8000);
        QTest::qWait(150);

        run.write(QJsonObject{
            {"type", "control"},
            {"data", QJsonObject{
                {"act", "answer"},
                {"data", QJsonObject{
                    {"callId", callId},
                    {"status", 0},
                    {"params", QJsonObject{{"status", 0}, {"rtpSerIp", relayEp}}}
                }}
            }}
        });
        QTRY_VERIFY_WITH_TIMEOUT(run.hasSignal(408), 5000);
        auto hasUiType = [&](const QString& type, const QString& phase = QString()) {
            for (const QJsonObject& m : uiMsgs)
                if (m.value("type").toString() == type && (phase.isEmpty() || m.value("phase").toString() == phase))
                    return true;
            return false;
        };
        QTRY_VERIFY_WITH_TIMEOUT(hasUiType(QStringLiteral("state"), QStringLiteral("connected")), 5000);

        run.frames.clear();
        uiMsgs.clear();
        uiSock->write(QJsonDocument(QJsonObject{{"action", "hangup"}}).toJson(QJsonDocument::Compact) + '\n');
        uiSock->flush();

        QTRY_VERIFY_WITH_TIMEOUT(run.hasSignal(409) && run.hasSignal(406) && run.hasUpdate(QStringLiteral("bubble"))
                                     && run.hasUpdate(QStringLiteral("callState")) && hasUiType(QStringLiteral("close")),
                                 5000);
        QCOMPARE(run.proc.state(), QProcess::Running);

        run.proc.terminate();
        if (!run.proc.waitForFinished(3000)) run.proc.kill();
    }

    void sigtermExitsCleanlyWithoutDeadlock() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray key = QByteArray::fromBase64(QByteArray(kKeyB64));
        QFile keyFile(dir.filePath(QStringLiteral("transport.key")));
        QVERIFY(keyFile.open(QIODevice::WriteOnly));
        keyFile.write(kKeyB64);
        keyFile.close();

        EngineRun run;
        run.key = key;
        run.parser = std::make_unique<FrameParser>(key, true, [&run](const IpcFrame& f) {
            if (!f.isToken && !f.isError && f.json.isObject()) run.frames.append(f.json.toObject());
        });
        QVERIFY(run.recv.listen(QHostAddress::LocalHost, 0));
        QVERIFY(run.send.listen(QHostAddress::LocalHost, 0));
        QObject::connect(&run.recv, &QTcpServer::newConnection, &run.recv, [&run] {
            QTcpSocket* s = run.recv.nextPendingConnection();
            QObject::connect(s, &QTcpSocket::readyRead, s, [&run, s] { run.parser->push(s->readAll()); });
        });
        QObject::connect(&run.send, &QTcpServer::newConnection, &run.send, [&run] {
            run.out = run.send.nextPendingConnection();
            run.out->setParent(&run.send);
        });

        run.proc.setProcessChannelMode(QProcess::ForwardedErrorChannel);
        run.proc.setProcessEnvironment(engineEnv(nullptr));
        run.proc.start(QStringLiteral(ZCALL_ENGINE_BIN),
                       {QStringLiteral("--key-file"), dir.filePath(QStringLiteral("transport.key")),
                        QStringLiteral("--recv"), QString::number(run.recv.serverPort()),
                        QStringLiteral("--send"), QString::number(run.send.serverPort()),
                        QStringLiteral("--media"), QStringLiteral("stub"),
                        QStringLiteral("--no-window")});
        QVERIFY(run.proc.waitForStarted(5000));
        QTRY_VERIFY_WITH_TIMEOUT(run.out != nullptr && run.hasUpdate(QStringLiteral("native-ready")), 10000);

        run.proc.terminate();
        QVERIFY(run.proc.waitForFinished(1200));
        QCOMPARE(run.proc.exitStatus(), QProcess::NormalExit);
        QCOMPARE(run.proc.exitCode(), 0);
    }

    void microphoneStaysMutedWhileOnHold() {
        QList<QJsonObject> frames;
        MuteProbe media;
        HeadlessUi ui;
        EngineCore core([&frames](const QJsonObject& f) { frames.append(f); }, &media, &ui, false);
        const auto peerMicState = [&frames]() {
            int state = -1;
            for (const QJsonObject& f : std::as_const(frames)) {
                const QJsonObject data = f.value("data").toObject();
                if (f.value("command").toInt() == 12006 && data.value("isOnMic").toInt() >= 0) state = data.value("isOnMic").toInt();
            }
            return state;
        };
        const auto holdReply = [&core](int command) {
            core.onZaloFrame(QJsonObject{{"type", "recvSignal"}, {"command", command}, {"data", QJsonObject{{"callId", 1234567890}}}});
        };

        core.onZaloFrame(QJsonObject{
            {"type", "control"},
            {"data", QJsonObject{{"act", "request"},
                                 {"data", QJsonObject{{"callId", 1234567890}, {"uidN", "999001"}, {"uidFrom", 999001}, {"uidTo", 111111},
                                                      {"session", QString(41, QLatin1Char('a'))},
                                                      {"rtpAddress", "10.0.0.1:4200"}, {"rtcpAddress", "10.0.0.1:4201"},
                                                      {"params", QJsonObject{{"extendData", QJsonObject{{"callType", 0}}}}}}}}}});
        core.answer();
        QVERIFY(media.ready != nullptr);
        core.uiMute(true);
        frames.clear();
        media.ready(std::nullopt);
        QVERIFY(media.started);
        QVERIFY(media.muted);
        QCOMPARE(peerMicState(), 1);

        core.uiMute(false);
        QVERIFY(!media.muted);
        QCOMPARE(peerMicState(), 0);

        core.uiHold(true);
        holdReply(411);
        QVERIFY(media.muted);
        QCOMPARE(peerMicState(), 1);

        core.uiMute(true);
        core.uiMute(false);
        QVERIFY(media.muted);
        QCOMPARE(peerMicState(), 1);

        core.uiHold(false);
        QVERIFY(media.muted);
        holdReply(413);
        QVERIFY(!media.muted);
        QCOMPARE(peerMicState(), 0);

        core.uiHold(true);
        holdReply(411);
        core.uiMute(true);
        core.uiHold(false);
        holdReply(413);
        QVERIFY(media.muted);
        QCOMPARE(peerMicState(), 1);
    }

    void groupInviteAsksOnceAndFollowsTheAnswer() {
        GroupHost host;
        host.begin(4);
        QCOMPARE(host.ui.stateOf(QStringLiteral("Fixture A")), QStringLiteral("incall"));
        QCOMPARE(host.ui.invite, (QJsonObject{{"busy", QJsonArray{host.a}}, {"room", 2}}));

        const QJsonArray people{GroupHost::person(host.b, "Fixture B"), GroupHost::person(host.b, "Fixture B"),
                                GroupHost::person(host.a, "Fixture A")};
        host.core.uiInvite(people);
        host.core.uiInvite(people);
        const QList<QJsonObject> sent = host.signalsOf(12435);
        QCOMPARE(sent.size(), 1);
        QCOMPARE(sent.first().keys(), (QStringList{"callId", "callType", "calleeId", "data", "hostCall", "partners", "session"}));
        QCOMPARE(sent.first().value("callId").toDouble(), host.callId);
        QCOMPARE(sent.first().value("callType").toInt(), 1);
        QCOMPARE(sent.first().value("calleeId").toString(), host.b);
        QCOMPARE(sent.first().value("hostCall").toInt(), 900);
        QCOMPARE(sent.first().value("session").toString(), QStringLiteral("s-1"));
        QCOMPARE(QJsonDocument::fromJson(sent.first().value("partners").toString().toUtf8()).array(), QJsonArray{host.b});
        QCOMPARE(QJsonDocument::fromJson(sent.first().value("data").toString().toUtf8()).object(),
                 (QJsonObject{{"groupId", "g-1"}, {"groupName", "Fixture Group"}, {"hostCall", 900}, {"maxUsers", 4},
                              {"noiseId", QJsonArray{host.b}}}));
        QCOMPARE(host.ui.stateOf(QStringLiteral("Fixture B")), QStringLiteral("calling"));
        QCOMPARE(host.ui.invite.value("room").toInt(), 1);

        host.matched(host.b, 502);
        QCOMPARE(host.ui.stateOf(QStringLiteral("Fixture B")), QStringLiteral("calling"));
        host.control("group_ring_ring", 502);
        QCOMPARE(host.ui.stateOf(QStringLiteral("Fixture B")), QStringLiteral("ringing"));
        host.control("group_answer", 502);
        QCOMPARE(host.ui.stateOf(QStringLiteral("Fixture B")), QStringLiteral("incall"));
        QVERIFY(host.ui.notices.isEmpty());

        host.core.uiInvite({GroupHost::person(host.c, "Fixture C")});
        QCOMPARE(host.ui.invite.value("room").toInt(), 0);
        host.core.uiInvite({GroupHost::person(QStringLiteral("4444444444444444444"), "Fixture D")});
        QCOMPARE(host.signalsOf(12435).size(), 2);
        QCOMPARE(host.ui.notices, QStringList{"groupFull:"});
        QCOMPARE(host.ui.stateOf(QStringLiteral("Fixture D")), QString());
    }

    void groupInviteShowsWhyNobodyCame() {
        GroupHost host;
        host.begin(8);
        const QJsonArray person{GroupHost::person(host.c, "Fixture C")};
        const QString name = QStringLiteral("Fixture C");

        host.core.uiInvite(person);
        host.reply(12435, QJsonObject{{"calleeId", host.c}, {"status", -1}, {"failed", true}});
        QCOMPARE(host.ui.stateOf(name), QString());
        QCOMPARE(host.ui.notices, QStringList{"groupInviteFailed:Fixture C"});

        host.core.uiInvite(person);
        host.matched(host.c, 503);
        host.control("group_ring_ring", 503);
        host.control("group_reject", 503);
        QCOMPARE(host.ui.stateOf(name), QString());
        QCOMPARE(host.ui.notices.last(), QStringLiteral("memberDeclined:Fixture C"));
        QCOMPARE(host.ui.invite.value("busy").toArray(), QJsonArray{host.a});

        host.core.uiInvite(person);
        QCOMPARE(host.signalsOf(12435).size(), 3);
        QCOMPARE(host.ui.stateOf(name), QStringLiteral("calling"));
        host.matched(host.c, 503);
        const QJsonObject present{{"data", QJsonObject{{"error", 0}, {"partnerInfo", QJsonArray{QJsonObject{{"userId", 501}, {"callState", 3}}}}}}};
        host.time += 40000;
        host.reply(12097, present);
        QCOMPARE(host.ui.stateOf(name), QStringLiteral("calling"));
        host.time += 11000;
        host.reply(12097, present);
        QCOMPARE(host.ui.stateOf(name), QString());
        QCOMPARE(host.ui.notices.last(), QStringLiteral("memberNoAnswer:Fixture C"));
        QCOMPARE(host.ui.stateOf(QStringLiteral("Fixture A")), QStringLiteral("incall"));
        QVERIFY(host.core.inCall());
    }

    void groupGuestSeesNewPeopleButCannotInvite() {
        GroupHost guest;
        guest.callId = 77;
        guest.control("group_request", 501, QJsonObject{
            {"receiverId", 900}, {"hostCall", 501}, {"groupId", 5}, {"groupName", "Fixture Group"},
            {"callSetting", QJsonObject{{"session", "s-1"}, {"servers", QJsonArray{QJsonObject{{"rtpaddr", "10.0.0.1:4200"}}}}}},
            {"partnerInfo", QJsonArray{QJsonObject{{"userId", 501}, {"name", "Fixture A"}, {"callState", 3}}}}});
        QVERIFY(guest.ui.accept != nullptr);
        guest.ui.accept(false);
        QVERIFY(guest.media.ready != nullptr);
        guest.media.ready(std::nullopt);
        guest.core.uiInvite({GroupHost::person(guest.b, "Fixture B")});
        QVERIFY(guest.signalsOf(12435).isEmpty());
        QVERIFY(guest.ui.invite.isEmpty());

        guest.control("group_add_user", 501, QJsonObject{
            {"toId", QJsonArray{504}},
            {"partnerInfo", QJsonArray{QJsonObject{{"userId", 504}, {"name", "Fixture D"}, {"callState", 0}}}}});
        QCOMPARE(guest.ui.stateOf(QStringLiteral("Fixture D")), QStringLiteral("calling"));
        guest.control("group_answer", 504);
        QCOMPARE(guest.ui.stateOf(QStringLiteral("Fixture D")), QStringLiteral("incall"));
    }

    void cleanupTestCase() {
        if (m_proc.state() != QProcess::NotRunning) {
            m_proc.terminate();
            if (!m_proc.waitForFinished(3000)) m_proc.kill();
        }
    }
};

QTEST_GUILESS_MAIN(TestCallEngine)
#include "test_call_engine.moc"
