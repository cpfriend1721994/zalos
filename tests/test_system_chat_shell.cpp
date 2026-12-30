#include "test_system_chat_support.h"
#include "core/platform/system_tray.h"
#include "core/views/file_state_views.h"
#include "core/network/app_preferences.h"
#include "core/platform/avatar_image_provider.h"
#include "core/call/call_bridge.h"
#include "core/views/label_views.h"
#include "core/platform/file_picker.h"
#include "core/network/file_transfers.h"
#include "core/network/conversation_actions.h"
#include "core/network/server_settings.h"
#include "core/platform/icon_image_provider.h"
#include "core/network/label_manager.h"
#include "core/network/message_removal.h"
#include "core/platform/swipe_back.h"
#include "core/platform/theme_manager.h"
#include "core/platform/ui_state.h"
#include "core/network/update_controller.h"
#include "core/network/user_profile.h"
#include "core/platform/window_frame.h"
#include "core/network/zalo_api_client.h"
#include "paint/avatar_item.h"
#include "core/network/message_copy_format.h"

class TestSystemChatShell : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testMessageCopyLineFormat() {
        using Zalos::Core::Network::messageCopyLine;
        const qint64 morning = QDateTime(QDate(2026, 12, 23), QTime(9, 5)).toMSecsSinceEpoch();
        const QString peer = QStringLiteral("Fixture Peer");
        const QString hello = QStringLiteral("hello");
        QCOMPARE(messageCopyLine(morning, peer, hello), QStringLiteral("[23/12/2026 09:05] Fixture Peer: hello"));
        QCOMPARE(messageCopyLine(morning, QString(), hello), QStringLiteral("[23/12/2026 09:05] hello"));
        QCOMPARE(messageCopyLine(morning / 1000, peer, hello), QStringLiteral("[23/12/2026 09:05] Fixture Peer: hello"));
        QCOMPARE(messageCopyLine(0, peer, hello), QStringLiteral("Fixture Peer: hello"));
        QCOMPARE(messageCopyLine(0, QStringLiteral("  "), hello), hello);
        QCOMPARE(messageCopyLine(-5, QString(), hello), hello);
    }

    void testTrayExplainsPausedConnection() {
        SystemTrayController tray;
        tray.setLanguage(QStringLiteral("vi"));
        const QString idle = tray.toolTip();
        const QImage liveBadge = tray.badgeImage();
        tray.setPaused(true);
        QVERIFY(tray.toolTip().contains(QStringLiteral("Tạm dừng")));
        QVERIFY(!tray.toolTip().contains(QStringLiteral("tự kết nối lại")));
        QVERIFY(tray.badgeImage() != liveBadge);
        tray.setLanguage(QStringLiteral("en"));
        QVERIFY(tray.toolTip().contains(QStringLiteral("Paused")));
        QVERIFY(!tray.toolTip().contains(QStringLiteral("automatically")));
        tray.setLanguage(QStringLiteral("vi"));
        tray.setPaused(false);
        QCOMPARE(tray.toolTip(), idle);
        QCOMPARE(tray.badgeImage(), liveBadge);

        tray.setOfflineDelayForTesting(100);
        tray.setOffline(true);
        QVERIFY(!tray.offline());
        QCOMPARE(tray.toolTip(), idle);
        QTRY_VERIFY(tray.offline());
        QVERIFY(tray.toolTip().contains(QStringLiteral("tự kết nối lại")));
        tray.setPaused(true);
        QVERIFY(!tray.toolTip().contains(QStringLiteral("tự kết nối lại")));
        QVERIFY(tray.toolTip().contains(QStringLiteral("Tạm dừng")));
    }

    void testFilePickerHelpersWithoutQtQuickDialogs() {
        using Zalos::Core::Platform::FilePicker;
        const auto filters = FilePicker::parseNameFilters({QStringLiteral("Hình ảnh (*.jpg *.png *.jpg)"),
                                                           QStringLiteral("Tất cả các tệp (*.*)"),
                                                           QStringLiteral("Plain")});
        QCOMPARE(filters.size(), 3);
        QCOMPARE(filters.at(0).patterns, QStringList({QStringLiteral("*.jpg"), QStringLiteral("*.png")}));
        QCOMPARE(filters.at(1).patterns, QStringList({QStringLiteral("*")}));
        QCOMPARE(filters.at(2).patterns, QStringList({QStringLiteral("Plain")}));

        const QList<QUrl> urls = FilePicker::urlsFromLines("/tmp/fixture a.png\n\n/tmp/fixture-b.jpg\n");
        QCOMPARE(urls.size(), 2);
        QCOMPARE(urls.at(0), QUrl::fromLocalFile(QStringLiteral("/tmp/fixture a.png")));

        const QStringList zenity = FilePicker::zenityArguments(FilePicker::OpenFiles, QStringLiteral("Fixture"),
                                                               filters.mid(0, 1), QString());
        QVERIFY(zenity.contains(QStringLiteral("--multiple")));
        QVERIFY(zenity.contains(QStringLiteral("--file-filter=Hình ảnh (*.jpg *.png *.jpg) | *.jpg *.png")));
        const QStringList save = FilePicker::zenityArguments(FilePicker::SaveFile, QString(), {}, QStringLiteral("/tmp/x.jpg"));
        const QStringList folderZenity = FilePicker::zenityArguments(FilePicker::SelectFolder, QString(), {}, QString());
        QVERIFY(folderZenity.contains(QStringLiteral("--directory")));
        const QStringList folderKde = FilePicker::kdialogArguments(FilePicker::SelectFolder, QString(), {}, QStringLiteral("/tmp"));
        QCOMPARE(folderKde, QStringList({QStringLiteral("--getexistingdirectory"), QStringLiteral("/tmp")}));
        QVERIFY(save.contains(QStringLiteral("--save")));
        QVERIFY(save.contains(QStringLiteral("--filename=/tmp/x.jpg")));
        const QStringList kde = FilePicker::kdialogArguments(FilePicker::SaveFile, QString(), filters.mid(0, 1),
                                                             QStringLiteral("/tmp/x.jpg"));
        QCOMPARE(kde.first(), QStringLiteral("--getsavefilename"));
        QCOMPARE(kde.at(1), QStringLiteral("/tmp/x.jpg"));
        QCOMPARE(kde.last(), QStringLiteral("*.jpg *.png|Hình ảnh (*.jpg *.png *.jpg)"));

        FilePicker picker;
        QCOMPARE(picker.fileMode(), FilePicker::OpenFile);
        QVERIFY(picker.selectedFile().isEmpty());
        QVERIFY(!picker.busy());
    }

    void testAuthenticUserAccountSessionAndResponsiveLayout() {
        ZaloClient client;
        client.settings()->setComposerToolsOnTop(true);

        client.logout();
        QCOMPARE(client.isLoggedIn(), false);
        QCOMPARE(client.currentUserName(), QString(""));
        QCOMPARE(client.conversationModel()->rowCount(), 0);
        QCOMPARE(client.messageModel()->rowCount(), 0);

        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        auto makeConv = [&](const QString& id, const QString& name, bool pinned, qint64 ts, bool group, int members) {
            ConversationItem item;
            item.id = id;
            item.name = name;
            item.isPinned = pinned;
            item.lastTs = ts;
            item.isGroup = group;
            item.memberCount = members;
            item.lastMessage = "test";
            return item;
        };
        auto* convModel = client.conversationModel();
        convModel->setCategoryFilter("");
        convModel->upsertConversation(makeConv("u-old", "Fixture Old", false, now - 3600000, false, 0));
        convModel->upsertConversation(makeConv("u-new", "Fixture New", false, now - 60000, false, 0));
        convModel->upsertConversation(makeConv("g-pin", "Fixture Group", true, now - 86400000, true, 12));
        QCOMPARE(convModel->rowCount(), 3);
        QCOMPARE(convModel->data(convModel->index(0), ConversationModel::IdRole).toString(), QString("g-pin"));
        QCOMPARE(convModel->data(convModel->index(1), ConversationModel::IdRole).toString(), QString("u-new"));
        QCOMPARE(convModel->data(convModel->index(2), ConversationModel::IdRole).toString(), QString("u-old"));

        convModel->recordMessage("u-old", "hi", "", now, true);
        QCOMPARE(convModel->data(convModel->index(1), ConversationModel::IdRole).toString(), QString("u-old"));
        QCOMPARE(convModel->totalUnreadCount(), 1);
        convModel->setCategoryFilter("unread");
        QCOMPARE(convModel->rowCount(), 1);
        convModel->setCategoryFilter("");

        MessageItem m1; m1.id = "2"; m1.ts = now; m1.text = "second";
        MessageItem m2; m2.id = "1"; m2.ts = now - 1000; m2.text = "first";
        client.selectConversation("u-new", "Fixture New", "");
        client.messageModel()->mergeMessages("u-new", {m1, m2, m1});
        QCOMPARE(client.messageModel()->rowCount(), 2);
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(0), MessageModel::TextRole).toString(), QString("first"));

        auto* msgModel = client.messageModel();
        msgModel->setReaction("u-new", "1", QString::fromUtf8("❤️👍 2"));
        QCOMPARE(msgModel->data(msgModel->index(0), MessageModel::ReactionRole).toString(), QString::fromUtf8("❤️👍 2"));
        MessageItem mine; mine.id = "3"; mine.ts = now + 1000; mine.text = "mine"; mine.isMine = true; mine.status = "sent";
        msgModel->mergeMessages("u-new", {mine});
        msgModel->markSeenUpTo("u-new", "3");
        QCOMPARE(msgModel->data(msgModel->index(2), MessageModel::StatusRole).toString(), QString("seen"));
        msgModel->markRecalled("u-new", "2", "recalled");
        QCOMPARE(msgModel->data(msgModel->index(1), MessageModel::IsRecalledRole).toBool(), true);
        QCOMPARE(msgModel->data(msgModel->index(1), MessageModel::TextRole).toString(), QString("recalled"));

        convModel->setTyping("u-old", true);
        convModel->setTag("g-pin", "Fixture Tag", "#2563EB");
        convModel->setOnlineIds({"u-new"});
        QSignalSpy onlineSpy(convModel, &QAbstractItemModel::dataChanged);
        convModel->setOnline("u-new", true);
        QCOMPARE(onlineSpy.count(), 0);
        convModel->setOnline("u-new", false);
        QCOMPARE(onlineSpy.count(), 1);
        QCOMPARE(convModel->conversation("u-new").isOnline, false);
        convModel->setOnline("u-new", true);
        QCOMPARE(convModel->conversation("u-new").isOnline, true);
        QCOMPARE(convModel->data(convModel->index(0), ConversationModel::TagRole).toString(), QString("Fixture Tag"));

        ContactItem invite; invite.id = "inv-1"; invite.name = "Fixture Request"; invite.category = "invites";
        invite.subtitle = "hello";
        ContactItem friendItem; friendItem.id = "f-1"; friendItem.name = "Fixture Friend";
        client.contactModel()->setContacts({invite, friendItem});
        QCOMPARE(client.contactModel()->inviteCount(), 1);
        QCOMPARE(client.contactModel()->friendCount(), 1);

        client.setLoggedInForTesting(true);
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        QQmlApplicationEngine engine;
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        engine.rootContext()->setContextProperty("zaloClient", &client);
        engine.rootContext()->setContextProperty("themeManager", &themeMgr);
        engine.rootContext()->setContextProperty("trayController", &trayCtrl);
        loadMainWindow(engine);
        auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);

        std::function<int(QQuickItem*)> countItems = [&](QQuickItem* item) {
            int n = 1;
            for (QQuickItem* c : item->childItems()) n += countItems(c);
            return n;
        };
        auto itemCount = [&]() { return countItems(window->contentItem()); };
        {
            QQmlComponent probe(&engine);
            probe.setData("import QtQuick\nimport Zalos\nQtObject { property var c: ZaloClient }", QUrl());
            std::unique_ptr<QObject> o(probe.create());
            QVERIFY2(o, qPrintable(probe.errorString()));
            QCOMPARE(o->property("c").value<QObject*>(), static_cast<QObject*>(&client));
        }
        const int closedItems = itemCount();
        client.ui()->setShowSettingsModal(true);
        QTest::qWait(100);
        const int openItems = itemCount();
        client.ui()->setShowSettingsModal(false);
        QTest::qWait(100);
        QVERIFY2(openItems > closedItems + 50, "settings must be created on open");
        QVERIFY2(itemCount() < openItems, "settings must be destroyed on close");
        window->resize(1040, 760);
        const QHash<QString, QStringList> pageTitles{
            {QStringLiteral("general"), {QStringLiteral("Cài đặt chung"), QStringLiteral("General")}},
            {QStringLiteral("conversations"), {QStringLiteral("Hội thoại"), QStringLiteral("Conversations")}},
            {QStringLiteral("about"), {QStringLiteral("Về ứng dụng"), QStringLiteral("About")}}};
        for (const QString& tab : {QStringLiteral("general"), QStringLiteral("conversations"), QStringLiteral("data"),
                                   QStringLiteral("about"), QStringLiteral("chat")}) {
            client.openSettings(tab);
            TestSupport::waitForUiSettled(window, 400);
            if (pageTitles.contains(tab)) {
                auto* title = window->findChild<QQuickItem*>(QStringLiteral("settingsPageTitle"));
                QVERIFY2(title != nullptr && title->isVisible(), qPrintable(tab));
                QVERIFY2(pageTitles.value(tab).contains(title->property("text").toString()), qPrintable(tab));
            }
            window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_%1.png").arg(tab));
            client.ui()->setShowSettingsModal(false);
            QTest::qWait(100);
        }

        QCOMPARE(client.ui()->showConversationInfo(), false);
        QCOMPARE(window->findChild<QQuickItem*>("conversationInfoPanel"), nullptr);
        client.ui()->setShowConversationInfo(true);
        QTest::qWait(100);
        QVERIFY(window->findChild<QQuickItem*>("conversationInfoPanel") != nullptr);
        client.ui()->setShowConversationInfo(false);
        QTest::qWait(100);
        QCOMPARE(window->findChild<QQuickItem*>("conversationInfoPanel"), nullptr);

        QVERIFY(window->minimumWidth() <= 360);
        QVERIFY(window->minimumHeight() <= 420);
        const QList<QSize> sizes{{1920, 1080}, {960, 1080}, {1280, 720}, {640, 480}, {480, 1040}, {480, 540},
                                 {360, 720}, {360, 420}};
        auto visibleItem = [&](const char* name) {
            auto* item = window->findChild<QQuickItem*>(QString::fromLatin1(name));
            return item && item->isVisible();
        };
        auto rightEdge = [&](const char* name) {
            auto* item = window->findChild<QQuickItem*>(QString::fromLatin1(name));
            return item ? item->mapToScene(QPointF(item->width(), 0)).x() : -1.0;
        };
        for (const QSize& size : sizes) {
            window->resize(size);
            TestSupport::waitForUiSettled(window, 250);
            QCOMPARE(window->size(), size);
            auto* list = window->findChild<QQuickItem*>("messageList");
            auto* composer = window->findChild<QQuickItem*>("composerBox");
            QVERIFY(list != nullptr && composer != nullptr);
            const bool compact = size.width() < 720;
            const QString where = QStringLiteral("%1x%2 list %3 composer %4")
                                      .arg(size.width()).arg(size.height()).arg(list->width()).arg(composer->height());
            QVERIFY2(visibleItem("navigationRail") == !compact, qPrintable(where));
            if (compact) QVERIFY2(visibleItem("headerMoreButton"), qPrintable(where));
            auto* chatArea = window->findChild<QQuickItem*>(QStringLiteral("chatArea"));
            QVERIFY(chatArea != nullptr);
            const bool composerOverflow = chatArea->property("composerOverflow").toBool();
            QVERIFY2(visibleItem("composerMoreButton") == composerOverflow, qPrintable(where));
            if (size.width() < 480) QVERIFY2(composerOverflow, qPrintable(where));
            if (size.width() >= 1280) QVERIFY2(!composerOverflow, qPrintable(where));
            QVERIFY2(visibleItem("headerMoreButton") == chatArea->property("headerOverflow").toBool(), qPrintable(where));
            if (compact) {
                QVERIFY2(list->width() >= size.width() - 1, qPrintable(where));
                QVERIFY2(rightEdge("headerMoreButton") <= size.width(), qPrintable(where));
            }
            if (size.width() < 480) QVERIFY2(rightEdge("composerMoreButton") <= size.width(), qPrintable(where));
            if (size.height() < 600) QVERIFY2(composer->height() < 130, qPrintable(where));
            window->grabWindow().save(QString(ZALOS_BUILD_DIR "/test_chat_%1x%2.png").arg(size.width()).arg(size.height()));
        }

        const int rowsBeforeList = client.messageModel()->rowCount();
        client.openWelcomeScreen();
        for (const QSize& size : {QSize(480, 1040), QSize(480, 540)}) {
            window->resize(size);
            TestSupport::waitForUiSettled(window, 250);
            QVERIFY(visibleItem("navigationRail"));
            window->grabWindow().save(QString(ZALOS_BUILD_DIR "/test_chat_list_%1x%2.png").arg(size.width()).arg(size.height()));
        }
        client.selectConversation("u-new", "Fixture New", "");
        QTest::qWait(100);
        QCOMPARE(client.messageModel()->rowCount(), rowsBeforeList);

        window->resize(480, 540);
        TestSupport::waitForUiSettled(window, 250);
        client.ui()->setShowConversationInfo(true);
        QTest::qWait(100);
        QTest::mouseClick(window, Qt::BackButton, {}, QPoint(240, 300));
        QTest::qWait(100);
        QVERIFY(!client.ui()->showConversationInfo());
        QCOMPARE(client.currentConversationId(), QString("u-new"));
        QTest::mouseClick(window, Qt::BackButton, {}, QPoint(240, 300));
        QTest::qWait(100);
        QVERIFY(client.currentConversationId().isEmpty());
        client.selectConversation("u-new", "Fixture New", "");
        QTest::qWait(100);
        QCOMPARE(client.messageModel()->rowCount(), rowsBeforeList);
        window->resize(1280, 720);
        QTest::qWait(100);

        convModel->recordMessage("u-old", "fixture unread", "", now + 2000, true);
        QVERIFY(convModel->conversation("u-old").unreadCount > 0);
        client.conversationActions()->markConversationRead("u-old");
        QCOMPARE(convModel->conversation("u-old").unreadCount, 0);
        convModel->recordMessage("g-pin", "fixture mention", "", now + 3000, true, true);
        QVERIFY(convModel->conversation("g-pin").hasUnreadMention);
        QVERIFY(client.conversationActions()->markAllConversationsRead() >= 1);
        QCOMPARE(convModel->totalUnreadCount(), 0);

        const auto stamp = [](qint64 ms) {
            return QStringLiteral("[%1]").arg(QDateTime::fromMSecsSinceEpoch(ms).toString(QStringLiteral("dd/MM/yyyy HH:mm")));
        };
        QCOMPARE(client.copyMessages({"1", "3"}),
                 stamp(now - 1000) + QStringLiteral(" first\n") + stamp(now + 1000) + QStringLiteral(" mine"));
        QVERIFY(!client.canModerateCurrent());
        client.openForwardModalMulti({"3", "1"});
        QCOMPARE(client.ui()->forwardMode(), QString("messages"));
        QVERIFY(client.ui()->showForwardModal());
        client.ui()->closeForwardModal();
        {
            MessageItem call; call.id = "9960"; call.ts = now + 4000; call.messageType = "call"; call.text = "Fixture call";
            MessageItem sticker; sticker.id = "9961"; sticker.ts = now + 5000; sticker.messageType = "sticker";
            sticker.mediaUrl = "https://example.invalid/s.png";
            client.messageModel()->mergeMessages("u-new", {call, sticker});
            QSignalSpy notices(&client, &ZaloClient::notice);
            QCOMPARE(client.copyMessages({"1", "9960"}), stamp(now - 1000) + QStringLiteral(" first"));
            client.openForwardModal("9960", "Fixture call");
            QVERIFY(!client.ui()->showForwardModal());
            client.openForwardModal("9961", QString());
            QVERIFY(!client.ui()->showForwardModal());
            client.openForwardModalMulti({"9960", "9961"});
            QVERIFY(!client.ui()->showForwardModal());
            client.openForwardModalMulti({"9960", "1"});
            QVERIFY(client.ui()->showForwardModal());
            QCOMPARE(client.ui()->forwardSourceMsgId(), QString("1"));
            client.ui()->closeForwardModal();
            QCOMPARE(notices.count(), 4);
        }
        {
            MessageItem a; a.id = "9970"; a.ts = now - 600000; a.messageType = "image"; a.mediaUrl = "https://example.invalid/1.jpg";
            a.senderId = "u-album"; a.extra.insert("groupLayoutId", "L1");
            MessageItem b = a; b.id = "9971"; b.ts = now; b.mediaUrl = "https://example.invalid/2.jpg";
            MessageItem c = a; c.id = "9972"; c.ts = now + 1000; c.mediaUrl = "https://example.invalid/3.jpg"; c.extra.insert("groupLayoutId", "L2");
            MessageModel albums;
            albums.loadConversation("album-fixture");
            albums.mergeMessages("album-fixture", {a, b, c});
            QCOMPARE(albums.rowCount(), 3);
            QVERIFY(albums.data(albums.index(1), MessageModel::InMediaRunRole).toBool());
            QVERIFY(!albums.data(albums.index(2), MessageModel::InMediaRunRole).toBool());
        }

        client.setScrollAnchor("u-old", "fixture-anchor");
        QCOMPARE(client.scrollAnchor("u-old"), QString("fixture-anchor"));
        client.setScrollAnchor("u-old", "");
        QVERIFY(client.scrollAnchor("u-old").isEmpty());
        QTemporaryDir downloadsDir;
        client.files()->setDirectory(QUrl::fromLocalFile(downloadsDir.path()).toString());
        QCOMPARE(client.files()->directory(), downloadsDir.path());
        client.files()->setDirectory(QString());
        QVERIFY(client.files()->directory().endsWith(QStringLiteral("Zalos")));
        QVERIFY(!UpdateController::updateCheckDue(100000, 0, 0, true));
        QVERIFY(UpdateController::updateCheckDue(100000, 0, 1, true));
        QVERIFY(!UpdateController::updateCheckDue(100000, 0, 1, false));
        QVERIFY(UpdateController::updateCheckDue(100000, 0, 24, false));
        QVERIFY(!UpdateController::updateCheckDue(100000, 100000 - 3600, 24, true));
        QVERIFY(UpdateController::updateCheckDue(100000 + 86400, 100000, 24, false));
        QVERIFY(!UpdateController::updateCheckDue(100000 + 86400, 100000, 168, false));
        QVERIFY(!UpdateController::updateBannerDue(false, false, false, QStringLiteral("v9.9.9"), QString(), 0, 1000));
        QVERIFY(UpdateController::updateBannerDue(true, false, false, QStringLiteral("v9.9.9"), QString(), 0, 1000));
        QVERIFY(!UpdateController::updateBannerDue(true, false, false, QStringLiteral("v9.9.9"), QStringLiteral("v9.9.9"), 1000, 1000 + 3600));
        QVERIFY(UpdateController::updateBannerDue(true, false, false, QStringLiteral("v9.9.9"), QStringLiteral("v9.9.9"), 1000, 1000 + 3 * 86400));
        QVERIFY(UpdateController::updateBannerDue(true, false, false, QStringLiteral("v9.9.10"), QStringLiteral("v9.9.9"), 1000, 1000 + 3600));
        QVERIFY(UpdateController::updateBannerDue(false, true, false, QString(), QString(), 0, 1000));
        QVERIFY(!UpdateController::updateBannerDue(true, true, true, QStringLiteral("v9.9.9"), QString(), 0, 1000));
        QCOMPARE(UpdateController::whatsNewFor(QString(), QStringLiteral("1.3.4")), QString());
        QCOMPARE(UpdateController::whatsNewFor(QStringLiteral("1.3.3"), QStringLiteral("1.3.4")), QStringLiteral("1.3.4"));
        QCOMPARE(UpdateController::whatsNewFor(QStringLiteral("1.3.4"), QStringLiteral("1.3.4")), QString());
        QCOMPARE(UpdateController::whatsNewFor(QStringLiteral("1.4.0"), QStringLiteral("1.3.4")), QString());
        QCOMPARE(UpdateController::releaseNotesText(QStringLiteral("## Fixed\r\n\r\n\r\n- **Fixture** item with [link](https://example.invalid)\n* `code` <b>tag</b>\n---\n")),
                 QStringLiteral("Fixed\n\n• Fixture item with link\n• code tag"));
        QVERIFY(UpdateController::releaseNotesText(QString(5000, QLatin1Char('a'))).size() <= 4001);
        QCOMPARE(WindowFrame::platformFor({}, true, true), QByteArray("wayland;xcb"));
        QCOMPARE(WindowFrame::platformFor({}, false, true), QByteArray("xcb"));
        QVERIFY(WindowFrame::platformFor({}, false, false).isEmpty());
        QCOMPARE(WindowFrame::platformFor(QByteArray("wayland"), true, true), QByteArray("wayland"));
        const bool previousFrame = client.settings()->customWindowFrame();
        client.settings()->setCustomWindowFrame(!previousFrame);
        QVERIFY(client.settings()->windowFrameRestartRequired());
        QCOMPARE(WindowFrame::customFrameEnabled(), !previousFrame);
        client.settings()->setCustomWindowFrame(previousFrame);
        QVERIFY(!client.settings()->windowFrameRestartRequired());
        UpdateController* updates = client.updates();
        const int previousHours = updates->updateCheckHours();
        updates->setUpdateCheckHours(5);
        QCOMPARE(updates->updateCheckHours(), previousHours);
        updates->setUpdateCheckHours(0);
        QCOMPARE(updates->updateCheckHours(), 0);
        updates->setUpdateCheckHours(previousHours);
        auto* noFile = client.files()->stateOf(QStringLiteral("https://example.invalid/none.bin"));
        QVERIFY(!noFile->downloading());
        QVERIFY(noFile->path().isEmpty());
        QVERIFY(!noFile->hasLocalPath());
        QCOMPARE(noFile->size(), qint64(0));
        QCOMPARE(client.files()->stateOf(QStringLiteral("https://example.invalid/none.bin")), noFile);
        const QPointer<Zalos::Core::Views::FileStateView> idle = noFile;
        const QPointer<Zalos::Core::Views::FileStateView> shown =
            client.files()->stateOf(QStringLiteral("https://example.invalid/shown.bin"));
        connect(shown, &Zalos::Core::Views::FileStateView::changed, &client, []() {});
        for (int i = 0; i < 2 * FileTransfers::kMaxIdleStates; ++i)
            client.files()->stateOf(QStringLiteral("https://example.invalid/file-%1.bin").arg(i));
        QTRY_VERIFY(idle.isNull());
        QCOMPARE(client.files()->stateOf(QStringLiteral("https://example.invalid/shown.bin")), shown.data());

        client.removal()->deleteConversationWithUndo("u-old");
        QVERIFY(!convModel->contains("u-old"));
        QCOMPARE(client.removal()->pendingDeleteConversation(), QString("u-old"));
        QTest::qWait(50);
        QVERIFY(visibleItem("undoDeleteBar"));
        client.removal()->undoDeleteConversation();
        QVERIFY(convModel->contains("u-old"));
        QVERIFY(client.removal()->pendingDeleteConversation().isEmpty());

        {
            const QStringList picked{"u-old", "u-new", "g-pin", "u-old", "missing", ""};
            QCOMPARE(client.conversationActions()->selectableConversationIds(picked), (QStringList{"u-old", "u-new", "g-pin"}));
            auto* bulk = client.conversationActions()->bulkStateOf(picked);
            QCOMPARE(bulk->count(), 3);
            QVERIFY(!bulk->allPinned());
            QVERIFY(client.conversationActions()->bulkStateOf({"g-pin"})->allPinned());
            QCOMPARE(client.conversationActions()->bulkStateOf({"missing"})->count(), 0);
            QVERIFY(!client.conversationActions()->bulkStateOf({"missing"})->allPinned());
            convModel->setUnreadCount("u-new", 2);
            QVERIFY(client.conversationActions()->bulkStateOf({"u-new", "g-pin"})->anyUnread());
            convModel->clearUnread("u-new");
            QVERIFY(!client.conversationActions()->bulkStateOf({"u-new", "g-pin"})->anyUnread());

            client.setHiddenThreadsForTesting({"u-new"});
            QCOMPARE(client.conversationActions()->selectableConversationIds(picked), (QStringList{"u-old", "g-pin"}));
            client.setHiddenThreadsForTesting({});

            QSignalSpy bulkNotices(&client, &ZaloClient::notice);
            client.conversationActions()->pinConversations({"u-old", "u-new"}, true);
            QCOMPARE(bulkNotices.count(), 1);
            QVERIFY(!convModel->conversation("u-old").isPinned);
            client.conversationActions()->pinConversations({"g-pin"}, true);
            client.conversationActions()->muteConversationsFor({"u-old"}, 0);
            QCOMPARE(bulkNotices.count(), 1);
            client.conversationActions()->deleteConversationsWithUndo({"u-old", "u-new"});
            QCOMPARE(bulkNotices.count(), 2);
            QVERIFY(convModel->contains("u-old"));
            QVERIFY(convModel->contains("u-new"));

            convModel->upsertConversation(makeConv("u-bulk-a", "Fixture Bulk A", false, now - 7200000, false, 0));
            convModel->upsertConversation(makeConv("u-bulk-b", "Fixture Bulk B", false, now - 7300000, false, 0));
            const QString openBefore = client.currentConversationId();
            client.removal()->stageConversationDeletes({"u-bulk-a", "u-bulk-b", "missing"});
            QVERIFY(!convModel->contains("u-bulk-a"));
            QVERIFY(!convModel->contains("u-bulk-b"));
            QCOMPARE(client.removal()->pendingDeleteCount(), 2);
            QCOMPARE(client.currentConversationId(), openBefore);
            QTest::qWait(50);
            QVERIFY(visibleItem("undoDeleteBar"));
            client.removal()->undoDeleteConversation();
            QVERIFY(convModel->contains("u-bulk-a"));
            QVERIFY(convModel->contains("u-bulk-b"));
            QCOMPARE(client.removal()->pendingDeleteCount(), 0);
            QVERIFY(client.removal()->pendingDeleteConversation().isEmpty());
            convModel->removeConversation("u-bulk-a");
            convModel->removeConversation("u-bulk-b");
        }

        {
            auto findItem = [&](const char* name) { return window->findChild<QQuickItem*>(QString::fromLatin1(name)); };
            const QSize sizeBefore = window->size();
            window->resize(QSize(1280, 720));
            TestSupport::waitForUiSettled(window, 250);
            QVERIFY(!visibleItem("backgroundTaskBanner"));
            client.setMobileSyncStateForTesting(1, QString(), 0);
            QTest::qWait(50);
            QVERIFY(visibleItem("backgroundTaskBanner"));
            QVERIFY(!visibleItem("backgroundTaskProgress"));
            client.setMobileSyncStateForTesting(3, QString(), 40);
            QTest::qWait(50);
            QVERIFY(visibleItem("backgroundTaskProgress"));
            QCOMPARE(findItem("backgroundTaskPercent")->property("text").toString(), QString("40%"));
            client.setMobileSyncStateForTesting(4, QString(), 100);
            QTest::qWait(50);
            QVERIFY(!visibleItem("backgroundTaskBanner"));
            client.setMobileSyncStateForTesting(0, QString(), 0);
            window->resize(sizeBefore);
            TestSupport::waitForUiSettled(window, 250);
        }

        {
            Zalos::Core::Platform::SwipeBack swipe;
            QObject target;
            target.installEventFilter(&swipe);
            QSignalSpy swiped(&swipe, &Zalos::Core::Platform::SwipeBack::swipeBack);
            QPointingDevice pad(QStringLiteral("fixture touchpad"), 4242, QInputDevice::DeviceType::TouchPad,
                                QPointingDevice::PointerType::Finger,
                                QInputDevice::Capability::Position | QInputDevice::Capability::Scroll, 2, 0);
            auto send = [&](QPoint pixels, Qt::ScrollPhase phase, quint64 timestamp = 0) {
                QWheelEvent ev(QPointF(10, 10), QPointF(10, 10), pixels, pixels, Qt::NoButton, Qt::NoModifier, phase, false,
                               Qt::MouseEventSynthesizedBySystem, &pad);
                ev.setTimestamp(timestamp);
                QCoreApplication::sendEvent(&target, &ev);
            };
            send(QPoint(-10, 0), Qt::ScrollBegin);
            send(QPoint(-120, 2), Qt::ScrollUpdate);
            send(QPoint(-120, 1), Qt::ScrollUpdate);
            send(QPoint(-60, 0), Qt::ScrollUpdate);
            send(QPoint(0, 0), Qt::ScrollEnd);
            QCOMPARE(swiped.count(), 1);
            send(QPoint(0, -10), Qt::ScrollBegin);
            send(QPoint(-120, 200), Qt::ScrollUpdate);
            send(QPoint(-120, 200), Qt::ScrollUpdate);
            send(QPoint(0, 0), Qt::ScrollEnd);
            QCOMPARE(swiped.count(), 1);
            send(QPoint(0, 0), Qt::ScrollBegin, 100);
            for (quint64 t = 101; t <= 103; ++t) {
                send(QPoint(-60, 0), Qt::ScrollUpdate, t);
                send(QPoint(-100, 0), Qt::ScrollUpdate, t);
            }
            send(QPoint(0, 0), Qt::ScrollEnd, 104);
            QCOMPARE(swiped.count(), 1);
            send(QPoint(0, 0), Qt::ScrollBegin, 200);
            send(QPoint(-150, 0), Qt::ScrollUpdate, 201);
            send(QPoint(-150, 0), Qt::ScrollUpdate, 202);
            send(QPoint(0, 0), Qt::ScrollEnd, 203);
            QCOMPARE(swiped.count(), 2);
        }

        using Zalos::Core::Platform::SystemTrayController;
        QVERIFY(SystemTrayController::launcherDesktopFiles().contains(QStringLiteral("zalos.desktop")));
        QImage colour(4, 4, QImage::Format_ARGB32);
        colour.fill(QColor(0, 104, 255, 255));
        const QImage dim = SystemTrayController::dimmedImage(colour);
        QCOMPARE(qRed(dim.pixel(1, 1)), qBlue(dim.pixel(1, 1)));
        QVERIFY(qAlpha(dim.pixel(1, 1)) < 255);
        trayCtrl.setOffline(true);
        QVERIFY(!trayCtrl.offline());
        trayCtrl.setOffline(false);
        QVERIFY(!trayCtrl.offline());

        client.ui()->setShowConversationInfo(true);
        for (const QSize& size : sizes) {
            window->resize(size);
            TestSupport::waitForUiSettled(window, 250);
            auto* panel = window->findChild<QQuickItem*>("conversationInfoPanel");
            auto* list = window->findChild<QQuickItem*>("messageList");
            QVERIFY(panel != nullptr && list != nullptr);
            const QString where = QStringLiteral("%1x%2 panel %3 list %4 visible %5")
                                      .arg(size.width()).arg(size.height()).arg(panel->width()).arg(list->width())
                                      .arg(list->isVisible());
            if (size.width() < 720) {
                QVERIFY2(qAbs(panel->width() - size.width()) < 1.0, qPrintable(where));
                QVERIFY2(visibleItem("infoBackButton"), qPrintable(where));
            } else {
                QVERIFY2(panel->width() <= 320.5, qPrintable(where));
                QVERIFY2(list->isVisible() && list->width() > 200, qPrintable(where));
            }
            window->grabWindow().save(QString(ZALOS_BUILD_DIR "/test_chat_info_%1x%2.png").arg(size.width()).arg(size.height()));
        }
        client.ui()->setShowConversationInfo(false);

        window->resize(1280, 720);
        client.setCurrentNavigationTab("contacts");
        TestSupport::waitForUiSettled(window, 200);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_contacts_tab.png");
        client.contactModel()->setCategoryFilter("invites");
        TestSupport::waitForUiSettled(window, 200);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_contacts_invites.png");
        client.contactModel()->setCategoryFilter("friends");

        client.setCurrentNavigationTab("messages");
        QObject* rail = window->findChild<QObject*>("navigationRail");
        QVERIFY(rail != nullptr);
        auto* railAvatar = window->findChild<QQuickItem*>("railAvatar");
        QVERIFY(railAvatar != nullptr);
        client.serverSettings()->applyServerSettings(QJsonObject{{"setting", QJsonObject{{"show_online_status", 0}}}});
        QVERIFY(!railAvatar->property("isOnline").toBool());
        auto* railPicture = qobject_cast<Zalos::Core::Paint::AvatarItem*>(railAvatar);
        QVERIFY(railPicture != nullptr && railPicture->statusDotShown());
        QVERIFY(QMetaObject::invokeMethod(rail, "accountMenuPopup"));
        auto accountMenu = window->findChild<QObject*>("accountMenu");
        QVERIFY(accountMenu != nullptr);
        QVERIFY(window->findChild<QObject*>("accountMenuHeader") == nullptr);
        QVERIFY(window->findChild<QObject*>("accountMenuVersion") == nullptr);
        auto* menuAvatar = window->findChild<QObject*>("accountMenuAvatar");
        QVERIFY(menuAvatar != nullptr);
        QCOMPARE(menuAvatar->property("name").toString(), client.currentUserName());
        QCOMPARE(menuAvatar->property("avatarUrl").toString(), client.currentUserAvatar());
        QVERIFY(window->findChild<QObject*>("accountMenuDivider") != nullptr);
        auto* profileRow = window->findChild<QObject*>("accountMenuProfile");
        QVERIFY(profileRow != nullptr);
        const QString nameBefore = client.currentUserName();
        const auto rename = [&client](const QString& name) {
            emit client.profile()->myNameChanged(name);
            emit client.profile()->myProfileChanged();
        };
        rename(QString());
        QVERIFY(QStringList({QStringLiteral("Hồ sơ của bạn"), QStringLiteral("Profile")}).contains(profileRow->property("label").toString()));
        rename(QStringLiteral("Fixture Owner"));
        QCOMPARE(profileRow->property("label").toString(), QStringLiteral("Fixture Owner"));
        auto* reportRow = window->findChild<QObject*>("accountMenuReport");
        QVERIFY(reportRow != nullptr);
        QVERIFY(QStringList({QStringLiteral("Báo lỗi"), QStringLiteral("Report issue")}).contains(reportRow->property("label").toString()));
        {
            QMetaObject::invokeMethod(accountMenu, "open");
            TestSupport::waitForUiSettled(window, 200);
            window->grabWindow().save(ZALOS_BUILD_DIR "/test_settings_popup.png");
            QMetaObject::invokeMethod(accountMenu, "close");
        }
        rename(nameBefore);
        QCOMPARE(client.settings()->showLabelFolders(), false);
        client.labels()->applyServer(QJsonObject{{"version", 1}, {"labelData", QJsonArray{
            QJsonObject{{"id", 1}, {"text", "Công việc"}, {"color", "#D91B1B"}, {"offset", 0}, {"conversations", QJsonArray{}}},
            QJsonObject{{"id", 2}, {"text", "Gia đình"}, {"color", "#4BC377"}, {"offset", 1}, {"conversations", QJsonArray{}}},
            QJsonObject{{"id", 3}, {"text", "Bạn bè"}, {"color", "#2F80ED"}, {"offset", 2}, {"conversations", QJsonArray{}}}}}});
        client.settings()->setShowLabelFolders(true);
        QCOMPARE(client.settings()->showLabelFolders(), true);
        QTest::qWait(150);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_rail_label_folders.png");
        client.settings()->setShowLabelFolders(false);

        client.setAppLanguage("en");
        QCOMPARE(client.appLanguage(), QString("en"));
        QTest::qWait(150);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_english.png");
        client.setAppLanguage("vi");
        QCOMPARE(client.appLanguage(), QString("vi"));

        client.setCurrentNavigationTab("messages");
        themeMgr.setThemeMode(0);
        TestSupport::waitForUiSettled(window, 200);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_light.png");
        themeMgr.setThemeMode(1);
        TestSupport::waitForUiSettled(window, 200);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_dark.png");

        auto chatArea = window->findChild<QQuickItem*>("chatArea");
        if (chatArea) {
            chatArea->setProperty("docsView", true);
            QVERIFY(QMetaObject::invokeMethod(chatArea, "openSearch"));
            QCOMPARE(chatArea->property("docsView").toBool(), false);
            QCOMPARE(chatArea->property("showInChatSearch").toBool(), true);
            QVERIFY(QMetaObject::invokeMethod(chatArea, "closeSearch"));
            QCOMPARE(chatArea->property("showInChatSearch").toBool(), false);

            QCOMPARE(chatArea->property("isFormattingActive").toBool(), false);

            chatArea->setProperty("isFormattingActive", true);
            TestSupport::waitForUiSettled(window, 200);
            QCOMPARE(chatArea->property("isFormattingActive").toBool(), true);
            QTest::qWait(150);
            auto formatBar = window->findChild<QQuickItem*>("formatToolbar");
            QVERIFY(formatBar != nullptr);
            QVERIFY2(formatBar->height() >= 30, qPrintable(QString::number(formatBar->height())));
            auto composer = window->findChild<QQuickItem*>("composerBox");
            QVERIFY(composer != nullptr);
            QVERIFY2(composer->height() >= 32 + 34 + 36, qPrintable(QString::number(composer->height())));
            window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_rtf_toolbar.png");

            QVERIFY(window->findChild<QQuickItem*>("formatToolbarClose") != nullptr);

            chatArea->setProperty("isFormattingActive", false);
            QTRY_VERIFY(window->findChild<QQuickItem*>("formatToolbarClose") == nullptr);

            TestSupport::waitForUiSettled(window, 250);
            auto toolbar = window->findChild<QQuickItem*>("composerToolbar");
            auto leftButton = window->findChild<QQuickItem*>("composerAttachButton");
            auto emojiButton = window->findChild<QQuickItem*>("composerEmojiButton");
            auto field = window->findChild<QQuickItem*>("msgInput");
            QVERIFY(toolbar != nullptr && leftButton != nullptr && emojiButton != nullptr && field != nullptr);
            QVERIFY(toolbar->isVisible() && !leftButton->isVisible() && emojiButton->isVisible());
            QVERIFY(toolbar->mapToScene(QPointF(0, toolbar->height())).y() <= field->mapToScene(QPointF(0, 0)).y());
            QVERIFY(toolbar->mapToScene(QPointF(0, toolbar->height())).y() <= emojiButton->mapToScene(QPointF(0, 0)).y() + 1);
            const qreal emojiX = emojiButton->mapToScene(QPointF(0, 0)).x();
            const qreal topHeight = composer->height();
            themeMgr.setThemeMode(0);
            TestSupport::waitForUiSettled(window, 250);
            window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_composer_tools_top.png");

            client.settings()->setComposerToolsOnTop(false);
            TestSupport::waitForUiSettled(window, 250);
            QVERIFY(window->findChild<QQuickItem*>("composerToolbar") == nullptr);
            QVERIFY(composer->height() < topHeight);
            QCOMPARE(emojiButton->mapToScene(QPointF(0, 0)).x(), emojiX);
            auto compactBox = window->findChild<QQuickItem*>("composerBox");
            QVERIFY(compactBox != nullptr);
            QVERIFY2(compactBox->height() <= 64, qPrintable(QString::number(compactBox->height())));
            auto compactInput = window->findChild<QQuickItem*>("msgInput");
            QVERIFY(compactInput != nullptr);
            const double oneLineHeight = compactBox->height();
            compactInput->setProperty("text", QStringLiteral("first line\nsecond line\nthird line\nfourth line"));
            TestSupport::waitForUiSettled(window, 250);
            QVERIFY2(compactBox->height() > oneLineHeight + 20,
                     qPrintable(QStringLiteral("compact box did not grow: %1 -> %2").arg(oneLineHeight).arg(compactBox->height())));
            compactInput->setProperty("text", QString());
            TestSupport::waitForUiSettled(window, 250);
            auto compactAttach = window->findChild<QQuickItem*>("composerAttachButton");
            QVERIFY(compactAttach != nullptr && compactAttach->isVisible());
            QVERIFY(window->findChild<QQuickItem*>("composerEmojiButton") != nullptr);
            themeMgr.setThemeMode(0);
            TestSupport::waitForUiSettled(window, 250);
            window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_composer_new_light.png");
            themeMgr.setThemeMode(1);
            TestSupport::waitForUiSettled(window, 250);
            window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_composer_new_dark.png");
            compactInput->forceActiveFocus();
            TestSupport::waitForUiSettled(window, 300);
            window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_composer_new_focus.png");
            compactInput->setProperty("focus", false);
            QTest::qWait(100);
            themeMgr.setThemeMode(0);
            QTest::qWait(150);
            client.settings()->setComposerToolsOnTop(true);
            QTest::qWait(100);

            themeMgr.setThemeMode(0);
            const QString peer = client.currentConversationId();
            const QString nowTs = QString::number(QDateTime::currentMSecsSinceEpoch());
            QJsonObject q{{"msgId", "8801"}, {"cliMsgId", "21"}, {"uidFrom", peer}, {"idTo", "0"}, {"msgType", "webchat"},
                          {"content", QString::fromUtf8("Tin nhắn có trích dẫn")}, {"ts", nowTs},
                          {"quote", QJsonObject{{"ownerId", "u-other"}, {"globalMsgId", 1}, {"fromD", "Fixture A"},
                                                {"msg", QString::fromUtf8("Nội dung gốc được trích dẫn")}}}};
            emit client.apiClient()->session()->messagesReceived(QJsonArray{q}, false, false);
            client.setReplyTarget("8801");
            QVERIFY(client.scheduleMessage(QString::fromUtf8("Tin hẹn giờ"), QDateTime::currentMSecsSinceEpoch() + 3600000));
            QMetaObject::invokeMethod(chatArea, "openSearch");
            TestSupport::waitForUiSettled(window, 250);
            window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_reply_schedule.png");
            QMetaObject::invokeMethod(chatArea, "closeSearch");
            client.clearReplyTarget();
            for (const QVariant& v : client.scheduledMessages()) client.cancelScheduledMessage(v.toMap().value("id").toString());
            QTest::qWait(100);
        }

        auto* calls = client.calls();
        QSignalSpy incomingSpy(calls, &Zalos::Core::Call::CallBridge::incomingCall);
        calls->injectUiLineForTesting(R"({"type":"state","phase":"incoming","name":"Fixture Caller","avatar":"","text":"","since":0})");
        QCOMPARE(calls->phase(), QString("incoming"));
        QCOMPARE(calls->canAnswer(), true);
        QCOMPARE(incomingSpy.count(), 1);
        TestSupport::waitForUiSettled(window, 200);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_call_incoming.png");
        const qint64 since = QDateTime::currentMSecsSinceEpoch() - 65000;
        calls->injectUiLineForTesting(QStringLiteral(R"({"type":"state","phase":"connected","name":"Fixture Caller","since":%1,"peerMuted":true})")
                                          .arg(since).toUtf8());
        QCOMPARE(calls->phase(), QString("connected"));
        QCOMPARE(calls->peerMuted(), true);
        TestSupport::waitForUiSettled(window, 1200);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_call_connected.png");
        calls->injectUiLineForTesting(R"({"type":"close","text":""})");
        QCOMPARE(calls->phase(), QString("ended"));
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_call_ended.png");
        calls->hangup();
        QCOMPARE(calls->phase(), QString(""));

        client.setLoggedInForTesting(false);
        client.logout();
        TestSupport::waitForUiSettled(window, 200);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_qr_view.png");
    }
};

int runChatShellTests(int argc, char** argv) { return runSuite<TestSystemChatShell>(argc, argv); }

#include "test_system_chat_shell.moc"
