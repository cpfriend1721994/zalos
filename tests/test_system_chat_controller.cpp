#include "test_system_chat_support.h"
#include <QClipboard>
#include <QMimeData>
#include "core/network/bank_directory.h"
#include "core/platform/ui_state.h"
#include "core/views/chat_area_state.h"
#include "core/views/chat_controller_views.h"
#include "core/views/message_list_driver.h"
#include "core/views/message_selection.h"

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
        QVERIFY(!controller->submitComposer(QString(), {}));
        QVERIFY(!controller->submitComposer(QStringLiteral("   "), {}));
    }

    void testSwitchConversationWithoutAnchorReturnsNoScrollRow() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-ctl-me"));
        client.selectConversation(QStringLiteral("u-ctl-b"), QStringLiteral("Fixture Controller B"), QString());
        QCOMPARE(client.chatController()->switchConversation(QString(), QString()), -1);
    }

    void testSwitchConversationSavesPreviousDraft() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-ctl-me"));
        client.selectConversation(QStringLiteral("u-ctl-b"), QStringLiteral("Fixture Controller B"), QString());
        client.chatController()->switchConversation(QStringLiteral("u-ctl-a"), QStringLiteral("Fixture draft"));
        QCOMPARE(client.draftFor(QStringLiteral("u-ctl-a")), QStringLiteral("Fixture draft"));
    }

    void testWaitingAttachmentsStayWithTheirChat() {
        ZaloClient client;
        const QVariantList rows{QVariantMap{{QStringLiteral("url"), QStringLiteral("file:///synthetic/a.png")}}};
        client.parkDraftAttachments(QStringLiteral("u-ctl-a"), rows);
        QVERIFY(client.takeParkedAttachments(QStringLiteral("u-ctl-a")).isEmpty());
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-ctl-me"));
        client.parkDraftAttachments(QStringLiteral("u-ctl-a"), rows);
        QVERIFY(client.takeParkedAttachments(QStringLiteral("u-ctl-b")).isEmpty());
        QCOMPARE(client.takeParkedAttachments(QStringLiteral("u-ctl-a")), rows);
        QVERIFY(client.takeParkedAttachments(QStringLiteral("u-ctl-a")).isEmpty());
        client.parkDraftAttachments(QStringLiteral("u-ctl-a"), rows);
        client.logout(false);
        QVERIFY(client.takeParkedAttachments(QStringLiteral("u-ctl-a")).isEmpty());
    }

    void testEscapeLeavesOneThingAtATime() {
        using Zalos::Core::Views::ChatAreaState;
        ZaloClient client;
        client.setLoggedInForTesting(true);
        Zalos::Core::Views::MessageSelection selection;
        ChatAreaState area;
        area.setProperty("selection", QVariant::fromValue(&selection));
        QSignalSpy closeResults(&area, &ChatAreaState::resultsCloseRequested);
        QVERIFY(!area.escape());

        area.openSearch();
        area.setHits({QStringLiteral("7001"), QStringLiteral("7002")});
        area.setCursor(1);
        QCOMPARE(area.hitId(), QStringLiteral("7002"));
        area.setProperty("resultsOpen", true);
        selection.enter(QString());
        client.ui()->setShowConversationInfo(true);
        area.setProperty("infoCovers", true);

        QVERIFY(area.escape());
        QVERIFY(!selection.selectionMode() && area.searchOpen());
        QVERIFY(area.escape());
        QCOMPARE(closeResults.count(), 1);
        area.setProperty("resultsOpen", false);
        QVERIFY(area.escape());
        QVERIFY(!area.searchOpen() && area.hitId().isEmpty() && client.ui()->showConversationInfo());
        QVERIFY(area.escape());
        QVERIFY(!client.ui()->showConversationInfo());
    }

    void testSearchFocusIsHandedOverOnce() {
        using Zalos::Core::Views::ChatAreaState;
        ZaloClient client;
        ChatAreaState area;
        QSignalSpy focus(&area, &ChatAreaState::searchFocusRequested);
        const auto bar = connect(&area, &ChatAreaState::searchOpenChanged, &area, [&area]() {
            if (area.searchOpen()) QVERIFY(area.takeSearchFocus());
        });
        area.openSearch();
        QCOMPARE(focus.count(), 0);
        QVERIFY(!area.takeSearchFocus());
        disconnect(bar);
        area.openSearch();
        QCOMPARE(focus.count(), 1);
        area.closeSearch();
        QVERIFY(!area.takeSearchFocus());
        area.toggleDocs();
        QVERIFY(area.docsWanted());
        area.toggleSearch();
        QVERIFY(area.searchOpen() && !area.docsWanted());
        area.toggleDocs();
        QVERIFY(!area.searchOpen() && area.docsWanted());
    }

    void testEmojiPickerFollowsButtonsAndPointer() {
        using Zalos::Core::Views::EmojiPickerState;
        ZaloClient client;
        EmojiPickerState picker;
        QSignalSpy shown(&picker, &EmojiPickerState::tabShown);
        picker.setButtonTab(1);
        QVERIFY(picker.isOpen() && picker.byHover());
        QCOMPARE(picker.tab(), 1);
        picker.setButtonTab(2);
        QCOMPARE(picker.tab(), 1);
        picker.setProperty("split", true);
        picker.setButtonTab(0);
        QCOMPARE(picker.tab(), 0);
        QCOMPARE(shown.count(), 1);
        picker.setPopupHovered(true);
        picker.setButtonTab(-1);
        QTest::qWait(300);
        QVERIFY(picker.isOpen());
        emit client.userInputReceived();
        QVERIFY(picker.isOpen());
        picker.setPopupHovered(false);
        QTRY_VERIFY(!picker.isOpen());
        picker.show(2);
        QVERIFY(picker.isOpen() && !picker.byHover());
        picker.setProperty("searching", true);
        emit client.userInputReceived();
        QVERIFY(picker.isOpen());
        picker.setProperty("searching", false);
        emit client.userInputReceived();
        QVERIFY(!picker.isOpen());
    }

    void testListKeysScrollTypeOrLeave() {
        using Zalos::Core::Views::MessageListDriver;
        ZaloClient client;
        MessageListDriver driver;
        const auto press = [&driver](int key, int modifiers, const QString& text, bool composer, bool chatFocused) {
            return driver.pressKey(key, modifiers, text, composer, chatFocused);
        };
        QCOMPARE(press(Qt::Key_PageDown, 0, {}, true, false), int(MessageListDriver::Handled));
        QCOMPARE(press(Qt::Key_Return, 0, QStringLiteral("\r"), true, false), int(MessageListDriver::ToComposer));
        QCOMPARE(press(Qt::Key_Return, 0, QStringLiteral("\r"), false, false), int(MessageListDriver::Ignored));
        QCOMPARE(press(Qt::Key_Left, 0, {}, true, false), int(MessageListDriver::ToSidebar));
        QCOMPARE(press(Qt::Key_Left, 0, {}, true, true), int(MessageListDriver::Ignored));
        QCOMPARE(press(Qt::Key_Escape, 0, QStringLiteral("\x1b"), true, false), int(MessageListDriver::Escape));
        QCOMPARE(press(Qt::Key_A, 0, QStringLiteral("a"), true, false), int(MessageListDriver::TypeInComposer));
        QCOMPARE(press(Qt::Key_A, Qt::ControlModifier, QStringLiteral("a"), true, false), int(MessageListDriver::Ignored));
        QCOMPARE(press(Qt::Key_A, 0, QStringLiteral("a"), false, false), int(MessageListDriver::Ignored));
    }

    void testPastedTableStaysText() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-ctl-me"));
        client.selectConversation(QStringLiteral("u-ctl-b"), QStringLiteral("Fixture Controller B"), QString());
        QSignalSpy ready(&client, &ZaloClient::clipboardAttachmentsReady);
        QImage picture(8, 8, QImage::Format_RGB32);
        picture.fill(Qt::red);
        const auto copy = [&picture](const QString& text) {
            auto* mime = new QMimeData;
            mime->setImageData(picture);
            if (!text.isEmpty()) mime->setText(text);
            QGuiApplication::clipboard()->setMimeData(mime);
        };
        copy(QStringLiteral("A\tB\n1\t2\n"));
        QVERIFY(!client.pasteClipboardToDraft());
        copy(QStringLiteral("42"));
        QVERIFY(!client.pasteClipboardToDraft());
        copy(QString());
        QVERIFY(client.pasteClipboardToDraft());
        QTRY_COMPARE(ready.count(), 1);
        copy(QStringLiteral("https://example.invalid/a.png"));
        QVERIFY(client.pasteClipboardToDraft());
        QTRY_COMPARE(ready.count(), 2);
    }

    void testMenuInfoForUnknownMessageHasNoMenu() {
        ZaloClient client;
        const QVariantMap info = client.chatController()->menuInfoFor(QStringLiteral("u-ctl-missing"));
        QCOMPARE(info.value(QStringLiteral("hasMenu")).toBool(), false);
    }

    void testBankPrefillJoinsWhatTheCardHas() {
        ZaloClient client;
        const auto* controller = client.chatController();
        const QString text = QStringLiteral("Fixture card");
        const QString bank = QStringLiteral("Fixture Bank");
        const QString account = QStringLiteral("0000000001");
        const QString holder = QStringLiteral("FIXTURE HOLDER");
        QCOMPARE(controller->bankPrefill(text, 0, bank, account, holder), bank + QLatin1Char(' ') + account + QLatin1Char(' ') + holder);
        QCOMPARE(controller->bankPrefill(text, 0, QString(), account, holder), account + QLatin1Char(' ') + holder);
        QCOMPARE(controller->bankPrefill(text, 0, bank, account, QString()), bank + QLatin1Char(' ') + account);
        QCOMPARE(controller->bankPrefill(text, 0, QString(), QString(), QString()), text);
        const QString known = client.bankDirectory()->shortName(970436);
        QVERIFY(!known.isEmpty());
        QCOMPARE(controller->bankPrefill(text, 970436, bank, account, QString()), known + QLatin1Char(' ') + account);
    }
};

int runChatControllerTests(int argc, char** argv) { return runSuite<TestSystemChatController>(argc, argv); }

#include "test_system_chat_controller.moc"
