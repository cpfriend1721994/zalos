#include "test_system_chat_support.h"
#include "core/platform/system_tray.h"
#include "core/paint/scene_paint.h"
#include "core/network/app_preferences.h"
#include "core/base/app_settings.h"
#include "core/platform/avatar_image_provider.h"
#include "core/platform/desktop_notifications.h"
#include "core/network/hidden_chats.h"
#include "core/platform/icon_image_provider.h"
#include "core/platform/icon_paths.h"
#include "test_support_loopback.h"
#include "test_support_ws.h"
#include "test_avatar_pixels.h"
#include "core/models/message_search_model.h"
#include <QHoverEvent>
#include <QStyleHints>
#include <QTcpServer>
#include "core/platform/text_utils.h"
#include "core/platform/theme_manager.h"
#include "core/network/zalo_api_client.h"
#include "core/views/conversation_selection.h"
#include "core/views/edit_menu_model.h"
#include "core/views/sidebar_state.h"
#include "core/platform/language.h"
#include "core/models/cloud_items_model.h"
#include "core/platform/input_activity.h"
#include "core/views/notification_center_views.h"
#include "core/network/media_saver.h"
#include "core/platform/screenshot_service.h"
#include "core/platform/text_utils.h"
#include "core/platform/ui_state.h"
#include "core/views/annotation_canvas_item.h"
#include "core/views/hidden_pin_flow.h"
#include "core/views/media_views.h"
#include "core/views/ui_actions.h"
#include "core/views/welcome_slides.h"
#include "core/platform/storage_manager.h"
#include "paint/avatar_item.h"
#include "paint/conversation_row_item.h"
#include "paint/text_pair_item.h"
#include "paint/tile_item.h"
#include "paint/tile_row_item.h"
#include "paint/layer_tab_item.h"
#include "paint/typing_dots_item.h"
#include "paint/z_scroll.h"

namespace AppSettings = Zalos::Core::AppSettings;

static void clearHiddenPinAttempts() {
    AppSettings::Scope settings;
    settings.remove(QStringLiteral("security/hiddenPinFailures"));
    settings.remove(QStringLiteral("security/hiddenPinBlockedUntil"));
}

class TestSystemChatSidebar : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testConversationSelectionRangeExtendAndLimit() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        QVector<ConversationItem> items;
        for (int i = 0; i < 8; ++i) {
            ConversationItem item;
            item.id = QStringLiteral("pick-%1").arg(i);
            item.name = QStringLiteral("Fixture %1").arg(i);
            items.append(item);
        }
        client.conversationModel()->setConversations(items);
        QCOMPARE(client.conversationModel()->rowCount(), 8);
        const auto id = [&client](int row) { return client.conversationModel()->idAtRow(row); };
        QSignalSpy notices(&client, &ZaloClient::notice);
        Zalos::Core::Views::ConversationSelection picks;
        QCOMPARE(picks.limit(), 5);

        picks.selectRangeTo(id(1));
        QVERIFY(picks.selectionMode());
        QCOMPARE(picks.count(), 1);
        QCOMPARE(picks.anchorId(), id(1));
        picks.selectRangeTo(id(3));
        QCOMPARE(picks.count(), 3);
        QCOMPARE(picks.anchorId(), id(1));
        QCOMPARE(picks.cursorId(), id(3));

        picks.extendBy(1, 8);
        QCOMPARE(picks.count(), 4);
        QCOMPARE(picks.cursorId(), id(4));
        picks.extendBy(-1, 8);
        QCOMPARE(picks.count(), 3);
        QVERIFY(!picks.contains(id(4)));
        QCOMPARE(picks.cursorId(), id(3));
        QCOMPARE(notices.count(), 0);

        picks.selectRangeTo(id(7));
        QCOMPARE(picks.count(), 5);
        QVERIFY(picks.contains(id(5)));
        QVERIFY(!picks.contains(id(6)));
        QCOMPARE(notices.count(), 1);

        picks.enter(id(0));
        for (int i = 0; i < 4; ++i) picks.extendBy(1, 8);
        QCOMPARE(picks.count(), 5);
        picks.extendBy(1, 8);
        QCOMPARE(picks.count(), 5);
        QCOMPARE(picks.cursorId(), id(4));
        QCOMPARE(notices.count(), 2);
        picks.toggle(id(6));
        QCOMPARE(picks.count(), 5);
        QCOMPARE(picks.anchorId(), id(6));
        QCOMPARE(notices.count(), 3);
        picks.toggle(id(0));
        QCOMPARE(picks.count(), 4);

        picks.enter(id(7));
        picks.extendBy(1, 8);
        QCOMPARE(picks.count(), 1);
        QCOMPARE(picks.cursorId(), id(7));

        const QString first = id(0);
        const QString second = id(1);
        const QString third = id(2);
        picks.enter(first);
        picks.toggle(second);
        picks.toggle(third);
        client.conversationModel()->removeConversation(second);
        QTRY_COMPARE(picks.count(), 2);
        client.hiddenChats()->setThreads({third});
        QTRY_COMPARE(picks.count(), 1);
        QCOMPARE(picks.selectedIds(), QStringList{first});

        QSignalSpy changes(&picks, &Zalos::Core::Views::ConversationSelection::changed);
        client.setLoggedInForTesting(false);
        QVERIFY(!picks.selectionMode());
        QCOMPARE(picks.count(), 0);
        QVERIFY(picks.anchorId().isEmpty());
        QVERIFY(changes.count() > 0);
    }

    void testHiddenBlocksLoadOnDemand() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-lazy"), QStringLiteral("Fixture Lazy"), QString());
        emit client.apiClient()->session()->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "99810"}, {"cliMsgId", "99810"}, {"uidFrom", "u-lazy"}, {"idTo", "u-me"}, {"msgType", "webchat"},
            {"content", "Fixture line"}, {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}}, false, true);
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 600);
        const auto find = [window](const QString& name) -> QQuickItem* {
            QList<QQuickItem*> queue{window->contentItem()};
            while (!queue.isEmpty()) {
                QQuickItem* item = queue.takeFirst();
                if (item->objectName() == name) return item;
                queue.append(item->childItems());
            }
            return nullptr;
        };

        QQuickItem* sidebar = find(QStringLiteral("sidebar"));
        QVERIFY(sidebar != nullptr);
        QVERIFY(find(QStringLiteral("notificationCenterPane")) == nullptr);
        sidebar->setProperty("notificationCenterOpen", true);
        QQuickItem* pane = find(QStringLiteral("notificationCenterPane"));
        QVERIFY(pane != nullptr);
        QVERIFY(pane->isVisible());
        QCOMPARE(pane->size(), sidebar->size());
        QMetaObject::invokeMethod(pane, "closeRequested");
        QVERIFY(!sidebar->property("notificationCenterOpen").toBool());
        QTRY_VERIFY(find(QStringLiteral("notificationCenterPane")) == nullptr);

        QQuickItem* row = nullptr;
        QList<QQuickItem*> queue{window->contentItem()};
        while (!queue.isEmpty() && !row) {
            QQuickItem* item = queue.takeFirst();
            if (item->property("swipeRevealWidth").isValid()) row = item;
            queue.append(item->childItems());
        }
        QVERIFY(row != nullptr);
        QVERIFY(find(QStringLiteral("swipePinAction")) == nullptr);
        const double reveal = row->property("swipeRevealWidth").toDouble();
        row->setProperty("swipeX", -reveal);
        QTRY_COMPARE(row->property("swipeX").toDouble(), -reveal);
        QQuickItem* actions = find(QStringLiteral("conversationSwipeActions"));
        QVERIFY(actions != nullptr);
        QVERIFY(find(QStringLiteral("swipePinAction"))->isVisible());
        QCOMPARE(actions->mapToItem(row, QPointF(actions->width(), 0)).x(), row->width());
        QCOMPARE(actions->width(), reveal);
        row->setProperty("swipeX", 0);
        QTRY_VERIFY(find(QStringLiteral("swipePinAction")) == nullptr);
    }

    void testPausedConnectionBannerFitsAndResumes() {
        TestSupport::Ws::RawWsPeer peer([](TestSupport::Ws::RawWsPeer& p, const QByteArray& request) {
            p.write(TestSupport::Ws::acceptResponse(request));
        });
        TestSupport::LoopbackApi api;
        QVERIFY(peer.listening() && api.isListening());
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        ZaloSession& session = *client.apiClient()->session();
        QJsonObject info = api.loginInfo(QStringLiteral("u-me"));
        info.insert(QStringLiteral("zpw_ws"), QJsonArray{QStringLiteral("ws://127.0.0.1:%1/").arg(peer.port())});
        session.setLoginInfoForTesting(info);
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 720));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 400);
        auto* banner = window->findChild<QQuickItem*>("connectionBanner");
        auto* label = window->findChild<QQuickItem*>("connectionBannerText");
        auto* button = window->findChild<QQuickItem*>("resumeConnectionButton");
        QVERIFY(banner != nullptr && label != nullptr && button != nullptr);
        QVERIFY(banner->isVisible());
        QVERIFY(!button->isVisible());
        const QString connecting = label->property("text").toString();

        session.injectWsBinaryForTesting(QByteArray("\x01\xB8\x0B\x00", 4) + QByteArray("{\"data\":\"x\"}"));
        QVERIFY(client.connectionPaused());
        QTRY_VERIFY(button->isVisible());
        QVERIFY(label->property("text").toString() != connecting);
        QVERIFY(button->activeFocusOnTab());
        for (const QSize& size : {QSize(1280, 720), QSize(760, 600), QSize(380, 600)}) {
            window->resize(size);
            TestSupport::waitForUiSettled(window, 200);
            QVERIFY(banner->isVisible());
            QVERIFY(label->width() > 0);
            QVERIFY(label->x() + label->width() <= button->x());
            QVERIFY(button->x() + button->width() <= banner->width());
            QVERIFY(label->property("contentHeight").toDouble() <= banner->height());
            QVERIFY(button->height() <= banner->height());
        }

        QVERIFY(QMetaObject::invokeMethod(button, "click"));
        QVERIFY(!client.connectionPaused());
        QTRY_COMPARE(peer.accepted(), 1);
        QTRY_VERIFY(!button->isVisible());
        QCOMPARE(label->property("text").toString(), connecting);
    }

    void testHiddenPinAttemptsAreThrottled() {
        clearHiddenPinAttempts();
        HiddenChats chats(nullptr);
        chats.applyRemotePin(HiddenChats::pinDigest("2468"));
        for (const char* partial : {"1", "12", "123"}) QVERIFY(!chats.revealForQuery(partial));
        QCOMPARE(chats.retryAfterSeconds(), 0);
        for (int i = 0; i < 10; ++i) QVERIFY(!chats.revealForQuery(QStringLiteral("0000")));
        QCOMPARE(chats.retryAfterSeconds(), 0);
        for (const char* wrong : {"0001", "0002", "0003"}) QVERIFY(!chats.attemptPin(wrong));
        QCOMPARE(chats.retryAfterSeconds(), 0);
        QVERIFY(!chats.attemptPin("0004"));
        QVERIFY(chats.retryAfterSeconds() > 0 && chats.retryAfterSeconds() <= 30);
        QVERIFY(!chats.attemptPin("2468"));
        QVERIFY(!chats.revealForQuery(QStringLiteral("2468")));

        HiddenChats restarted(nullptr);
        restarted.applyRemotePin(HiddenChats::pinDigest("2468"));
        QVERIFY(restarted.retryAfterSeconds() > 0);
        QVERIFY(!restarted.attemptPin("2468"));

        {
            AppSettings::Scope settings;
            settings.setValue(QStringLiteral("security/hiddenPinBlockedUntil"), QDateTime::currentMSecsSinceEpoch() - 1);
        }
        HiddenChats expired(nullptr);
        expired.applyRemotePin(HiddenChats::pinDigest("2468"));
        QCOMPARE(expired.retryAfterSeconds(), 0);
        QVERIFY(expired.revealForQuery(QStringLiteral("2468")));
        AppSettings::Scope settings;
        QVERIFY(!settings.contains(QStringLiteral("security/hiddenPinFailures")));
        clearHiddenPinAttempts();
    }

    void testHiddenPinFlowSteps() {
        using Zalos::Core::Views::HiddenPinFlow;
        clearHiddenPinAttempts();
        ZaloClient client;
        HiddenChats* chats = client.hiddenChats();
        client.setHiddenPinHashForTesting(HiddenChats::pinDigest("2468"));
        HiddenPinFlow flow;
        flow.setEnglish(true);
        flow.setActive(true);
        QSignalSpy notices(&client, &ZaloClient::notice);
        QSignalSpy closed(&flow, &HiddenPinFlow::closeRequested);
        QSignalSpy rejected(&flow, &HiddenPinFlow::rejected);
        const auto start = [&flow](const char* name, bool bypass = false) {
            return flow.start(QString::fromLatin1(name), QStringLiteral("u-pin"), QStringLiteral("Fixture Pin"), bypass);
        };
        const auto submitPending = [&flow](const char* pin) {
            flow.setActive(false);
            flow.submit(QString::fromLatin1(pin));
            flow.setActive(true);
        };

        QVERIFY(!start("other"));
        QCOMPARE(flow.step(), HiddenPinFlow::NoStep);
        QVERIFY(start("hide"));
        QCOMPARE(flow.step(), HiddenPinFlow::HideStep);
        QVERIFY(flow.pinStep());
        flow.submit(QStringLiteral("2468"));
        QVERIFY(!flow.busy());
        QCOMPARE(rejected.count(), 1);
        QCOMPARE(flow.error(), QStringLiteral("Couldn't hide the conversation. Please try again."));

        submitPending("2468");
        QVERIFY(flow.busy());
        QVERIFY(flow.error().isEmpty());
        emit chats->opFinished(QStringLiteral("unhide"), true);
        QVERIFY(flow.busy());
        emit chats->opFinished(QStringLiteral("hide"), true);
        QVERIFY(!flow.busy());
        QCOMPARE(closed.count(), 1);
        QCOMPARE(notices.last().first().toString(), QStringLiteral("\"Fixture Pin\" is now hidden"));

        QVERIFY(start("open"));
        flow.submit(QStringLiteral("2468"));
        QCOMPARE(closed.count(), 2);
        QCOMPARE(chats->unlockedId(), QStringLiteral("u-pin"));

        QVERIFY(start("unhide", true));
        QCOMPARE(flow.step(), HiddenPinFlow::ConfirmUnhideStep);
        QVERIFY(!flow.pinStep());
        QCOMPARE(flow.body(), QStringLiteral("Show the conversation Fixture Pin again?"));

        QVERIFY(start("setPin"));
        for (int i = 0; i < 6; ++i) {
            flow.submit(QStringLiteral("1111"));
            QCOMPARE(flow.step(), HiddenPinFlow::ConfirmPinStep);
            flow.submit(QStringLiteral("2222"));
            QCOMPARE(flow.step(), HiddenPinFlow::SetPinStep);
            QCOMPARE(flow.error(), QStringLiteral("Wrong PIN. Please try again."));
        }
        QCOMPARE(chats->retryAfterSeconds(), 0);
        flow.submit(QStringLiteral("1111"));
        flow.submit(QStringLiteral("1111"));
        QVERIFY(!flow.busy());
        QCOMPARE(flow.step(), HiddenPinFlow::SetPinStep);

        QVERIFY(start("changePin"));
        flow.submit(QStringLiteral("2468"));
        QCOMPARE(flow.step(), HiddenPinFlow::NewPinStep);
        flow.submit(QStringLiteral("1357"));
        QCOMPARE(flow.step(), HiddenPinFlow::ConfirmNewPinStep);
        submitPending("1357");
        emit chats->opFinished(QStringLiteral("pin"), true);
        QCOMPARE(closed.count(), 3);
        QCOMPARE(notices.last().first().toString(), QStringLiteral("PIN changed"));

        QVERIFY(start("open"));
        for (const char* wrong : {"0001", "0002", "0003", "0004"}) {
            flow.submit(QString::fromLatin1(wrong));
            QCOMPARE(flow.error(), QStringLiteral("Wrong PIN. Please try again."));
        }
        QCOMPARE(chats->retryAfterSeconds(), 0);
        flow.submit(QStringLiteral("0005"));
        QVERIFY(chats->retryAfterSeconds() > 0);
        QVERIFY(flow.error().startsWith(QStringLiteral("Too many wrong attempts.")));
        flow.submit(QStringLiteral("2468"));
        QVERIFY(flow.error().startsWith(QStringLiteral("Too many wrong attempts.")));
        QCOMPARE(closed.count(), 3);

        client.setHiddenPinHashForTesting(QString());
        QVERIFY(start("hide"));
        QCOMPARE(flow.step(), HiddenPinFlow::IntroStep);
        QVERIFY(flow.error().isEmpty());
        flow.choosePin();
        flow.submit(QStringLiteral("1111"));
        submitPending("1111");
        emit chats->opFinished(QStringLiteral("pin"), true);
        QVERIFY(flow.busy());
        emit chats->opFinished(QStringLiteral("hide"), true);
        QVERIFY(!flow.busy());
        QCOMPARE(flow.step(), HiddenPinFlow::HiddenStep);
        QVERIFY(flow.body().contains(QStringLiteral("Fixture Pin")));
        QSignalSpy texts(&flow, &HiddenPinFlow::textChanged);
        flow.setEnglish(false);
        QCOMPARE(texts.count(), 1);
        QCOMPARE(flow.title(), QStringLiteral("Ẩn trò chuyện thành công"));
        clearHiddenPinAttempts();
    }

    void testUiActions() {
        ZaloClient client;
        const Zalos::Core::Views::UiActions actions;
        QCOMPARE(actions.sliderValue(50, 100, 0, 10, 0, 0), 5.0);
        QCOMPARE(actions.sliderValue(54, 100, 0, 10, 2, 0), 6.0);
        QCOMPARE(actions.sliderValue(-10, 100, 1, 10, 0, 5), 1.0);
        QCOMPARE(actions.sliderValue(500, 100, 1, 10, 0, 5), 10.0);
        QCOMPARE(actions.sliderValue(50, 0, 0, 10, 0, 3), 3.0);
        QCOMPARE(actions.sliderValue(50, 100, 10, 10, 0, 3), 3.0);

        QCOMPARE(actions.welcomeButtonText(4, 0, true, true), QStringLiteral("Turn off anti-peeking"));
        QCOMPARE(actions.welcomeButtonText(4, 0, false, false), QStringLiteral("Bật chống nhìn trộm"));
        QCOMPARE(actions.welcomeButtonIcon(4, 2), QStringLiteral("shield"));
        QVERIFY(actions.welcomeButtonText(0, 1, false, true).isEmpty());
        for (int slide = 0; slide < Views::WelcomeSlides().count(); ++slide) {
            for (int slot = 0; slot < 3; ++slot) {
                if (actions.welcomeButtonText(slide, slot, false, true).isEmpty()) continue;
                const QString icon = actions.welcomeButtonIcon(slide, slot);
                QVERIFY2(!Zalos::Core::Platform::iconPath(icon).isEmpty(), qPrintable(icon));
            }
        }
        QVERIFY(actions.welcomeButtonText(6, 0, false, true).isEmpty());
        actions.runWelcomeButton(1, 1);
        QVERIFY(client.ui()->showSettingsModal());
        QCOMPARE(client.ui()->settingsInitialTab(), QStringLiteral("data"));
        QCOMPARE(client.ui()->settingsInitialSection(), QStringLiteral("autosave"));
        client.ui()->closeSettings();
        const bool peeking = client.settings()->antiPeeking();
        actions.runWelcomeButton(4, 0);
        QCOMPARE(client.settings()->antiPeeking(), !peeking);
        actions.runWelcomeButton(4, 0);
        QCOMPARE(client.settings()->antiPeeking(), peeking);
        actions.runWelcomeButton(5, 0);
        QVERIFY(client.ui()->showShortcutsHelp());
        client.ui()->setShowShortcutsHelp(false);

        QQmlEngine engine;
        for (const char* type : {"TextInput", "TextEdit"}) {
            QQmlComponent component(&engine);
            component.setData(QByteArray("import QtQuick\n") + type + " { text: \"alpha beta\" }", QUrl());
            const std::unique_ptr<QObject> object(component.create());
            auto* input = qobject_cast<QQuickItem*>(object.get());
            QVERIFY2(input != nullptr, qPrintable(component.errorString()));
            Zalos::Core::Views::EditMenuModel menu;
            menu.setTarget(input);
            const auto choose = [&menu](const char* name) {
                QCoreApplication::sendPostedEvents(&menu);
                const int entryRole = menu.roleNames().key("entry");
                for (int row = 0; row < menu.rowCount(); ++row) {
                    const auto entry = menu.index(row).data(entryRole).value<Zalos::Core::Platform::MenuEntry>();
                    if (entry.name != QLatin1String(name) || !entry.enabled) continue;
                    menu.trigger(row);
                    return true;
                }
                return false;
            };
            QVERIFY(!choose("editMenu_delete"));
            QVERIFY(QMetaObject::invokeMethod(input, "select", Q_ARG(int, 0), Q_ARG(int, 6)));
            QVERIFY(choose("editMenu_delete"));
            QCOMPARE(input->property("text").toString(), QStringLiteral("beta"));
            QVERIFY(choose("editMenu_selectAll"));
            QCOMPARE(input->property("selectedText").toString(), QStringLiteral("beta"));
            QVERIFY(!choose("editMenu_deleteLater"));
            QCOMPARE(input->property("text").toString(), QStringLiteral("beta"));
            QVERIFY(choose("editMenu_cut"));
            QVERIFY(input->property("text").toString().isEmpty());
            QVERIFY(choose("editMenu_undo"));
            QCOMPARE(input->property("text").toString(), QStringLiteral("beta"));
        }
    }

    void testPictureViewerHelpers() {
        ZaloClient client;
        Zalos::Core::Views::ImageViewerState viewer;
        QQuickItem frame;
        frame.setPosition(QPointF(100, 100));
        frame.setSize(QSizeF(90, 60));
        viewer.dragCropCorner(&frame, QStringLiteral("br"), 220, 0, 0, 0, 300, 300);
        QCOMPARE(QRectF(frame.position(), frame.size()), QRectF(100, 100, 120, 80));
        viewer.dragCropCorner(&frame, QStringLiteral("br"), 999, 0, 0, 0, 250, 300);
        QCOMPARE(QRectF(frame.position(), frame.size()), QRectF(100, 100, 150, 100));
        viewer.dragCropCorner(&frame, QStringLiteral("tl"), 190, 0, 0, 0, 300, 300);
        QCOMPARE(QRectF(frame.position(), frame.size()), QRectF(190, 160, 60, 40));
        viewer.dragCropCorner(&frame, QStringLiteral("tl"), 999, 0, 0, 0, 300, 300);
        QCOMPARE(frame.width(), 40.0);
        QCOMPARE(frame.x(), 210.0);
        QCOMPARE(frame.y() + frame.height(), 200.0);

        const QString url = QStringLiteral("https://example.test/clip.mp4");
        const QString local = QStringLiteral("file:///tmp/clip.mp4");
        viewer.show(QVariantList{QVariantMap{{QStringLiteral("url"), url}}}, 0);
        QCOMPARE(viewer.currentUrl(), url);
        viewer.beginVideoFetch();
        QVERIFY(viewer.finishVideoFetch(QStringLiteral("https://example.test/other.mp4"), local, QString()).isEmpty());
        QVERIFY(viewer.videoFetching());
        QVERIFY(viewer.finishVideoFetch(url, QString(), QString()).isEmpty());
        QVERIFY(!viewer.videoFetching() && viewer.videoFetchError());
        viewer.beginVideoFetch();
        QVERIFY(viewer.videoFetching() && !viewer.videoFetchError());
        QCOMPARE(viewer.finishVideoFetch(url, local, QString()), local);
        QVERIFY(!viewer.videoFetching() && !viewer.videoFetchError());

        const auto* saver = client.mediaSaver();
        const QString picture = QStringLiteral("https://example.test/photo.jpg");
        QCOMPARE(saver->viewerSaveUrl(picture, false, false), saver->photoSaveUrl(picture));
        QCOMPARE(saver->viewerSaveUrl(url, true, true), saver->mediaSaveUrl(url));
        QVERIFY(saver->viewerSaveUrl(picture, true, false) != saver->photoSaveUrl(picture));

        auto* shots = client.screenshot();
        QCOMPARE(shots->hintText(QStringLiteral("pen"), QStringLiteral("window"), false, true),
                 QStringLiteral("Drag across the image to draw freehand"));
        QCOMPARE(shots->hintText(QStringLiteral("crop"), QStringLiteral("window_region"), false, true),
                 QStringLiteral("Drag across the image to select a region of the Zalos window"));
        QCOMPARE(shots->hintText(QStringLiteral("crop"), QStringLiteral("window_region"), true, false),
                 QStringLiteral("Kéo chuột trên ảnh để cắt vùng mong muốn"));

        Zalos::Core::Views::AnnotationCanvasItem canvas;
        QVERIFY(!canvas.copyEdited(picture, false, QStringLiteral("unused.png"), 0.0));
        canvas.setScreenshot(shots);
        QVERIFY(canvas.copyEdited(picture, false, QStringLiteral("unused.png"), 0.0));
        canvas.setScreenshot(nullptr);

        const Zalos::Core::Platform::TextUtils utils;
        QCOMPARE(utils.fileTypeColor(QStringLiteral("pdf")), QStringLiteral("#E2574C"));
        QCOMPARE(utils.fileTypeColor(QStringLiteral("unknown")), QStringLiteral("#8A94A6"));
    }

    void testHiddenConversationsZaloStyle() {
        QCOMPARE(HiddenChats::pinDigest("1234"), QString("81dc9bdb52d04dc20036dbd8313ed055"));
        ZaloClient client;
        client.setMyUidForTesting("u-me");
        QVERIFY(!client.hiddenChats()->hasHiddenPin());
        QVERIFY(!client.hiddenChats()->attemptPin("1234"));
        client.setHiddenPinHashForTesting(HiddenChats::pinDigest("2468"));
        QVERIFY(client.hiddenChats()->hasHiddenPin());
        QVERIFY(client.hiddenChats()->attemptPin("2468"));
        for (const char* bad : {"2469", "24680", "246", "abcd", ""}) QVERIFY2(!client.hiddenChats()->attemptPin(bad), bad);

        auto* model = client.conversationModel();
        model->addConversation({.id = "u-hide-a", .name = "Fixture Hidden Friend", .lastMessage = "fixture secret words", .timestampStr = "10:00"});
        model->addConversation({.id = "u-hide-b", .name = "Fixture Visible Friend", .lastMessage = "fixture hello", .timestampStr = "10:01"});
        model->setUnreadCount("u-hide-a", 3);
        model->setUnreadCount("u-hide-b", 2);
        QCOMPARE(model->totalUnreadCount(), 5);
        auto has = [model](const QString& id) {
            for (int r = 0; r < model->rowCount(); ++r)
                if (model->data(model->index(r, 0), ConversationModel::IdRole).toString() == id) return true;
            return false;
        };

        client.handleSyncControlForTesting("hidden_chat", "add_remove", QJsonObject{
            {"add_items", QJsonArray{QJsonObject{{"thread_id", "u-hide-a"}, {"is_group", "0"}}}},
            {"del_items", QJsonArray{}}});
        QVERIFY(client.isConversationHidden("u-hide-a"));
        QVERIFY(!has("u-hide-a"));
        QCOMPARE(model->totalUnreadCount(), 2);
        QVERIFY(!client.canHideConversation("u-hide-a"));
        QVERIFY(client.canHideConversation("u-hide-b"));
        QVERIFY(client.needsHiddenPin("u-hide-a"));
        QVERIFY(!client.needsHiddenPin("u-hide-b"));

        model->setSearchFilter("hidden friend");
        QVERIFY(has("u-hide-a"));
        model->setSearchFilter("secret words");
        QVERIFY(!has("u-hide-a"));
        model->setSearchFilter("2468");
        QVERIFY(model->hiddenPinReveal());
        auto* hidden = client.hiddenSearch();
        hidden->setQuery("2468");
        hidden->runNow();
        QCOMPARE(hidden->count(), 1);
        QCOMPARE(hidden->data(hidden->index(0), MessageSearchModel::ConvIdRole).toString(), QString("u-hide-a"));
        hidden->setQuery("2469");
        hidden->runNow();
        QCOMPARE(hidden->count(), 0);
        model->setSearchFilter("");
        QVERIFY(!model->hiddenPinReveal());

        QSignalSpy hiddenUnreadSpy(client.hiddenChats(), &HiddenChats::unreadChanged);
        emit client.apiClient()->session()->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "9701"}, {"cliMsgId", "9701"}, {"uidFrom", "u-hide-a"}, {"idTo", "u-me"}, {"msgType", "webchat"},
            {"content", "fixture hidden ping"}, {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}},
            false, false);
        QVERIFY(client.hiddenChats()->hiddenUnread());
        QCOMPARE(hiddenUnreadSpy.count(), 1);
        QCOMPARE(client.notificationsForTesting()->shownForTesting("thread:u-hide-a"), 0);
        emit client.apiClient()->session()->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "9702"}, {"cliMsgId", "9702"}, {"uidFrom", "u-hide-b"}, {"idTo", "u-me"}, {"msgType", "webchat"},
            {"content", "fixture visible ping"}, {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}},
            false, false);
        QCOMPARE(client.notificationsForTesting()->shownForTesting("thread:u-hide-b"), 1);
        model->setUnreadCount("u-hide-b", 2);
        QCOMPARE(model->totalUnreadCount(), 2);
        client.hiddenChats()->dismissUnread();
        QVERIFY(!client.hiddenChats()->hiddenUnread());

        client.handleSyncControlForTesting("hidden_chat", "add_remove", QJsonObject{
            {"add_items", QJsonArray{}}, {"del_items", QJsonArray{QJsonObject{{"thread_id", "u-hide-a"}, {"is_group", 0}}}}});
        QVERIFY(!client.isConversationHidden("u-hide-a"));
        QVERIFY(has("u-hide-a"));
        client.handleSyncControlForTesting("hidden_chat", "change_pin",
                                           QJsonObject{{"pin", HiddenChats::pinDigest("1357").toUpper()}});
        QVERIFY(client.hiddenChats()->attemptPin("1357"));
        QVERIFY(!client.hiddenChats()->attemptPin("2468"));
        client.handleSyncControlForTesting("hidden_chat", "add_remove", QJsonObject{
            {"add_items", QJsonArray{QJsonObject{{"thread_id", "u-hide-b"}, {"is_group", 0}}}}, {"del_items", QJsonArray{}}});
        client.handleSyncControlForTesting("hidden_chat", "reset", QJsonObject{});
        QVERIFY(!client.hiddenChats()->hasHiddenPin());
        QVERIFY(!client.isConversationHidden("u-hide-b"));
        QVERIFY(!model->contains("u-hide-b"));
        QVERIFY(model->contains("u-hide-a"));
    }

    void testMyDocumentsIsNotTheLastChat() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.apiClient()->session()->setLoginInfoForTesting(QJsonObject{{"uid", "u-me"}, {"send2me_id", "u-docs"}});
        QCOMPARE(client.myCloudId(), QStringLiteral("u-docs"));
        client.setUserForTesting("u-peer", "Fixture Peer", "");
        Zalos::Core::Models::ConversationItem peer;
        peer.id = "u-peer";
        peer.name = "Fixture Peer";
        client.conversationModel()->upsertConversation(peer);

        client.openMessagesTab();
        QVERIFY(client.currentConversationId().isEmpty());

        client.openMyCloud();
        QCOMPARE(client.currentConversationId(), QStringLiteral("u-docs"));
        client.openMessagesTab();
        QVERIFY2(client.currentConversationId().isEmpty(), "no regular chat yet: Messages shows the welcome screen");

        client.selectConversation("u-peer", "Fixture Peer", "");
        client.openMyCloud();
        QCOMPARE(client.currentConversationId(), QStringLiteral("u-docs"));
        client.openMessagesTab();
        QCOMPARE(client.currentConversationId(), QStringLiteral("u-peer"));
        QCOMPARE(client.currentNavigationTab(), QStringLiteral("messages"));

        client.openMessagesTab();
        QCOMPARE(client.currentConversationId(), QStringLiteral("u-peer"));
    }

    void testAntiPeekingQuickSwitch() {
        ZaloClient client;
        SystemTrayController tray;
        QObject::connect(&tray, &SystemTrayController::antiPeekingToggled, client.settings(), &AppPreferences::setAntiPeeking);
        QObject::connect(client.settings(), &AppPreferences::antiPeekingChanged, &tray, [&]() { tray.setAntiPeeking(client.settings()->antiPeeking()); });
        client.settings()->setAntiPeeking(false);
        emit tray.antiPeekingToggled(true);
        QCOMPARE(client.settings()->antiPeeking(), true);
        client.settings()->setAntiPeeking(false);
        QCOMPARE(client.settings()->antiPeeking(), false);
    }

    void testHideStrangersQuickSwitch() {
        ZaloClient client;
        SystemTrayController tray;
        QObject::connect(&tray, &SystemTrayController::hideStrangersToggled, client.settings(), &AppPreferences::setHideStrangers);
        QObject::connect(client.settings(), &AppPreferences::hideStrangersChanged, &tray, [&]() { tray.setHideStrangers(client.settings()->hideStrangers()); });
        QCOMPARE(client.settings()->hideStrangers(), false);
        emit tray.hideStrangersToggled(true);
        QCOMPARE(client.settings()->hideStrangers(), true);
        client.settings()->setHideStrangers(false);
        QCOMPARE(client.settings()->hideStrangers(), false);
    }

    void testScrollAnchorsBoundedAndToggle() {
        ZaloClient client;
        client.settings()->setRememberScrollPosition(true);
        for (int i = 0; i <= ZaloClient::kMaxScrollAnchors; ++i)
            client.setScrollAnchor(QStringLiteral("c%1").arg(i), QStringLiteral("m%1").arg(i));
        QCOMPARE(client.scrollAnchor(QStringLiteral("c0")), QString());
        QCOMPARE(client.scrollAnchor(QStringLiteral("c1")), QStringLiteral("m1"));
        client.setScrollAnchor(QStringLiteral("c1"), QStringLiteral("m1b"));
        client.setScrollAnchor(QStringLiteral("cx"), QStringLiteral("mx"));
        QCOMPARE(client.scrollAnchor(QStringLiteral("c1")), QStringLiteral("m1b"));
        QCOMPARE(client.scrollAnchor(QStringLiteral("c2")), QString());
        client.settings()->setRememberScrollPosition(false);
        QCOMPARE(client.scrollAnchor(QStringLiteral("c1")), QString());
        client.setScrollAnchor(QStringLiteral("c1"), QStringLiteral("m1c"));
        client.settings()->setRememberScrollPosition(true);
        QCOMPARE(client.scrollAnchor(QStringLiteral("c1")), QString());
        QCOMPARE(client.scrollAnchor(QStringLiteral("cx")), QString());
    }

    void testConversationBarSettingsOrderAndStrangers() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.settings()->setHideStrangers(false);
        QQmlEngine engine;
        prepareEngine(engine);
        engine.rootContext()->setContextProperty(QStringLiteral("ZaloClient"), &client);
        QQmlComponent comp(&engine);
        comp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("SettingsConversationTab"));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
        std::unique_ptr<QObject> obj(comp.create());
        auto* tab = qobject_cast<QQuickItem*>(obj.get());
        QVERIFY(tab != nullptr);
        tab->setWidth(520);
        auto* labels = tab->findChild<QQuickItem*>(QStringLiteral("convLabelStyleRow"));
        auto* split = tab->findChild<QQuickItem*>(QStringLiteral("splitPriorityInboxToggle"));
        auto* strangers = tab->findChild<QQuickItem*>(QStringLiteral("hideStrangersToggle"));
        QVERIFY(labels && split && strangers);
        QTRY_VERIFY(labels->y() < split->y() && split->y() < strangers->y());
        QVERIFY(QMetaObject::invokeMethod(strangers, "toggled", Q_ARG(bool, true)));
        QCOMPARE(client.settings()->hideStrangers(), true);
        QTRY_COMPARE(strangers->property("checked").toBool(), true);
        QVERIFY(QMetaObject::invokeMethod(strangers, "toggled", Q_ARG(bool, false)));
        QCOMPARE(client.settings()->hideStrangers(), false);
        auto* remember = tab->findChild<QQuickItem*>(QStringLiteral("rememberScrollToggle"));
        QVERIFY(remember);
        QTRY_VERIFY(strangers->y() < remember->y());
        client.settings()->setRememberScrollPosition(true);
        QVERIFY(QMetaObject::invokeMethod(remember, "toggled", Q_ARG(bool, false)));
        QCOMPARE(client.settings()->rememberScrollPosition(), false);
        QTRY_COMPARE(remember->property("checked").toBool(), false);
        client.settings()->setRememberScrollPosition(true);
        auto* openLast = tab->findChild<QQuickItem*>(QStringLiteral("openLastChatToggle"));
        QVERIFY(openLast);
        QTRY_VERIFY(strangers->y() < openLast->y() && openLast->y() < remember->y());
        QCOMPARE(client.settings()->openLastChat(), false);
        QVERIFY(QMetaObject::invokeMethod(openLast, "toggled", Q_ARG(bool, true)));
        QCOMPARE(client.settings()->openLastChat(), true);
        QTRY_COMPARE(openLast->property("checked").toBool(), true);
        client.settings()->setOpenLastChat(false);
    }

    void testOpenLastChatAtStartup() {
        const QString owner = QStringLiteral("u-last-owner");
        const QString first = QStringLiteral("u-last-a");
        const QString second = QStringLiteral("u-last-b");
        {
            ZaloOfflineStore store;
            store.clearCache();
            store.bindOwner(owner);
            for (const QString& id : {first, second}) {
                ConversationItem conv;
                conv.id = id;
                conv.name = id;
                store.saveConversation(conv);
            }
        }
        {
            ZaloClient client;
            client.setLoggedInForTesting(true);
            client.setMyUidForTesting(owner);
            QVERIFY(client.openOfflineCacheForTesting(owner));
            client.selectConversation(first, first, QString());
            client.selectConversation(second, second, QString());
            client.openWelcomeScreen();
        }
        const auto startup = [&owner](ZaloClient& client) {
            client.setWindowViewing(false);
            client.setMyUidForTesting(owner);
            client.openOfflineCacheForTesting(owner);
            client.setLoggedInForTesting(true);
            QCoreApplication::processEvents();
        };
        {
            ZaloClient client;
            startup(client);
            client.setWindowViewing(true);
            QCOMPARE(client.currentConversationId(), QString());
            client.settings()->setOpenLastChat(true);
            client.setWindowViewing(false);
            client.setWindowViewing(true);
            QCOMPARE(client.currentConversationId(), QString());
        }
        {
            ZaloClient client;
            startup(client);
            QCOMPARE(client.currentConversationId(), QString());
            client.setWindowViewing(true);
            QCOMPARE(client.currentConversationId(), second);
            client.openWelcomeScreen();
            client.setWindowViewing(false);
            client.setWindowViewing(true);
            QCOMPARE(client.currentConversationId(), QString());
        }
        {
            ZaloClient client;
            startup(client);
            client.selectConversation(first, first, QString());
            client.setWindowViewing(true);
            QCOMPARE(client.currentConversationId(), first);
        }
        {
            ZaloClient client;
            startup(client);
            client.setHiddenThreadsForTesting({first});
            client.setWindowViewing(true);
            QCOMPARE(client.currentConversationId(), QString());
            client.setHiddenThreadsForTesting({});
            client.settings()->setOpenLastChat(false);
            client.offlineStore()->clearCache();
        }
    }

    void testSidebarTypeFilterStranger() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting("u-me");

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 300);

        ConversationItem friendConv;
        friendConv.id = QStringLiteral("u-friend");
        friendConv.name = QStringLiteral("Friend A");
        friendConv.isGroup = false;
        ConversationItem strangerConv;
        strangerConv.id = QStringLiteral("u-stranger");
        strangerConv.name = QStringLiteral("Stranger B");
        strangerConv.isGroup = false;
        ConversationItem myDocs;
        myDocs.id = QStringLiteral("u-docs");
        myDocs.name = QStringLiteral("My Documents");
        myDocs.isGroup = false;
        client.conversationModel()->setFriendContext({QStringLiteral("u-friend")}, {}, QStringLiteral("u-me"), true);
        client.conversationModel()->setConversations({friendConv, strangerConv, myDocs});
        QCOMPARE(client.conversationModel()->rowCount(), 3);

        auto* btn = window->findChild<QQuickItem*>(QStringLiteral("typeFilterButton"));
        QVERIFY(btn != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          btn->mapToScene(QPointF(btn->width() / 2, btn->height() / 2)).toPoint());
        QTest::qWait(100);

        auto* menu = window->findChild<QObject*>(QStringLiteral("typeFilterMenu"));
        QVERIFY(menu != nullptr);
        QVERIFY(menu->property("opened").toBool());

        auto* groupRow = findVisible(window->contentItem(), QStringLiteral("typeFilterGroup"));
        QVERIFY(groupRow != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          groupRow->mapToScene(QPointF(groupRow->width() / 2, groupRow->height() / 2)).toPoint());
        QTest::qWait(100);
        QCOMPARE(client.conversationModel()->typeFilter(), QStringLiteral("group"));

        QMetaObject::invokeMethod(menu, "open");
        QTest::qWait(100);
        auto* strangerRow = findVisible(window->contentItem(), QStringLiteral("typeFilterStranger"));
        QVERIFY(strangerRow != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          strangerRow->mapToScene(QPointF(strangerRow->width() / 2, strangerRow->height() / 2)).toPoint());
        QTest::qWait(100);

        QCOMPARE(client.conversationModel()->typeFilter(), QStringLiteral("stranger"));
        QCOMPARE(client.conversationModel()->rowCount(), 1);
        QCOMPARE(client.conversationModel()->data(client.conversationModel()->index(0, 0), ConversationModel::IdRole).toString(),
                 QStringLiteral("u-stranger"));
    }

    void testGroupSidebarSenderPrefix() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-friend"), QStringLiteral("Minh Anh"), QString());
        client.setGroupForTesting(QStringLiteral("g-team"), QStringLiteral("Project Team"), QString());

        auto* session = client.apiClient()->session();
        emit session->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "70001"},
            {"cliMsgId", "70001"},
            {"uidFrom", "u-friend"},
            {"idTo", "g-team"},
            {"dName", "Minh Anh"},
            {"msgType", "webchat"},
            {"content", "Chao moi nguoi"},
            {"ts", QString::number(1700000100000LL)}
        }}, true, false);

        QCOMPARE(client.conversationModel()->conversation(QStringLiteral("g-team")).senderPrefix,
                 QStringLiteral("Minh Anh: "));

        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        connect(&server, &QTcpServer::newConnection, this, [&server]() {
            while (QTcpSocket* sock = server.nextPendingConnection()) {
                connect(sock, &QTcpSocket::readyRead, sock, [sock]() {
                    sock->readAll();
                    const QJsonObject payload{
                        {"changed_profiles", QJsonObject{
                            {"u-unknown_0", QJsonObject{{"userId", "u-unknown"}, {"displayName", "Hai Dang"}, {"avatar", ""}}}
                        }}
                    };
                    const QByteArray body = QJsonDocument(QJsonObject{{"error_code", 0}, {"data", payload}})
                                                .toJson(QJsonDocument::Compact);
                    sock->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                                + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                    sock->disconnectFromHost();
                });
                connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
            }
        });
        const QString baseUrl = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
        session->setLoginInfoForTesting(QJsonObject{
            {"uid", "u-me"},
            {"zpw_enk", QString::fromLatin1(QByteArray(32, 'A').toBase64())},
            {"zpw_service_map_v3", QJsonObject{{"profile", QJsonArray{baseUrl}}}}
        });

        emit session->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "70002"},
            {"cliMsgId", "70002"},
            {"uidFrom", "u-unknown"},
            {"idTo", "g-team"},
            {"msgType", "webchat"},
            {"content", "Cap nhat tien do"},
            {"ts", QString::number(1700000200000LL)}
        }}, true, false);

        QVERIFY(client.isUserLookupPendingForTesting(QStringLiteral("u-unknown")));
        QCOMPARE(client.conversationModel()->conversation(QStringLiteral("g-team")).senderPrefix, QString());

        client.resolveUnknownUsersForTesting();
        QTRY_COMPARE_WITH_TIMEOUT(client.conversationModel()->conversation(QStringLiteral("g-team")).senderPrefix,
                                  QStringLiteral("Hai Dang: "), 3000);

        client.applyAliasesForTesting(QHash<QString, QString>{{QStringLiteral("u-unknown"), QStringLiteral("Anh Dang")}});
        QCOMPARE(client.conversationModel()->conversation(QStringLiteral("g-team")).senderPrefix,
                 QStringLiteral("Anh Dang: "));

        emit session->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "70003"},
            {"cliMsgId", "70003"},
            {"uidFrom", "u-friend"},
            {"idTo", "g-team"},
            {"msgType", "chat.list.action"},
            {"content", QJsonObject{{"title", "Minh Anh joined the group"}}},
            {"ts", QString::number(1700000300000LL)}
        }}, true, false);
        QCOMPARE(client.conversationModel()->conversation(QStringLiteral("g-team")).senderPrefix, QString());

        {
            ZaloOfflineStore store;
            store.bindOwner(QStringLiteral("u-prefix-backfill"));
            store.clearCache();
            store.bindOwner(QStringLiteral("u-prefix-backfill"));
            store.saveProfile({QStringLiteral("u-friend"), QStringLiteral("Minh Anh"), QString(), false, 0, true, false});
            store.saveProfile({QStringLiteral("g-backfill"), QStringLiteral("Backfill Group"), QString(), true, 5, false, false});
            ConversationItem conv;
            conv.id = QStringLiteral("g-backfill");
            conv.name = QStringLiteral("Backfill Group");
            conv.isGroup = true;
            conv.lastMessage = QStringLiteral("Tin cuoi trong nhom");
            conv.senderPrefix = QString();
            conv.lastTs = 1700000400000LL;
            store.saveConversation(conv);
            MessageItem msg;
            msg.id = QStringLiteral("70004");
            msg.senderId = QStringLiteral("u-friend");
            msg.senderName = QString();
            msg.text = QStringLiteral("Tin cuoi trong nhom");
            msg.setMessageType(MessageType::Text);
            msg.ts = 1700000400000LL;
            store.saveMessage(QStringLiteral("g-backfill"), msg, QJsonObject(), true);
        }

        ZaloClient client2;
        QVERIFY(client2.openOfflineCacheForTesting(QStringLiteral("u-prefix-backfill")));
        QCOMPARE(client2.conversationModel()->conversation(QStringLiteral("g-backfill")).senderPrefix,
                 QStringLiteral("Minh Anh: "));
        client2.offlineStore()->clearCache();
    }

    void testSidebarTagPillAndBadgesKeepTheirSize() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.settings()->setConversationLabelStyle(QStringLiteral("pill"));

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 300);

        ConversationItem shortTag;
        shortTag.id = QStringLiteral("u-tag-short");
        shortTag.name = QStringLiteral("Fixture Tagged");
        shortTag.lastMessage = QString(QStringLiteral("Fixture preview ")).repeated(12);
        shortTag.timestampStr = QStringLiteral("1 gio");
        shortTag.tag = QStringLiteral("Fixture Label");
        shortTag.tagColor = QStringLiteral("#2E7D32");
        shortTag.isMuted = true;
        shortTag.isPinned = true;
        shortTag.unreadCount = 120;
        shortTag.hasUnreadMention = true;

        ConversationItem longTag;
        longTag.id = QStringLiteral("u-tag-long");
        longTag.name = QStringLiteral("Fixture Long Label");
        longTag.lastMessage = QStringLiteral("Fixture preview");
        longTag.timestampStr = QStringLiteral("2 gio");
        longTag.tag = QString(QStringLiteral("<b>Fixture</b> Label ")).repeated(6);

        client.conversationModel()->setConversations({shortTag, longTag});
        TestSupport::waitForUiSettled(window, 200);

        using Zalos::Core::Paint::ConversationRowItem;
        const auto rowOf = [window](const QString& id) {
            ConversationRowItem* found = nullptr;
            const std::function<void(QQuickItem*)> walk = [&](QQuickItem* node) {
                auto* row = qobject_cast<ConversationRowItem*>(node);
                if (row && row->isVisible() && row->property("convId").toString() == id) found = row;
                for (QQuickItem* child : node->childItems()) walk(child);
            };
            walk(window->contentItem());
            return found;
        };
        ConversationRowItem* shortRow = rowOf(shortTag.id);
        ConversationRowItem* longRow = rowOf(longTag.id);
        QVERIFY(shortRow != nullptr && longRow != nullptr);

        for (const ConversationRowItem* row : {shortRow, longRow}) {
            const auto parts = row->layoutParts();
            QVERIFY(!parts.tagPill.isEmpty() && parts.labelIcon.isEmpty());
            QVERIFY(parts.tagPill.width() <= qreal(qRound(96.0 * themeMgr.uiScale())));
            QCOMPARE(parts.tagElided, parts.tagNaturalWidth + 8.0 > 96.0);
            QCOMPARE(parts.tagPill.width(), qMin<qreal>(parts.tagNaturalWidth + qRound(8.0 * themeMgr.uiScale()), qRound(96.0 * themeMgr.uiScale())));
        }
        QVERIFY(!shortRow->layoutParts().tagElided);
        QVERIFY(longRow->layoutParts().tagElided);

        const auto crowded = shortRow->layoutParts();
        const qreal badgeSide = qRound(20.0 * themeMgr.uiScale());
        QCOMPARE(crowded.mentionBadge.size(), QSizeF(badgeSide, badgeSide));
        QVERIFY(crowded.unreadBadge.width() > badgeSide);
        QCOMPARE(crowded.unreadBadge.height(), badgeSide);
        const QList<QRectF> inOrder{crowded.avatar, crowded.subtitle, crowded.tagPill, crowded.mutedIcon,
                                    crowded.pinnedIcon, crowded.mentionBadge, crowded.unreadBadge};
        for (qsizetype i = 0; i < inOrder.size(); ++i) {
            QVERIFY2(!inOrder.at(i).isEmpty(), qPrintable(QString::number(i)));
            QVERIFY2(i == 0 || inOrder.at(i - 1).right() <= inOrder.at(i).left(), qPrintable(QString::number(i)));
        }
        QVERIFY(crowded.unreadBadge.right() <= shortRow->width());
        QVERIFY(crowded.title.right() <= crowded.time.left());
        QVERIFY(longRow->layoutParts().mentionBadge.isEmpty());
        QVERIFY(longRow->layoutParts().unreadBadge.isEmpty());

        client.settings()->setConversationLabelStyle(QStringLiteral("icon"));
        for (const ConversationRowItem* row : {shortRow, longRow}) {
            QTRY_VERIFY(!row->layoutParts().labelIcon.isEmpty());
            QVERIFY(row->layoutParts().tagPill.isEmpty());
        }
        client.settings()->setConversationLabelStyle(QStringLiteral("pill"));

        shortTag.unreadCount = 0;
        shortTag.hasUnreadMention = false;
        longTag.unreadCount = 1;
        client.conversationModel()->setConversations({shortTag, longTag});
        QTRY_VERIFY(rowOf(longTag.id) && rowOf(longTag.id)->unreadCount() == 1);
        QTRY_COMPARE(rowOf(longTag.id)->badgeScale(), 1.0);
        QCOMPARE(rowOf(longTag.id)->layoutParts().unreadBadge.size(), QSizeF(badgeSide, badgeSide));
        QVERIFY(rowOf(shortTag.id) != nullptr);
        QVERIFY(rowOf(shortTag.id)->layoutParts().unreadBadge.isEmpty());
        QVERIFY(rowOf(shortTag.id)->layoutParts().mentionBadge.isEmpty());
    }

    void testReusedConversationRowMeasuresOnce() {
        struct Probe : Paint::ConversationRowItem {
            int passes{0};
            void measure() override {
                ++passes;
                Paint::ConversationRowItem::measure();
            }
        };
        ThemeManager themeMgr;
        Models::ConversationItem person;
        person.id = QStringLiteral("u-row-1");
        person.name = QStringLiteral("Fixture One");
        person.lastMessage = QStringLiteral("Fixture line");
        person.timestampStr = QStringLiteral("10:01");
        person.lastTs = 2000;
        Models::ConversationItem group;
        group.id = QStringLiteral("g-row-2");
        group.name = QStringLiteral("Fixture Two");
        group.isGroup = true;
        group.isMuted = true;
        group.memberCount = 5;
        group.unreadCount = 3;
        group.lastMessage = QStringLiteral("Fixture other");
        group.timestampStr = QStringLiteral("10:02");
        group.lastTs = 1000;
        Models::ConversationModel model;
        model.setConversations({person, group});
        const auto dataAt = [&model](int row) {
            return model.index(row).data(Models::ConversationModel::RowDataRole).value<Models::ConversationRowData>();
        };

        Probe row;
        row.setSize(QSizeF(300, 72));
        row.setRowData(dataAt(0));
        static_cast<QQmlParserStatus&>(row).componentComplete();
        row.passes = 0;
        row.setRowData(dataAt(0));
        QCOMPARE(row.passes, 0);
        row.setRowData(dataAt(1));
        QCOMPARE(row.passes, 1);
        QCOMPARE(row.convId(), QStringLiteral("g-row-2"));
        QCOMPARE(row.title(), QStringLiteral("Fixture Two"));
        QCOMPARE(row.unreadCount(), 3);
        QVERIFY(row.isMuted());

        QSignalSpy changes(&model, &QAbstractItemModel::dataChanged);
        model.setMuted(QStringLiteral("g-row-2"), false);
        QCOMPARE(changes.count(), 1);
        const auto roles = changes.first().at(2).value<QList<int>>();
        QVERIFY(roles.contains(int(Models::ConversationModel::IsMutedRole)));
        QVERIFY(roles.contains(int(Models::ConversationModel::RowDataRole)));
        row.setRowData(dataAt(1));
        QCOMPARE(row.passes, 2);
        QVERIFY(!row.isMuted());
    }

    void testWelcomeSlidesFollowTheIndex() {
        ZaloClient client;
        Views::WelcomeSlides slides;
        QCOMPARE(slides.count(), 14);
        QSignalSpy changed(&slides, &Views::WelcomeSlides::changed);
        for (int i = 0; i < slides.count(); ++i) {
            slides.setIndex(i);
            QVERIFY(!slides.title().isEmpty());
            QVERIFY(!slides.text().isEmpty());
            QVERIFY2(!slides.text().contains(QLatin1Char('%')), qPrintable(slides.text()));
        }
        QCOMPARE(changed.count(), 13);
        slides.setIndex(7);
        QVERIFY(!slides.keys().isEmpty());
        QVERIFY(!slides.moreKeys().isEmpty());
        QVERIFY(slides.label().isEmpty());
        QCOMPARE(slides.stepFrom(13, 1), 0);
        QCOMPARE(slides.stepFrom(0, -1), 13);
    }

    void testCacheKindsNameThemselves() {
        using Zalos::Core::Platform::StorageManager;
        QCOMPARE(StorageManager::cacheLabel(QStringLiteral("avatars"), true), QStringLiteral("Avatars"));
        QCOMPARE(StorageManager::cacheLabel(QStringLiteral("avatars"), false), QStringLiteral("Ảnh đại diện"));
        QCOMPARE(StorageManager::cacheLabel(QStringLiteral("fixture"), true), QStringLiteral("fixture"));
    }

    void testAvatarRingsFollowTheSurfaceBehindThem() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        const auto restoreLook = qScopeGuard([&themeMgr] {
            themeMgr.setThemeMode(0);
            themeMgr.setDarkVariant(0);
            themeMgr.setFontChoice(QString());
            themeMgr.setInterfaceScalePercent(100);
        });

        QList<ConversationItem> people;
        for (const char* key : {"current", "pinned", "hovered", "plain"}) {
            ConversationItem person;
            person.id = QStringLiteral("u-ring-") + QLatin1String(key);
            person.name = QStringLiteral("Fixture ") + QLatin1String(key);
            person.isOnline = true;
            person.isPinned = person.id.endsWith(QLatin1String("pinned"));
            people.append(person);
        }
        ConversationItem group;
        group.id = QStringLiteral("g-ring");
        group.name = QStringLiteral("Fixture Group");
        group.isGroup = true;
        group.memberCount = 7;
        QVariantList members;
        for (int i = 0; i < 4; ++i) members.append(QVariantMap{{QStringLiteral("name"), QStringLiteral("Member %1").arg(i)}, {QStringLiteral("avatar"), QString()}});
        people.append(group);
        client.conversationModel()->setConversations(people);
        client.conversationModel()->setMemberAvatars(group.id, members);

        const auto rowsOf = [](QQuickWindow* window) {
            QHash<QString, ConversationRowItem*> rows;
            const std::function<void(QQuickItem*)> walk = [&](QQuickItem* node) {
                auto* row = qobject_cast<ConversationRowItem*>(node);
                if (row && row->isVisible()) rows.insert(row->property("convId").toString(), row);
                for (QQuickItem* child : node->childItems()) walk(child);
            };
            walk(window->contentItem());
            return rows;
        };
        const auto open = [&](QQmlApplicationEngine& engine) {
            auto* window = openMainWindow(engine, QSize(1280, 800));
            if (window) TestSupport::waitForUiSettled(window, 600);
            return window;
        };
        const auto shoot = [&](QQuickWindow* window) {
            const auto rows = rowsOf(window);
            if (auto* row = rows.value(QStringLiteral("u-ring-hovered"))) {
                QHoverEvent enter(QEvent::HoverEnter, QPointF(200.0, 30.0), QPointF(200.0, 30.0), QPointF(-1.0, -1.0));
                QCoreApplication::sendEvent(row, &enter);
            }
            QTest::qWait(400);
            return window->grabWindow().convertToFormat(QImage::Format_RGB32);
        };

        QQmlApplicationEngine engine;
        QQuickWindow* window = open(engine);
        QVERIFY(window != nullptr);
        selectConversationSettled(client, QStringLiteral("u-ring-current"), QStringLiteral("Fixture current"), QString());
        TestSupport::waitForUiSettled(window, 600);
        QPalette systemDark = ThemeManager::adwaitaPalette(true);
        const QStringList families = themeMgr.availableFontFamilies();
        QVERIFY(!families.isEmpty());
        const std::vector<std::pair<const char*, std::function<void()>>> looks{
            {"dark", [&] { themeMgr.setThemeMode(1); }},
            {"light", [&] { themeMgr.setThemeMode(0); }},
            {"font", [&] { themeMgr.setFontChoice(families.first()); }},
            {"black_125", [&] { themeMgr.setThemeMode(1); themeMgr.setDarkVariant(1); themeMgr.setInterfaceScalePercent(125); }},
            {"system_150", [&] { themeMgr.setFontChoice(QString()); themeMgr.setSystemPaletteForTesting(systemDark); themeMgr.setThemeMode(2); themeMgr.setInterfaceScalePercent(150); }},
            {"light_again", [&] { themeMgr.setInterfaceScalePercent(100); themeMgr.setThemeMode(0); }},
        };
        for (const auto& [name, change] : looks) {
            change();
            const QImage after = shoot(window);
            after.save(QStringLiteral(ZALOS_BUILD_DIR "/ui_avatar_rings_%1.png").arg(QLatin1String(name)));
            const qreal dpr = window->effectiveDevicePixelRatio();
            const auto rows = rowsOf(window);
            QHash<QString, AvatarItem*> avatars{{QStringLiteral("rail"), window->findChild<AvatarItem*>(QStringLiteral("railAvatar"))},
                                                {QStringLiteral("header"), window->findChild<AvatarItem*>(QStringLiteral("chatHeaderAvatar"))}};
            for (const ConversationItem& item : std::as_const(people)) {
                QVERIFY2(rows.contains(item.id), qPrintable(item.id));
                avatars.insert(item.id, rows.value(item.id)->avatar());
            }
            for (auto it = avatars.cbegin(); it != avatars.cend(); ++it) {
                const AvatarItem* avatar = it.value();
                QVERIFY2(avatar != nullptr, qPrintable(it.key()));
                if (!avatar->statusDotShown()) continue;
                const QPoint beside = (avatar->mapToScene(QPointF(-3.0, avatar->height() / 2.0)) * dpr).toPoint();
                const QString problem = TestSupport::ringProblem(after, avatar, after.pixelColor(beside));
                QVERIFY2(problem.isEmpty(), qPrintable(QLatin1String(name) + QStringLiteral(", ") + it.key() + QStringLiteral(": ") + problem));
            }
            QCOMPARE(rows.value(QStringLiteral("u-ring-current"))->selected(), true);
            QCOMPARE(rows.value(QStringLiteral("u-ring-hovered"))->hovered(), true);

            QHash<QString, QImage> looksOf;
            for (auto it = avatars.cbegin(); it != avatars.cend(); ++it) looksOf.insert(it.key(), after.copy(TestSupport::avatarPixels(it.value())));
            QQmlApplicationEngine freshEngine;
            QQuickWindow* fresh = open(freshEngine);
            QVERIFY(fresh != nullptr);
            const QImage expected = shoot(fresh);
            const auto freshRows = rowsOf(fresh);
            for (auto it = looksOf.cbegin(); it != looksOf.cend(); ++it) {
                const AvatarItem* same = it.key() == QLatin1String("rail")     ? fresh->findChild<AvatarItem*>(QStringLiteral("railAvatar"))
                                         : it.key() == QLatin1String("header") ? fresh->findChild<AvatarItem*>(QStringLiteral("chatHeaderAvatar"))
                                                                               : (freshRows.contains(it.key()) ? freshRows.value(it.key())->avatar() : nullptr);
                QVERIFY2(same != nullptr, qPrintable(it.key()));
                const QString problem = TestSupport::lookProblem(it.value(), expected.copy(TestSupport::avatarPixels(same)), TestSupport::pixelSlack(fresh));
                QVERIFY2(problem.isEmpty(), qPrintable(QLatin1String(name) + QStringLiteral(", ") + it.key() + QStringLiteral(": ") + problem));
            }
        }
    }

    void testConversationRowAnswersThePointerAndSwipes() {
        using Zalos::Core::Paint::ConversationRowItem;
        ThemeManager themeMgr;
        QQuickWindow window;
        window.resize(400, 200);
        ConversationRowItem row;
        row.setParentItem(window.contentItem());
        row.setSize(QSizeF(400, 72));
        row.setSwipeRevealWidth(144);
        static_cast<QQmlParserStatus&>(row).componentComplete();
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        QSignalSpy clicks(&row, &ConversationRowItem::primaryClicked);
        QSignalSpy menus(&row, &ConversationRowItem::contextMenuRequested);
        const QPoint spot(200, 36);
        QTest::mouseMove(&window, QPoint(200, 150));
        QTest::mouseMove(&window, spot);
        QTRY_VERIFY(row.hovered());
        QTest::mouseClick(&window, Qt::LeftButton, Qt::ControlModifier, spot);
        QCOMPARE(clicks.count(), 1);
        QVERIFY(clicks.first().at(0).toInt() & Qt::ControlModifier);
        QTest::mouseClick(&window, Qt::RightButton, Qt::NoModifier, spot);
        QCOMPARE(menus.count(), 1);
        QCOMPARE(QPointF(menus.first().at(0).toReal(), menus.first().at(1).toReal()), QPointF(spot));

        QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, spot);
        QTest::mouseMove(&window, QPoint(40, 36));
        QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, QPoint(40, 36));
        QCOMPARE(row.swipeX(), 0.0);
        QCOMPARE(clicks.count(), 2);

        QPointingDevice* touch = QTest::createTouchDevice(QInputDevice::DeviceType::TouchScreen);
        QTest::touchEvent(&window, touch).press(0, spot, &window);
        QTest::touchEvent(&window, touch).move(0, QPoint(180, 36), &window);
        QTest::touchEvent(&window, touch).move(0, QPoint(40, 36), &window);
        QTest::touchEvent(&window, touch).release(0, QPoint(40, 36), &window);
        QTRY_COMPARE(row.swipeX(), -144.0);
        QCOMPARE(clicks.count(), 2);

        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, spot);
        QTRY_COMPARE(row.swipeX(), 0.0);
        QCOMPARE(clicks.count(), 2);
    }

    void testLayerTabTypingDotsAndScrollBarDrawThemselves() {
        using Zalos::Core::Paint::LayerTabItem;
        using Zalos::Core::Paint::TypingDotsItem;
        using Zalos::Core::Paint::ZScrollBarBase;
        ThemeManager themeMgr;
        const auto restore = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        themeMgr.setInterfaceScalePercent(90);
        QQuickWindow window;
        window.resize(400, 300);

        LayerTabItem tab;
        tab.setParentItem(window.contentItem());
        tab.setTitle(QStringLiteral("Fixture tab"));
        static_cast<QQmlParserStatus&>(tab).componentComplete();
        QCOMPARE(tab.height(), 36.0);
        const qreal plain = tab.width();
        QVERIFY(plain > 0.0 && tab.layoutParts().badge.isEmpty());
        tab.setBadgeCount(3);
        QVERIFY(tab.width() >= plain + 20.0);
        QCOMPARE(tab.layoutParts().badge.height(), 15.0);
        QCOMPARE(tab.layoutParts().badge.right(), tab.width());
        QVERIFY(tab.layoutParts().divider.isEmpty());
        const qreal undivided = tab.width();
        tab.setDivided(true);
        QCOMPARE(tab.width(), undivided);
        QCOMPARE(tab.layoutParts().divider, QRectF(-9, 12, 1, 12));

        TypingDotsItem dots;
        dots.setParentItem(window.contentItem());
        dots.setY(100);
        static_cast<QQmlParserStatus&>(dots).componentComplete();
        QCOMPARE(dots.implicitWidth(), 18.0);
        QVERIFY(!dots.stepping());
        dots.setRunning(true);
        QVERIFY(dots.stepping());
        dots.setVisible(false);
        QVERIFY(!dots.stepping());
        dots.setVisible(true);
        QVERIFY(dots.stepping());
        dots.setRunning(false);
        QVERIFY(!dots.stepping());
        QCOMPARE(TypingDotsItem::lift(0, 0), 0.0);
        QCOMPARE(TypingDotsItem::lift(0, 240), 3.0);
        QCOMPARE(TypingDotsItem::lift(0, 480), 0.0);
        QCOMPARE(TypingDotsItem::lift(1, 140), 0.0);
        QCOMPARE(TypingDotsItem::lift(1, 380), 3.0);

        QQuickItem flick;
        flick.setParentItem(window.contentItem());
        flick.setY(60);
        flick.setSize(QSizeF(100, 200));
        flick.setProperty("contentHeight", 1000.0);
        flick.setProperty("contentY", 0.0);
        ZScrollBarBase bar;
        bar.setParentItem(&flick);
        bar.setWidth(8);
        bar.setHeight(200);
        bar.setFlickable(&flick);
        bar.setSize(0.2);
        static_cast<QQmlParserStatus&>(bar).componentComplete();
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QCOMPARE(bar.thumbRect(), QRectF(1, 1, 6, 40));
        QVERIFY(!bar.shown());
        QCOMPARE(bar.thumbOpacity(), 0.0);
        bar.setActive(true);
        QTRY_COMPARE(bar.thumbOpacity(), 0.75);
        bar.setActive(false);
        QTRY_COMPARE(bar.thumbOpacity(), 0.0);

        QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, QPoint(4, 70));
        QVERIFY(bar.pressed());
        QTest::mouseMove(&window, QPoint(4, 149));
        QCOMPARE(flick.property("contentY").toDouble(), 400.0);
        QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, QPoint(4, 149));
        QVERIFY(!bar.pressed());
    }

    void testTextPairWrapsAndElides() {
        using Zalos::Core::Paint::TextPairItem;
        ThemeManager themeMgr;
        const auto restore = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        themeMgr.setInterfaceScalePercent(100);
        QQuickWindow window;
        window.resize(400, 200);
        TextPairItem pair;
        pair.setParentItem(window.contentItem());
        pair.setTitle(QStringLiteral("Fixture title"));
        static_cast<QQmlParserStatus&>(pair).componentComplete();
        const qreal titleOnly = pair.implicitHeight();
        QVERIFY(titleOnly > 0.0);
        pair.setDetail(QStringLiteral("Fixture words ").repeated(20).trimmed());
        QCOMPARE(pair.detailTop(), titleOnly + 2.0);
        const qreal natural = pair.implicitWidth();
        QVERIFY(natural > 400.0);
        pair.setWidth(200);
        QCOMPARE(pair.implicitWidth(), natural);
        const qreal oneLine = pair.implicitHeight();
        pair.setDetailLines(0);
        QVERIFY(pair.implicitHeight() > oneLine * 2.0);
        const qreal narrow = pair.implicitHeight();
        pair.setWidth(390);
        QVERIFY(pair.implicitHeight() < narrow);
        pair.setTitle(QString());
        QCOMPARE(pair.detailTop(), 0.0);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(!window.grabWindow().isNull());
    }

    void testTileDrawsItsStatesAndAnswersThePointer() {
        using Zalos::Core::Paint::TileItem;
        ThemeManager themeMgr;
        const auto restore = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        themeMgr.setInterfaceScalePercent(90);
        QQuickWindow window;
        window.resize(400, 200);
        TileItem tile;
        tile.setParentItem(window.contentItem());
        tile.setSize(QSizeF(200, 40));
        tile.setText(QStringLiteral("Fixture"));
        static_cast<QQmlParserStatus&>(tile).componentComplete();
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        const QRectF centred = tile.layoutParts().text;
        const qreal textWidth = tile.implicitWidth();
        QVERIFY(qAbs(centred.left() - (200.0 - textWidth) / 2.0) <= 1.0);
        tile.setIconName(QStringLiteral("close"));
        tile.setItemSpacing(6);
        QCOMPARE(tile.implicitWidth(), textWidth + 16 + 6);
        tile.setLeftAligned(true);
        tile.setLeftInset(10);
        tile.setRightInset(30);
        QCOMPARE(tile.layoutParts().icon, QRectF(10, 12, 16, 16));
        QCOMPARE(tile.layoutParts().text.left(), 32.0);
        QCOMPARE(tile.layoutParts().text.right(), 170.0);
        tile.setDetail(QStringLiteral("Fixture detail"));
        QCOMPARE(tile.layoutParts().detail.top(), tile.layoutParts().text.bottom());

        QTest::mouseMove(&window, QPoint(100, 150));
        QCOMPARE(tile.fillNow(), themeMgr.hoverClearColor());
        QTest::mouseMove(&window, QPoint(100, 20));
        QTRY_VERIFY(tile.hovered());
        QCOMPARE(tile.fillNow(), themeMgr.hoverColor());
        tile.setHoverTextColor(Qt::red);
        QCOMPARE(tile.inkNow(), QColor(Qt::red));
        tile.setReusing(true);
        QCOMPARE(tile.fillNow(), themeMgr.hoverClearColor());
        tile.setReusing(false);
        tile.setColor(Qt::green);
        QCOMPARE(tile.fillNow(), QColor(Qt::green));
        tile.setSelected(true);
        QCOMPARE(tile.fillNow(), QColor(Qt::green));
        tile.setSelectedColor(Qt::blue);
        tile.setBorderWidth(1);
        tile.setSelectedBorderWidth(2);
        QCOMPARE(tile.fillNow(), QColor(Qt::blue));
        QCOMPARE(tile.borderWidthNow(), 2.0);
        QCOMPARE(tile.borderNow(), themeMgr.borderColor());
        QCOMPARE(tile.inkNow(), themeMgr.textColor());

        QSignalSpy clicks(&tile, &TileItem::clicked);
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, QPoint(100, 20));
        QCOMPARE(clicks.count(), 1);
        tile.setAvailable(false);
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, QPoint(100, 20));
        QCOMPARE(clicks.count(), 1);
        QCOMPARE(tile.cursor().shape(), Qt::ForbiddenCursor);
        tile.setAvailable(true);
        tile.setEnabled(false);
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, QPoint(100, 20));
        QCOMPARE(clicks.count(), 1);
    }

    void testSidebarTextsFollowFiltersAndLanguage() {
        using Zalos::Core::Platform::Language;
        using Zalos::Core::Views::SidebarState;
        ZaloClient client;
        const bool wasEnglish = Language::instance().english();
        const auto restore = qScopeGuard([wasEnglish] { Language::instance().setEnglish(wasEnglish); });
        Language::instance().setEnglish(true);
        SidebarState view;
        auto* model = client.conversationModel();
        QVERIFY(!view.bannerShown() && !view.typeFiltered() && !view.labelFiltered());
        QCOMPARE(view.emptyTitle(), QStringLiteral("No conversations yet"));
        QCOMPARE(view.emptyIcon(), QStringLiteral("chat"));
        model->setViewMode(QStringLiteral("direct"));
        QCOMPARE(view.emptyTitle(), QStringLiteral("No direct messages"));
        model->setSearchFilter(QStringLiteral("fixture nobody"));
        QCOMPARE(view.emptyTitle(), QStringLiteral("No matching results"));
        QCOMPARE(view.emptyIcon(), QStringLiteral("search"));
        QVERIFY(!view.emptyHint().isEmpty());
        view.setProperty("lookupEligible", true);
        QVERIFY(view.emptyHint().isEmpty());
        QSignalSpy filters(&view, &SidebarState::filterChanged);
        model->setTypeFilter(QStringLiteral("group"));
        QVERIFY(filters.count() > 0 && view.typeFiltered());
        QCOMPARE(view.typeTip(), QStringLiteral("Conversation filter: Groups only"));
        Language::instance().setEnglish(false);
        QCOMPARE(view.typeTip(), QStringLiteral("Phân loại hội thoại: Chỉ hội thoại nhóm"));
        client.setLoggedInForTesting(true);
        QVERIFY(view.bannerShown() && !view.live() && !view.paused());
        QCOMPARE(view.bannerText(), QStringLiteral("Đang kết nối máy chủ…"));
    }

    void testTileRowLaysOutAndAnswersThePointer() {
        using Zalos::Core::Paint::TileRowItem;
        namespace ScenePaint = Zalos::Core::Paint::ScenePaint;
        Zalos::Core::Platform::TextUtils sharedWords;
        ThemeManager themeMgr;
        const auto restore = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        themeMgr.setInterfaceScalePercent(90);
        QQuickWindow window;
        window.resize(400, 200);
        TileRowItem row;
        row.setParentItem(window.contentItem());
        row.setSize(QSizeF(400, 62));
        row.setCard(true);
        row.setItemType(QStringLiteral("file"));
        row.setFileExt(QStringLiteral("sqlite"));
        row.setHeadline(QStringLiteral("Fixture name ").repeated(12) + QStringLiteral(".sqlite"));
        row.setTimeText(QStringLiteral("01/02/2024 09:30"));
        row.setDetail(QStringLiteral("1 KB"));
        static_cast<QQmlParserStatus&>(row).componentComplete();

        QCOMPARE(row.layoutParts().tile, QRectF(10, 7, 40, 48));
        QCOMPARE(row.tileText(), QStringLiteral("SQLI"));
        QVERIFY(row.tileIcon().isEmpty());
        row.setFileExt(QString());
        QCOMPARE(row.tileText(), QStringLiteral("FILE"));
        QCOMPARE(row.layoutParts().headline.left(), 62.0);
        QCOMPARE(row.layoutParts().headline.right(), 390.0);
        QCOMPARE(row.layoutParts().detail.left(), row.layoutParts().time.right() + 8.0);
        QCOMPARE(row.layoutParts().detail.top(), row.layoutParts().time.top());
        QVERIFY(row.layoutParts().overline.isEmpty() && row.layoutParts().dot.isEmpty());
        const ScenePaint::TextLine name(row.headline(), ScenePaint::uiFont(13), 200.0, Qt::ElideMiddle);
        QVERIFY(name.elided() && name.width() <= 200.0);
        QVERIFY(name.layout()->text().endsWith(QStringLiteral(".sqlite")));

        const QList<std::pair<QString, QString>> icons{
            {QStringLiteral("media"), QStringLiteral("image")}, {QStringLiteral("video"), QStringLiteral("video")},
            {QStringLiteral("link"), QStringLiteral("link")}, {QStringLiteral("voice"), QStringLiteral("mic")},
            {QStringLiteral("map"), QStringLiteral("map_google")}, {QStringLiteral("bank"), QStringLiteral("bank")}};
        const auto playMarks = [&row] {
            return std::ranges::count_if(row.childItems(), [](const QQuickItem* child) { return child->isVisible(); });
        };
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const Zalos::Core::Platform::TextUtils* const words = &sharedWords;
        QTRY_VERIFY(!window.grabWindow().isNull());
        QCOMPARE(Zalos::Core::Platform::TextUtils::s_instance, words);
        for (const auto& [type, icon] : icons) {
            row.setItemType(type);
            QCOMPARE(row.tileIcon(), icon);
            QCOMPARE(row.layoutParts().tile, QRectF(10, 10, 42, 42));
            QCOMPARE(playMarks(), type == QLatin1String("video") ? 1 : 0);
        }
        row.setPictureShown(true);
        QVERIFY(row.tileIcon().isEmpty());

        QSignalSpy clicks(&row, &TileRowItem::clicked);
        QSignalSpy picks(&row, &TileRowItem::pickRequested);
        QSignalSpy menus(&row, &TileRowItem::menuRequested);
        const QPoint spot(120, 30);
        QTest::mouseMove(&window, QPoint(120, 150));
        QTest::mouseMove(&window, spot);
        QTRY_VERIFY(row.hovered());
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, spot);
        QCOMPARE(clicks.count(), 1);
        QTest::mouseClick(&window, Qt::LeftButton, Qt::ControlModifier, spot);
        QCOMPARE(picks.count(), 1);
        QTest::mouseClick(&window, Qt::RightButton, Qt::NoModifier, spot);
        QCOMPARE(menus.count(), 1);
        QCOMPARE(QPointF(menus.first().at(0).toReal(), menus.first().at(1).toReal()), QPointF(spot));
        QTest::mousePress(&window, Qt::RightButton, Qt::NoModifier, spot);
        QTest::mouseRelease(&window, Qt::RightButton, Qt::NoModifier, QPoint(120, 150));
        QCOMPARE(menus.count(), 1);
        QVERIFY(!row.pressed());

        using Zalos::Core::Platform::InputActivity;
        std::unique_ptr<InputActivity> owned;
        if (!InputActivity::s_instance) owned = std::make_unique<InputActivity>();
        window.installEventFilter(InputActivity::s_instance);
        QPointingDevice* touch = QTest::createTouchDevice(QInputDevice::DeviceType::TouchScreen);
        QTest::touchEvent(&window, touch).press(0, spot, &window);
        QTRY_COMPARE(menus.count(), 2);
        QTest::touchEvent(&window, touch).release(0, spot, &window);
        QCOMPARE(clicks.count(), 1);
        QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, spot);
        QTest::qWait(QGuiApplication::styleHints()->mousePressAndHoldInterval() + 200);
        QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, spot);
        QCOMPARE(menus.count(), 2);
        QCOMPARE(clicks.count(), 2);
        window.removeEventFilter(InputActivity::s_instance);

        row.setCard(false);
        row.setHeight(72);
        row.setOverline(QStringLiteral("Fixture kind"));
        row.setSeen(false);
        const auto parts = row.layoutParts();
        QCOMPARE(parts.tile, QRectF(12, 12, 48, 48));
        QCOMPARE(parts.dot, QRectF(400 - 14 - 8, 72 - 14 - 8, 8, 8));
        QCOMPARE(parts.time.right(), 388.0);
        QCOMPARE(parts.headline.right(), parts.time.left() - 8.0);
        QCOMPARE(parts.overline.left(), 72.0);
        QVERIFY(parts.overline.bottom() < parts.headline.top() && parts.headline.bottom() < parts.detail.top());
        row.setTimeText(QString());
        QCOMPARE(row.layoutParts().headline.right(), 400.0 - 26.0);
        QTest::mouseClick(&window, Qt::RightButton, Qt::NoModifier, spot);
        QCOMPARE(menus.count(), 2);
        QTest::mouseClick(&window, Qt::LeftButton, Qt::ControlModifier, spot);
        QCOMPARE(picks.count(), 1);
        QCOMPARE(clicks.count(), 3);
    }

    void testCompactTileRowLaysOutFilesAndLinks() {
        using Zalos::Core::Paint::TileRowItem;
        ThemeManager themeMgr;
        const auto restore = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        themeMgr.setInterfaceScalePercent(90);
        QQuickWindow window;
        window.resize(300, 300);
        TileRowItem row;
        row.setParentItem(window.contentItem());
        row.setSize(QSizeF(280, 48));
        row.setCompact(true);
        row.setItemType(QStringLiteral("file"));
        row.setFileExt(QStringLiteral("pdf"));
        row.setHeadline(QStringLiteral("fixture-report.pdf"));
        row.setDetail(QStringLiteral("46,9 KB"));
        static_cast<QQmlParserStatus&>(row).componentComplete();

        QCOMPARE(row.tileText(), QStringLiteral("PDF"));
        QCOMPARE(row.layoutParts().tile, QRectF(4, 8, 32, 32));
        QCOMPARE(row.layoutParts().headline.left(), 44.0);
        QCOMPARE(row.layoutParts().headline.right(), 276.0);
        QCOMPARE(row.layoutParts().detail.top(), row.layoutParts().headline.bottom() + 1.0);
        QVERIFY(row.layoutParts().overline.isEmpty() && row.layoutParts().time.isEmpty() && row.layoutParts().dot.isEmpty());
        const qreal two = row.layoutParts().headline.top();
        row.setDetail(QString());
        QVERIFY(row.layoutParts().headline.top() > two);

        row.setItemType(QStringLiteral("link"));
        row.setIcon(QStringLiteral("link"));
        row.setHeight(44);
        QCOMPARE(row.tileIcon(), QStringLiteral("link"));
        QCOMPARE(row.layoutParts().tile, QRectF(4, 14, 16, 16));
        QCOMPARE(row.layoutParts().headline.left(), 28.0);
        row.setHeight(200);
        QCOMPARE(row.layoutParts().tile, QRectF(4, 200 - 44 + 14, 16, 16));
    }

    void testSearchRowsShowGroupMemberPictures() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError|Unable to assign")));
        using Zalos::Core::Models::MessageSearchModel;
        ZaloClient client;
        ThemeManager themeMgr;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-pic-a"), QStringLiteral("Fixture A"), QString());
        client.setUserForTesting(QStringLiteral("u-pic-b"), QStringLiteral("Fixture B"), QString());
        const QJsonArray members{"u-pic-a_1", "u-pic-b_1", "u-me_1"};
        client.applyGroupInfoForTesting(QJsonObject{
            {"g-pic-plain", QJsonObject{{"name", "Fixture Plain Group"}, {"totalMember", 3}, {"memVerList", members}}},
            {"g-pic-own", QJsonObject{{"name", "Fixture Own Picture Group"}, {"totalMember", 3}, {"memVerList", members},
                                      {"avt", "https://pictures.example.invalid/group.jpg"}}}});

        auto* people = client.peopleSearch();
        people->setQuery(QStringLiteral("fixture group"));
        people->runNow();
        QCOMPARE(people->count(), 2);
        const auto hitOf = [people](const QString& id) {
            for (int row = 0; row < people->count(); ++row) {
                if (people->data(people->index(row), MessageSearchModel::ConvIdRole).toString() == id) return people->index(row);
            }
            return QModelIndex();
        };
        const QModelIndex plain = hitOf(QStringLiteral("g-pic-plain"));
        const QModelIndex own = hitOf(QStringLiteral("g-pic-own"));
        QVERIFY(plain.isValid() && own.isValid());
        QCOMPARE(plain.data(MessageSearchModel::MemberAvatarsRole).toList().size(), 3);
        QCOMPARE(plain.data(MessageSearchModel::MemberCountRole).toInt(), 3);
        QVERIFY(!own.data(MessageSearchModel::AvatarRole).toString().isEmpty());
        QVERIFY(own.data(MessageSearchModel::MemberAvatarsRole).toList().isEmpty());

        QSignalSpy changed(people, &QAbstractItemModel::dataChanged);
        client.conversationModel()->setMemberAvatars(QStringLiteral("g-pic-plain"),
                                                     {QVariantMap{{"name", "Fixture C"}, {"avatar", ""}}, QVariantMap{{"name", "Fixture D"}, {"avatar", ""}}});
        QCOMPARE(changed.count(), 1);
        QCOMPARE(plain.data(MessageSearchModel::MemberAvatarsRole).toList().size(), 2);

        QQmlEngine engine;
        prepareEngine(engine);
        QQuickWindow window;
        window.resize(360, 600);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QQmlComponent comp(&engine);
        comp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("SidebarSearchResults"));
        const std::unique_ptr<QObject> object(comp.createWithInitialProperties(
            {{QStringLiteral("searching"), true}, {QStringLiteral("searchTab"), QStringLiteral("people")}}));
        auto* results = qobject_cast<QQuickItem*>(object.get());
        QVERIFY2(results != nullptr, qPrintable(comp.errorString()));
        results->setParentItem(window.contentItem());
        results->setSize(QSizeF(360, 600));
        const auto pictures = [results]() {
            QList<QQuickItem*> found;
            findVisual(results, QStringLiteral("personAvatar"), found);
            QList<int> counts;
            for (const QQuickItem* avatar : std::as_const(found)) {
                if (avatar->property("isGroup").toBool()) counts << int(avatar->property("memberAvatars").toList().size());
            }
            std::sort(counts.begin(), counts.end());
            return counts;
        };
        QTRY_COMPARE(pictures(), (QList<int>{0, 2}));
    }

    void testDocumentAndNotificationPanesUseTileRows() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        using Zalos::Core::Paint::TileRowItem;
        const QJsonObject reminder{{"id", "rem-row"}, {"creatorId", "u-peer"},
            {"startTime", double(QDateTime::currentMSecsSinceEpoch() + 86400000)}, {"params", QJsonObject{{"title", "Fixture reminder"}}}};
        TestSupport::LoopbackApi api([&reminder](const TestSupport::LoopbackApi::Request& r) {
            return TestSupport::jsonEnvelope(0, r.target.contains(QStringLiteral("listReminder")) ? QJsonArray{reminder} : QJsonArray{});
        });
        ZaloClient client;
        ThemeManager themeMgr;
        const auto restore = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QJsonObject login = api.loginInfo(QStringLiteral("u-me"));
        login.insert(QStringLiteral("send2me_id"), QStringLiteral("u-docs"));
        client.apiClient()->session()->setLoginInfoForTesting(login);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QImage picture(120, 80, QImage::Format_RGB32);
        picture.fill(Qt::red);
        const QString picturePath = dir.filePath(QStringLiteral("fixture.png"));
        QVERIFY(picture.save(picturePath));

        client.openMyCloud();
        const QStringList types{QStringLiteral("file"), QStringLiteral("video"), QStringLiteral("text"), QStringLiteral("bankcard")};
        QVector<MessageItem> items;
        for (int i = 0; i < types.size(); ++i) {
            MessageItem item;
            item.id = QString::number(74000 + i);
            item.cliMsgId = item.id;
            item.senderId = QStringLiteral("u-me");
            item.isMine = true;
            item.ts = QDateTime(QDate(2024, 2, 10 + i), QTime(9, 30)).toMSecsSinceEpoch();
            item.setMessageType(types.at(i));
            if (i == 0) {
                item.text = QStringLiteral("fixture-report.pdf");
                item.setHref(QStringLiteral("https://files.example.invalid/0.pdf"));
                item.setFileSize(48000);
            } else if (i == 1) {
                item.setMediaUrl(QUrl::fromLocalFile(picturePath).toString());
            } else if (i == 3) {
                item.text = QStringLiteral("Fixture bank card");
                item.insertExtra(QStringLiteral("binBank"), 970436);
            } else {
                item.text = QStringLiteral("https://link.example.invalid/page");
            }
            items.append(item);
        }
        client.messageModel()->mergeMessages(QStringLiteral("u-docs"), items);

        QQmlEngine engine;
        prepareEngine(engine);
        QQuickWindow window;
        window.resize(480, 600);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const auto load = [&](const QString& name) {
            QQmlComponent comp(&engine);
            comp.loadFromModule(QStringLiteral("Zalos"), name);
            std::unique_ptr<QObject> object(comp.create());
            if (!object) qWarning("%s", qPrintable(comp.errorString()));
            auto* pane = qobject_cast<QQuickItem*>(object.release());
            if (!pane) return std::unique_ptr<QQuickItem>();
            pane->setParentItem(window.contentItem());
            pane->setSize(QSizeF(480, 600));
            return std::unique_ptr<QQuickItem>(pane);
        };
        const auto rows = [](QQuickItem* pane) {
            QList<TileRowItem*> found;
            const std::function<void(QQuickItem*)> walk = [&](QQuickItem* node) {
                auto* row = qobject_cast<TileRowItem*>(node);
                if (row && row->isVisible()) found.append(row);
                for (QQuickItem* child : node->childItems()) walk(child);
            };
            walk(pane);
            return found;
        };
        const auto spotOf = [](const TileRowItem* row) { return row->mapToScene(QPointF(row->width() / 2, row->height() / 2)).toPoint(); };

        {
            const std::unique_ptr<QQuickItem> pane = load(QStringLiteral("CloudView"));
            QVERIFY(pane != nullptr);
            QTRY_COMPARE(rows(pane.get()).size(), 4);
            TestSupport::waitForUiSettled(&window, 400);
            const auto rowOf = [&](const QString& type) {
                const auto all = rows(pane.get());
                const auto it = std::ranges::find(all, type, &TileRowItem::itemType);
                return it == all.end() ? nullptr : *it;
            };
            const auto file = [&rowOf] { return rowOf(QStringLiteral("file")); };
            const auto video = [&rowOf] { return rowOf(QStringLiteral("video")); };
            const auto link = [&rowOf] { return rowOf(QStringLiteral("link")); };
            const auto bank = [&rowOf] { return rowOf(QStringLiteral("bank")); };
            QTRY_VERIFY(file() && video() && link() && bank());
            QCOMPARE(file()->tileText(), QStringLiteral("PDF"));
            QCOMPARE(file()->fileColor(), QColor(0xE2, 0x57, 0x4C));
            QCOMPARE(file()->headline(), QStringLiteral("fixture-report.pdf"));
            QVERIFY(!file()->detail().isEmpty() && !file()->timeText().isEmpty());
            QVERIFY(link()->detail().isEmpty());
            QCOMPARE(link()->headline(), QStringLiteral("https://link.example.invalid/page"));
            QTRY_VERIFY(video() && video()->pictureShown());
            QTRY_VERIFY(bank() && bank()->pictureShown());
            QVERIFY(!file()->pictureShown() && !link()->pictureShown());

            auto* cloud = client.cloudItems();
            QTest::mouseClick(&window, Qt::LeftButton, Qt::ControlModifier, spotOf(file()));
            QCOMPARE(cloud->selectedCount(), 1);
            QTRY_VERIFY(file() && file()->picked());
            TestSupport::waitForUiSettled(&window, 400);
            QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, spotOf(link()));
            QCOMPARE(cloud->selectedCount(), 2);
            TestSupport::waitForUiSettled(&window, 400);
            QTest::mouseClick(&window, Qt::RightButton, Qt::NoModifier, spotOf(link()));
            QCOMPARE(cloud->menuCount(), 2);
        }

        client.applyGroupInfoForTesting(QJsonObject{{"g-row", QJsonObject{{"name", "Fixture Group"}, {"totalMember", 2},
            {"creatorId", "u-peer"}, {"memVerList", QJsonArray{"u-peer_0", "u-me_0"}}}}});
        client.selectConversation(QStringLiteral("g-row"), QStringLiteral("Fixture Group"), QString());
        QTRY_COMPARE_WITH_TIMEOUT(client.notificationCenter()->count(), 1, 3000);
        const std::unique_ptr<QQuickItem> pane = load(QStringLiteral("NotificationCenterPane"));
        QVERIFY(pane != nullptr);
        QTRY_COMPARE(rows(pane.get()).size(), 1);
        TestSupport::waitForUiSettled(&window, 400);
        const auto notice = [&] { return rows(pane.get()).value(0); };
        QVERIFY(notice() != nullptr);
        QVERIFY(!notice()->tileIcon().isEmpty() && !notice()->overline().isEmpty() && !notice()->headline().isEmpty());
        QVERIFY(!notice()->seen() && !notice()->layoutParts().dot.isEmpty());
        client.notificationCenter()->markAllSeen();
        QTRY_VERIFY(notice() && notice()->seen() && notice()->layoutParts().dot.isEmpty());
        QSignalSpy closed(pane.get(), SIGNAL(closeRequested()));
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, spotOf(notice()));
        QCOMPARE(closed.count(), 1);
    }

    void testConversationContextMenuEntersSelectionAndBulkMenuHasIcons() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        QVector<ConversationItem> items;
        ConversationItem first;
        first.id = QStringLiteral("u-peer-1");
        first.name = QStringLiteral("Fixture One");
        items.append(first);
        ConversationItem second;
        second.id = QStringLiteral("u-peer-2");
        second.name = QStringLiteral("Fixture Two");
        items.append(second);
        client.conversationModel()->setConversations(items);

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);

        QObject* menus = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((menus = window->findChild<QObject*>(QStringLiteral("conversationContextMenus"))) != nullptr, 3000);
        QVERIFY(QMetaObject::invokeMethod(menus, "openConvMenu",
            Q_ARG(QString, QStringLiteral("u-peer-1")), Q_ARG(bool, false), Q_ARG(bool, false), Q_ARG(bool, false),
            Q_ARG(int, 0), Q_ARG(bool, false), Q_ARG(double, 120.0), Q_ARG(double, 120.0)));

        QQuickItem* selectManyRow = nullptr;
        QTRY_VERIFY((selectManyRow = findVisible(window->contentItem(), QStringLiteral("selectManyRow"))) != nullptr);
        QVERIFY(QMetaObject::invokeMethod(selectManyRow, "trigger"));

        QQuickItem* bar = nullptr;
        QTRY_VERIFY((bar = findVisible(window->contentItem(), QStringLiteral("conversationSelectionBar"))) != nullptr);
        QQuickItem* count = findVisible(bar, QStringLiteral("conversationSelectionCount"));
        QQuickItem* cancel = findVisible(bar, QStringLiteral("conversationSelectionCancel"));
        QQuickItem* actions = findVisible(bar, QStringLiteral("conversationSelectionActions"));
        QVERIFY(count != nullptr && cancel != nullptr && actions != nullptr);
        QVERIFY(count->property("text").toString().contains(QStringLiteral("1/5")));
        TestSupport::waitForUiSettled(window, 400);
        const qreal countRight = count->mapToScene(QPointF(count->width(), 0)).x();
        const qreal cancelLeft = cancel->mapToScene(QPointF(0, 0)).x();
        const qreal cancelRight = cancel->mapToScene(QPointF(cancel->width(), 0)).x();
        const qreal actionsLeft = actions->mapToScene(QPointF(0, 0)).x();
        QVERIFY2(cancelLeft >= countRight - 1.0, qPrintable(QStringLiteral("cancel=%1 countRight=%2").arg(cancelLeft).arg(countRight)));
        QVERIFY2(cancelRight <= actionsLeft + 1.0, qPrintable(QStringLiteral("cancelRight=%1 actions=%2").arg(cancelRight).arg(actionsLeft)));

        QVERIFY(QMetaObject::invokeMethod(menus, "openBulkMenu",
            Q_ARG(QStringList, QStringList{QStringLiteral("u-peer-1")}),
            Q_ARG(double, 120.0), Q_ARG(double, 120.0)));
        QTRY_VERIFY(findVisible(window->contentItem(), QStringLiteral("bulkPinRow")) != nullptr);
        for (const char* name : {"bulkPinRow", "bulkReadRow", "bulkMuteParentRow", "bulkDeleteRow", "bulkExitRow"}) {
            QQuickItem* row = findVisible(window->contentItem(), QLatin1String(name));
            QVERIFY2(row != nullptr, name);
            QVERIFY2(!row->property("icon").toString().isEmpty(), name);
        }

        QQuickItem* exitRow = findVisible(window->contentItem(), QStringLiteral("bulkExitRow"));
        QVERIFY(exitRow != nullptr);
        QVERIFY(QMetaObject::invokeMethod(exitRow, "trigger"));
        QTRY_VERIFY(findVisible(window->contentItem(), QStringLiteral("conversationSelectionBar")) == nullptr);
    }
};

int runChatSidebarTests(int argc, char** argv) { return runSuite<TestSystemChatSidebar>(argc, argv); }

#include "test_system_chat_sidebar.moc"
