#include <QSignalSpy>
#include <QTest>
#include "views/chat_scroll_views.h"

using Zalos::Core::Views::ChatRevealFlow;
using Zalos::Core::Views::ChatScrollPolicy;

namespace {

void applyLayout(ChatScrollPolicy& policy, int count)
{
    policy.setOriginY(0);
    policy.setTopMargin(16);
    policy.setBottomMargin(5);
    policy.setViewHeight(600);
    policy.setContentHeight(2000);
    policy.setCount(count);
}

}

class TestChatScrollPolicy : public QObject {
    Q_OBJECT

private slots:
    void stickFollowsEndAndReleasesOnScrollUp();
    void loadOlderOnlyNearTopWhenDetached();
    void loadingHeaderDoesNotAskForOlderAgain();
    void layoutBeforeTheViewHasASizeKeepsTheEnd();
    void newBelowCountsOnlyWhileDetached();
    void revealTargetClampsToContentBounds();
    void scrolledYClampsToScrollRange();
    void markerAndResetRows();
    void revealSettlesOnlyWhileIdle();
    void userScrollCancelsReveal();
    void revealFallsBackToClientIdOnce();
    void revealReportsKindAndIgnoresStaleReplies();
    void reactionWalkStopsAtBudget();
};

void TestChatScrollPolicy::revealFallsBackToClientIdOnce()
{
    ChatRevealFlow flow;
    QSignalSpy requested(&flow, &ChatRevealFlow::requested);
    QSignalSpy missing(&flow, &ChatRevealFlow::missing);
    QSignalSpy shown(&flow, &ChatRevealFlow::shown);
    flow.start(ChatRevealFlow::Jump, "m1", "c1", ChatRevealFlow::ClosePin);
    flow.resolve("m1", -1, QString());
    QCOMPARE(requested.count(), 2);
    QCOMPARE(requested.at(1).at(0).toString(), QString("c1"));
    flow.resolve("c1", 7, "m1-row");
    QCOMPARE(shown.count(), 1);
    QCOMPARE(shown.at(0), (QVariantList{7, QString("m1-row"), int(ChatRevealFlow::Jump), int(ChatRevealFlow::ClosePin)}));
    flow.start(ChatRevealFlow::Jump, "m2", "c2");
    flow.resolve("m2", -1, QString());
    flow.resolve("c2", -1, QString());
    QCOMPARE(missing.count(), 1);
    QCOMPARE(requested.count(), 4);
}

void TestChatScrollPolicy::revealReportsKindAndIgnoresStaleReplies()
{
    ChatRevealFlow flow;
    QSignalSpy shown(&flow, &ChatRevealFlow::shown);
    QSignalSpy missing(&flow, &ChatRevealFlow::missing);
    flow.resolve("m1", 3, "m1");
    flow.start(ChatRevealFlow::Search, "m1");
    flow.start(ChatRevealFlow::Found, "m2", QString(), ChatRevealFlow::ClosePin);
    flow.resolve("m1", 3, "m1");
    QCOMPARE(shown.count(), 0);
    flow.resolve("m2", 4, QString());
    QCOMPARE(shown.at(0), (QVariantList{4, QString("m2"), int(ChatRevealFlow::Found), int(ChatRevealFlow::Stay)}));
    flow.resolve("m2", 4, "m2");
    QCOMPARE(shown.count(), 1);
    flow.start(ChatRevealFlow::Search, "m3");
    flow.resolve("m3", -1, QString());
    QCOMPARE(missing.count(), 0);
}

void TestChatScrollPolicy::reactionWalkStopsAtBudget()
{
    ChatRevealFlow flow;
    int steps = 0;
    connect(&flow, &ChatRevealFlow::nextReactionNeeded, &flow, [&] {
        ++steps;
        flow.start(ChatRevealFlow::Reaction, QString::number(steps));
    });
    connect(&flow, &ChatRevealFlow::requested, &flow, [&](const QString& id) { flow.resolve(id, -1, QString()); });
    flow.beginReactionWalk();
    QCOMPARE(steps, 1 + ChatRevealFlow::kReactionSkips);
}

void TestChatScrollPolicy::stickFollowsEndAndReleasesOnScrollUp()
{
    ChatScrollPolicy policy;
    applyLayout(policy, 40);
    QVERIFY(policy.stickToBottom());

    QSignalSpy follow(&policy, &ChatScrollPolicy::followEndRequested);
    policy.setContentY(1405);
    QVERIFY(policy.stickToBottom());
    policy.setCount(41);
    QCOMPARE(follow.count(), 1);
    QVERIFY(follow.at(0).at(0).toBool());

    policy.setContentY(1300);
    QVERIFY(!policy.stickToBottom());
    policy.setContentY(1375);
    QVERIFY(policy.stickToBottom());
    policy.setContentY(1345);
    QVERIFY(!policy.stickToBottom());
}

void TestChatScrollPolicy::loadOlderOnlyNearTopWhenDetached()
{
    ChatScrollPolicy policy;
    applyLayout(policy, 40);
    QSignalSpy older(&policy, &ChatScrollPolicy::loadOlderRequested);

    policy.setContentY(1405);
    policy.setContentY(1300);
    policy.setContentY(1000);
    QCoreApplication::processEvents();
    QCOMPARE(older.count(), 0);

    policy.setContentY(800);
    QCoreApplication::processEvents();
    QCOMPARE(older.count(), 1);

    policy.setLoadingHistory(true);
    policy.setContentY(700);
    QCoreApplication::processEvents();
    QCOMPARE(older.count(), 1);
    policy.setLoadingHistory(false);

    policy.setHistoryExhausted(true);
    policy.setContentY(600);
    QCoreApplication::processEvents();
    QCOMPARE(older.count(), 1);
    policy.setHistoryExhausted(false);

    policy.setContentY(500);
    QCOMPARE(older.count(), 1);
    QCoreApplication::processEvents();
    QCOMPARE(older.count(), 2);

    policy.setContentY(400);
    policy.setAtYBeginning(true);
    policy.setLoadingHistory(true);
    QCoreApplication::processEvents();
    QCOMPARE(older.count(), 2);
    policy.setLoadingHistory(false);
    policy.setAtYBeginning(false);
    policy.setAtYBeginning(true);
    QCoreApplication::processEvents();
    QCOMPARE(older.count(), 3);
}

void TestChatScrollPolicy::loadingHeaderDoesNotAskForOlderAgain()
{
    ChatScrollPolicy policy;
    applyLayout(policy, 40);
    QSignalSpy older(&policy, &ChatScrollPolicy::loadOlderRequested);
    policy.setContentY(1405);
    policy.setContentY(-16);
    policy.setAtYBeginning(true);
    QCoreApplication::processEvents();
    QCOMPARE(older.count(), 1);

    for (int page = 0; page < 5; ++page) {
        policy.setLoadingHistory(true);
        policy.setOriginY(-36);
        policy.setAtYBeginning(false);
        policy.setLoadingHistory(false);
        policy.setOriginY(0);
        policy.setAtYBeginning(true);
        QCoreApplication::processEvents();
    }
    QCOMPARE(older.count(), 1);

    policy.setContentY(300);
    policy.setAtYBeginning(false);
    QCoreApplication::processEvents();
    QCOMPARE(older.count(), 1);
    policy.setContentY(-16);
    policy.setAtYBeginning(true);
    QCoreApplication::processEvents();
    QCOMPARE(older.count(), 2);
}

void TestChatScrollPolicy::layoutBeforeTheViewHasASizeKeepsTheEnd()
{
    ChatScrollPolicy policy;
    policy.setTopMargin(16);
    policy.setContentHeight(20000);
    policy.setCount(200);
    policy.beginAutoScroll();
    policy.setContentY(20000);
    policy.endAutoScroll();
    policy.setContentY(-16);
    QVERIFY(policy.stickToBottom());
    QSignalSpy follow(&policy, &ChatScrollPolicy::followEndRequested);
    policy.setViewHeight(600);
    QCOMPARE(follow.count(), 1);
    QVERIFY(policy.stickToBottom());

    policy.setContentY(19400);
    policy.setOriginY(-16119);
    policy.setContentY(-519);
    QVERIFY(!policy.stickToBottom());
    policy.setContentHeight(16200);
    QVERIFY(policy.stickToBottom());

    policy.beginReveal(3);
    policy.setContentHeight(16201);
    QVERIFY(!policy.stickToBottom());
}

void TestChatScrollPolicy::newBelowCountsOnlyWhileDetached()
{
    ChatScrollPolicy policy;
    applyLayout(policy, 40);

    policy.noteIncoming(3);
    QCOMPARE(policy.newBelow(), 0);

    policy.noteUserScroll(0);
    policy.noteIncoming(3);
    policy.noteIncoming(2);
    QCOMPARE(policy.newBelow(), 5);
    policy.noteIncoming(0);
    QCOMPARE(policy.newBelow(), 5);

    policy.setContentY(1405);
    QCOMPARE(policy.newBelow(), 0);

    policy.noteUserScroll(0);
    policy.noteIncoming(4);
    QCOMPARE(policy.newBelow(), 4);
    policy.beginConversation(false);
    QCOMPARE(policy.newBelow(), 0);
}

void TestChatScrollPolicy::revealTargetClampsToContentBounds()
{
    ChatScrollPolicy policy;
    applyLayout(policy, 40);

    QCOMPARE(policy.revealContentY(0, 100, 12), -16.0);
    QCOMPARE(policy.revealContentY(5000, 100, 12), 1405.0);
    QCOMPARE(policy.revealContentY(800, 900, 12), 788.0);
    QVERIFY(qAbs(policy.revealContentY(800, 100, 12) - (800 - 12 - 583.0 / 3.0)) < 0.001);
}

void TestChatScrollPolicy::scrolledYClampsToScrollRange()
{
    ChatScrollPolicy policy;
    applyLayout(policy, 40);
    policy.setContentY(1405);

    QCOMPARE(policy.scrolledY(-5000), 0.0);
    QCOMPARE(policy.scrolledY(64), 1405.0);
    QCOMPARE(policy.endTargetY(1000), 1405.0);
    QCOMPARE(policy.endTargetY(1500), 1500.0);
}

void TestChatScrollPolicy::markerAndResetRows()
{
    ChatScrollPolicy policy;
    applyLayout(policy, 10);

    QCOMPARE(policy.markerScrollRow(-1), -1);
    QVERIFY(policy.stickToBottom());
    QCOMPARE(policy.markerScrollRow(7), 7);
    QVERIFY(!policy.stickToBottom());

    policy.beginReset(QStringLiteral("m-top"));
    QCOMPARE(policy.resetAnchor(), QStringLiteral("m-top"));
    QCOMPARE(policy.rowAfterReset(12), 12);
    QCOMPARE(policy.rowAfterReset(-1), -1);
    QCOMPARE(policy.rowAfterPrepend(5, 0), -1);
    policy.endReset();

    policy.setContentY(-16);
    QCOMPARE(policy.rowAfterPrepend(5, 0), 5);
    policy.setContentY(20);
    QCOMPARE(policy.rowAfterPrepend(5, 0), -1);
    QCOMPARE(policy.rowAfterPrepend(5, 36), 5);

    policy.beginConversation(true);
    policy.beginReset(QStringLiteral("m-top"));
    QCOMPARE(policy.rowAfterReset(12), -1);
    policy.endReset();
    QCOMPARE(policy.rowAfterPrepend(5, 36), -1);
}

void TestChatScrollPolicy::revealSettlesOnlyWhileIdle()
{
    ChatScrollPolicy policy;
    applyLayout(policy, 40);
    QSignalSpy settle(&policy, &ChatScrollPolicy::revealSettleRequested);

    policy.beginReveal(12);
    QVERIFY(!policy.stickToBottom());
    policy.setContentHeight(2100);
    policy.setContentHeight(2150);
    policy.setContentHeight(2180);
    QCOMPARE(settle.count(), 2);
    QCOMPARE(settle.at(0).at(0).toInt(), 12);

    policy.beginReveal(3);
    policy.setMoving(true);
    policy.setContentHeight(2200);
    QCOMPARE(settle.count(), 2);
}

void TestChatScrollPolicy::userScrollCancelsReveal()
{
    ChatScrollPolicy policy;
    applyLayout(policy, 40);
    QSignalSpy settle(&policy, &ChatScrollPolicy::revealSettleRequested);

    policy.beginReveal(12);
    policy.noteUserScroll(1200);
    policy.setContentHeight(2100);
    QCOMPARE(settle.count(), 0);
}

QTEST_MAIN(TestChatScrollPolicy)
#include "test_chat_scroll_policy.moc"
