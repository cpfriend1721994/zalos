#include "test_system_chat_support.h"
#include "core/views/chat_controller_views.h"

class TestSystemChatController : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testSubmitComposerEmptyInputReturnsFalse() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-ctl-me"));
        client.selectConversation(QStringLiteral("u-ctl-a"), QStringLiteral("Fixture Controller A"), QString());
        auto* controller = client.chatController();
        QVERIFY(controller != nullptr);
        QVERIFY(!controller->submitComposer(QString(), {}, {}));
        QVERIFY(!controller->submitComposer(QStringLiteral("   "), {}, {}));
    }

    void testSwitchConversationWithoutAnchorReturnsNoScrollRow() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-ctl-me"));
        client.selectConversation(QStringLiteral("u-ctl-b"), QStringLiteral("Fixture Controller B"), QString());
        const QVariantMap result = client.chatController()->switchConversation(QString(), QString());
        QCOMPARE(result.value(QStringLiteral("scrollRow")).toInt(), -1);
        QCOMPARE(result.value(QStringLiteral("stickToBottom")).toBool(), true);
    }

    void testSwitchConversationSavesPreviousDraft() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-ctl-me"));
        client.selectConversation(QStringLiteral("u-ctl-b"), QStringLiteral("Fixture Controller B"), QString());
        client.chatController()->switchConversation(QStringLiteral("u-ctl-a"), QStringLiteral("Fixture draft"));
        QCOMPARE(client.draftFor(QStringLiteral("u-ctl-a")), QStringLiteral("Fixture draft"));
    }

    void testMenuInfoForUnknownMessageHasNoMenu() {
        ZaloClient client;
        const QVariantMap info = client.chatController()->menuInfoFor(QStringLiteral("u-ctl-missing"));
        QCOMPARE(info.value(QStringLiteral("hasMenu")).toBool(), false);
    }
};

int runChatControllerTests(int argc, char** argv) {
    TestSystemChatController test;
    if (!systemClassSelected(test.metaObject(), argc, argv)) return 0;
    return QTest::qExec(&test, argc, argv);
}

#include "test_system_chat_controller.moc"
