#include <QSignalSpy>
#include <QtTest>
#include "views/chat_scroll_views.h"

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
    void newBelowCountsOnlyWhileDetached();
    void revealTargetClampsToContentBounds();
    void scrolledYClampsToScrollRange();
    void markerAndResetRows();
    void revealSettlesOnlyWhileIdle();
    void userScrollCancelsReveal();
};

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
    QCOMPARE(older.count(), 0);

    policy.setContentY(800);
    QCOMPARE(older.count(), 1);

    policy.setLoadingHistory(true);
    policy.setContentY(700);
    QCOMPARE(older.count(), 1);
    policy.setLoadingHistory(false);

    policy.setHistoryExhausted(true);
    policy.setContentY(600);
    QCOMPARE(older.count(), 1);
    policy.setHistoryExhausted(false);

    policy.setContentY(500);
    QCOMPARE(older.count(), 2);
}

void TestChatScrollPolicy::newBelowCountsOnlyWhileDetached()
{
    ChatScrollPolicy policy;
    applyLayout(policy, 40);

    policy.noteIncoming(3);
    QCOMPARE(policy.newBelow(), 0);

    policy.stopFollowing();
    policy.noteIncoming(3);
    policy.noteIncoming(2);
    QCOMPARE(policy.newBelow(), 5);
    policy.noteIncoming(0);
    QCOMPARE(policy.newBelow(), 5);

    policy.setContentY(1405);
    QCOMPARE(policy.newBelow(), 0);

    policy.stopFollowing();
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

    policy.beginReset();
    policy.setCount(15);
    QCOMPARE(policy.rowAfterReset(), 5);
    policy.endReset();

    policy.beginConversation(true);
    policy.beginReset();
    policy.setCount(20);
    QCOMPARE(policy.rowAfterReset(), -1);
    policy.endReset();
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
