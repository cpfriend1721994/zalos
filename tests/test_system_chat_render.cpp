#include "test_system_chat_support.h"
#include "core/platform/system_tray.h"
#include "core/platform/type_scale.h"
#include "core/network/user_profile.h"
#include "core/platform/app_lock.h"
#include "core/network/app_preferences.h"
#include "core/platform/autostart.h"
#include "core/platform/avatar_image_provider.h"
#include "core/offline/data_transfer.h"
#include "core/network/hidden_chats.h"
#include "core/platform/icon_image_provider.h"
#include "test_support_loopback.h"
#include "core/offline/media_archive.h"
#include "core/platform/render_profile.h"
#include "core/paint/scene_paint.h"
#include "core/paint/tile_item.h"
#include "core/paint/window_buffers.h"
#include "core/platform/storage_manager.h"
#include "core/platform/theme_manager.h"
#include "core/platform/ui_state.h"
#include "core/network/zalo_api_client.h"
#include "core/network/message_translator.h"

class TestSystemChatRender : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testChatSettingsPage() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("SettingsChatPreview|SettingsChatTab")));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.settings()->clearChatBackgroundImage();
        client.settings()->setChatBackgroundMode(QStringLiteral("none"));
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("fixture.png"));
        QImage image(320, 200, QImage::Format_RGB32);
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x) image.setPixel(x, y, qRgb(x * 255 / 320, 140, y * 255 / 200));
        QVERIFY(image.save(path));

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        client.openSettings(QStringLiteral("chat"));
        TestSupport::waitForUiSettled(window, 1000);
        auto find = [window](const QString& name) -> QQuickItem* {
            QList<QQuickItem*> queue{window->contentItem()};
            while (!queue.isEmpty()) {
                QQuickItem* item = queue.takeFirst();
                if (item->objectName() == name) return item;
                queue.append(item->childItems());
            }
            return nullptr;
        };
        QQuickItem* none = find(QStringLiteral("backgroundNoneOption"));
        QQuickItem* avatar = find(QStringLiteral("backgroundAvatarOption"));
        QQuickItem* custom = find(QStringLiteral("backgroundCustomOption"));
        QQuickItem* imageRow = find(QStringLiteral("backgroundImageRow"));
        QQuickItem* opacityRow = find(QStringLiteral("backgroundOpacityRow"));
        QQuickItem* previewImage = find(QStringLiteral("chatPreviewBackground"));
        QVERIFY(none != nullptr && avatar != nullptr && custom != nullptr);
        QVERIFY(imageRow != nullptr && opacityRow != nullptr && previewImage != nullptr);
        QVERIFY(none->property("selected").toBool());
        QVERIFY(!imageRow->isVisible() && !opacityRow->isVisible() && !previewImage->isVisible());
        QQuickItem* lookRow = find(QStringLiteral("chatBackgroundRow"));
        QStringList hints;
        for (const QString& mode : {QStringLiteral("avatar"), QStringLiteral("none")}) {
            client.settings()->setChatBackgroundMode(mode);
            hints << lookRow->property("subtitle").toString();
        }
        client.settings()->setChatBackgroundImage(path);
        QCOMPARE(client.settings()->chatBackgroundMode(), QStringLiteral("custom"));
        hints << lookRow->property("subtitle").toString();
        client.settings()->clearChatBackgroundImage();
        client.settings()->setChatBackgroundMode(QStringLiteral("none"));
        QVERIFY(!hints.contains(QString()));
        QCOMPARE(QSet<QString>(hints.cbegin(), hints.cend()).size(), 3);
        const QString chooseLabel = custom->property("label").toString();
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_chat_default.png"));
        auto sceneY = [&find](const QString& name) {
            QQuickItem* item = find(name);
            return item != nullptr ? item->mapToScene(QPointF(0, 0)).y() : -1.0;
        };
        QVERIFY(sceneY(QStringLiteral("chatLookTitle")) > 0);
        QCOMPARE(find(QStringLiteral("chatLookTitle"))->property("text").toString(), QStringLiteral("Giao diện trò chuyện"));
        QVERIFY(sceneY(QStringLiteral("chatPreview")) > sceneY(QStringLiteral("chatLookTitle")));
        QVERIFY(sceneY(QStringLiteral("chatPreview")) < sceneY(QStringLiteral("chatBackgroundRow")));
        QCOMPARE(find(QStringLiteral("composerToolsButtonOption"))->width(), none->width());
        const auto rightEdge = [&find](const QString& name) {
            QQuickItem* item = find(name);
            return item != nullptr ? item->mapToScene(QPointF(item->width(), 0)).x() : -1.0;
        };
        const qreal tileRight = rightEdge(QStringLiteral("backgroundOptions"));
        for (const auto* name : {"composerToolsOptions", "messageLayoutOptions", "sendKeyOptions", "mapProviderCombo", "translationCombo"})
            QVERIFY2(qAbs(rightEdge(QString::fromLatin1(name)) - tileRight) <= 1.0, name);
        QCOMPARE(find(QStringLiteral("mapProviderCombo"))->width(), find(QStringLiteral("translationCombo"))->width());
        const auto checkGroup = [&find](const char* group, std::initializer_list<const char*> names) {
            QQuickItem* card = find(QString::fromLatin1(group));
            QVERIFY2(card != nullptr, group);
            for (const char* name : names) {
                QQuickItem* row = find(QString::fromLatin1(name));
                QVERIFY2(row != nullptr && card->isAncestorOf(row), name);
            }
        };
        checkGroup("chatLookGroup", {"chatBackgroundRow", "backgroundImageRow", "backgroundOpacityRow", "messageLayoutRow",
                                     "composerToolsRow", "composerPickerRow", "defaultReactionRow"});
        checkGroup("chatOptionsGroup", {"sendKeyRow", "mapProviderRow", "translationRow"});
        for (const auto* name : {"ownSideRightOption", "ownSideLeftOption", "sendKeyEnterOption", "sendKeyCtrlEnterOption"})
            QVERIFY2(find(QString::fromLatin1(name))->width() >= 80, name);
        QVERIFY(rightEdge(QStringLiteral("ownSideRightOption")) <= find(QStringLiteral("ownSideLeftOption"))->mapToScene(QPointF(0, 0)).x());
        QQuickItem* moreTile = find(QStringLiteral("defaultReactionMoreTile"));
        QQuickItem* backgroundRow = find(QStringLiteral("chatBackgroundRow"));
        QVERIFY(moreTile != nullptr);
        const qreal emojiRight = moreTile->mapToScene(QPointF(moreTile->width(), 0)).x();
        QVERIFY2(qAbs(emojiRight - tileRight) <= 1.0, qPrintable(QStringLiteral("emoji right %1 vs tiles %2").arg(emojiRight).arg(tileRight)));
        QVERIFY(backgroundRow->mapToScene(QPointF(0, 0)).y() < moreTile->mapToScene(QPointF(0, 0)).y());
        QVERIFY(moreTile->mapToScene(QPointF(0, 0)).y() < sceneY(QStringLiteral("sendKeyRow")));
        QQuickItem* reactionRow = find(QStringLiteral("defaultReactionRow"));
        QVERIFY(reactionRow->isAncestorOf(moreTile));
        QVERIFY2(reactionRow->height() <= find(QStringLiteral("messageLayoutRow"))->height() + 1, "the emoji options must share the title's line");

        const QString savedReaction = client.settings()->defaultReaction();
        for (const QString& key : {QStringLiteral("heart"), QStringLiteral("peace")}) {
            client.settings()->setDefaultReaction(key);
            QCOMPARE(client.settings()->defaultReaction(), key);
            QCOMPARE(client.settings()->defaultReactionIsCustom(), key == QLatin1String("peace"));
            const QString emoji = client.settings()->defaultReactionEmoji();
            QVERIFY(!emoji.isEmpty());
            QCOMPARE(find(QStringLiteral("chatPreviewQuickEmoji"))->property("text").toString(), emoji);
            QCOMPARE(find(QStringLiteral("chatPreviewReaction"))->property("text").toString(), emoji);
        }

        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          moreTile->mapToScene(QPointF(moreTile->width() / 2, moreTile->height() / 2)).toPoint());
        QTRY_VERIFY(find(QStringLiteral("allReactionsFlow")) != nullptr && find(QStringLiteral("allReactionsFlow"))->isVisible());
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_chat_all_reactions.png"));
        const auto firstRowCount = [&find]() {
            int count = 0;
            for (QQuickItem* item : find(QStringLiteral("allReactionsFlow"))->childItems())
                if (item->objectName() == QLatin1String("allReactionOption") && item->y() < 1) ++count;
            return count;
        };
        QCOMPARE(firstRowCount(), 9);
        QQuickItem* ninth = find(QStringLiteral("allReactionsFlow"))->childItems().value(8);
        QVERIFY(ninth != nullptr);
        const QString ninthKey = ninth->property("key").toString();
        QVERIFY(!ninthKey.isEmpty() && client.settings()->defaultReaction() != ninthKey);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          ninth->mapToScene(QPointF(ninth->width() / 2, ninth->height() / 2)).toPoint());
        QCOMPARE(client.settings()->defaultReaction(), ninthKey);
        QTRY_VERIFY(find(QStringLiteral("allReactionsFlow")) == nullptr || !find(QStringLiteral("allReactionsFlow"))->isVisible());
        QVERIFY(client.ui()->showSettingsModal());
        client.settings()->setDefaultReaction(savedReaction);

        window->resize(1280, 600);
        TestSupport::waitForUiSettled(window, 400);
        const QPointF lowTile = moreTile->mapToScene(QPointF(moreTile->width() / 2, moreTile->height() / 2));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, lowTile.toPoint());
        QTRY_VERIFY(find(QStringLiteral("allReactionsFlow")) != nullptr && find(QStringLiteral("allReactionsFlow"))->isVisible());
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_chat_all_reactions_low.png"));
        QQuickItem* lowFlow = find(QStringLiteral("allReactionsFlow"));
        const qreal lowTop = lowFlow->mapToScene(QPointF(0, 0)).y();
        QVERIFY2(lowTile.y() + moreTile->height() / 2 + lowFlow->height() > window->height(), "the list must not fit below the button here");
        QVERIFY2(lowTop >= 8 && lowTop + lowFlow->height() + 8 <= window->height(),
                 qPrintable(QStringLiteral("list %1..%2 in %3").arg(lowTop).arg(lowTop + lowFlow->height()).arg(window->height())));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          lowFlow->childItems().value(0)->mapToScene(QPointF(17, 17)).toPoint());
        QTRY_VERIFY(find(QStringLiteral("allReactionsFlow")) == nullptr || !find(QStringLiteral("allReactionsFlow"))->isVisible());
        client.settings()->setDefaultReaction(savedReaction);

        window->resize(360, 720);
        TestSupport::waitForUiSettled(window, 400);
        QQuickItem* narrowEmoji = find(QStringLiteral("defaultEmojiRow"));
        const qreal emojiLeft = narrowEmoji->mapToItem(reactionRow, QPointF(0, 0)).x();
        QVERIFY2(emojiLeft >= 0 && emojiLeft + narrowEmoji->width() <= reactionRow->width() && moreTile->width() >= 22,
                 qPrintable(QStringLiteral("emoji %1..%2 in %3, each %4").arg(emojiLeft).arg(emojiLeft + narrowEmoji->width())
                                .arg(reactionRow->width()).arg(moreTile->width())));
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_chat_narrow.png"));
        window->resize(1280, 800);
        TestSupport::waitForUiSettled(window, 400);

        const QString savedSide = client.settings()->ownMessageSide();
        client.settings()->setOwnMessageSide(QStringLiteral("right"));
        QQuickItem* ownAvatar = find(QStringLiteral("chatPreviewOwnAvatar"));
        QVERIFY(ownAvatar != nullptr && !ownAvatar->isVisible());
        client.settings()->setOwnMessageSide(QStringLiteral("left"));
        QVERIFY(ownAvatar->isVisible());
        QVERIFY(ownAvatar->x() + ownAvatar->width() < find(QStringLiteral("chatPreviewOwnBubble"))->x());
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_chat_one_column.png"));
        client.settings()->setOwnMessageSide(savedSide);

        const bool savedOnTop = client.settings()->composerToolsOnTop();
        client.settings()->setComposerToolsOnTop(false);
        const qreal oneRowHeight = find(QStringLiteral("chatPreviewComposer"))->height();
        QVERIFY(!find(QStringLiteral("chatPreviewTools"))->isVisible());
        client.settings()->setComposerToolsOnTop(true);
        QVERIFY(find(QStringLiteral("chatPreviewComposer"))->height() > oneRowHeight);
        QVERIFY(find(QStringLiteral("chatPreviewTools"))->isVisible());
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_chat_tools_top.png"));
        client.settings()->setComposerToolsOnTop(savedOnTop);

        QQuickItem* languages = find(QStringLiteral("translationCombo"));
        for (QQuickItem* item = languages->parentItem(); item != nullptr; item = item->parentItem()) {
            if (!item->inherits("QQuickFlickable")) continue;
            item->setProperty("contentY", qMax(0.0, item->property("contentHeight").toDouble() - item->height()));
            break;
        }
        for (const auto& [combo, icon] : {std::pair("mapProviderCombo", "map_google"), std::pair("translationCombo", "lang_vi")})
            QCOMPARE(findItem(find(QString::fromLatin1(combo)), QStringLiteral("comboIcon"))->property("name").toString(), QString::fromLatin1(icon));
        auto* languagePopup = languages->property("popup").value<QObject*>();
        QVERIFY(languagePopup != nullptr);
        const auto* languageRows = languages->property("model").value<QAbstractItemModel*>();
        QVERIFY(languageRows != nullptr);
        QCOMPARE(languageRows->rowCount(), client.translator()->targetLanguages().size() + 1);
        QSet<QString> languageIcons;
        for (int row = 0; row < languageRows->rowCount(); ++row)
            languageIcons.insert(languageRows->index(row, 0).data(languageRows->roleNames().key("icon")).toString());
        QCOMPARE(languageIcons.size(), languageRows->rowCount());
        QMetaObject::invokeMethod(languagePopup, "open");
        QTRY_VERIFY(languagePopup->property("opened").toBool());
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_chat_languages.png"));
        auto* languageList = languagePopup->property("contentItem").value<QQuickItem*>();
        QVERIFY(languageList != nullptr);
        languageList->setProperty("contentY", languageList->property("contentHeight").toDouble() - languageList->height());
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_chat_languages_end.png"));
        QMetaObject::invokeMethod(languagePopup, "close");
        QTRY_VERIFY(!languagePopup->property("visible").toBool());

        QMetaObject::invokeMethod(avatar, "chosen");
        QCOMPARE(client.settings()->chatBackgroundMode(), QStringLiteral("avatar"));
        QVERIFY(opacityRow->isVisible() && !imageRow->isVisible());
        QVERIFY(!backgroundRow->property("subtitle").toString().isEmpty());
        client.settings()->setChatBackgroundImage(path);
        QVERIFY(custom->property("selected").toBool());
        QVERIFY(imageRow->isVisible() && opacityRow->isVisible());
        QCOMPARE(backgroundRow->property("subtitle").toString(), hints.at(2));
        QVERIFY(custom->property("label").toString() != chooseLabel);
        QTRY_VERIFY(previewImage->isVisible());
        TestSupport::waitForUiSettled(window, 1000);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_chat_custom.png"));

        QMetaObject::invokeMethod(none, "chosen");
        QCOMPARE(client.settings()->chatBackgroundMode(), QStringLiteral("none"));
        QVERIFY(!client.settings()->chatBackgroundImage().isEmpty());
        QMetaObject::invokeMethod(custom, "chosen");
        QCOMPARE(client.settings()->chatBackgroundMode(), QStringLiteral("custom"));
        QMetaObject::invokeMethod(find(QStringLiteral("backgroundRemoveButton")), "clicked");
        QCOMPARE(client.settings()->chatBackgroundMode(), QStringLiteral("none"));
        QVERIFY(client.settings()->chatBackgroundImage().isEmpty());
        QVERIFY(!imageRow->isVisible() && !previewImage->isVisible());
        QCOMPARE(custom->property("label").toString(), chooseLabel);
    }

    void testStorageSettingsSections() {
        using Zalos::Core::Platform::StorageManager;
        const auto writeFixture = [](const QString& key, int bytes) {
            const QString dir = StorageManager::directory(key);
            QDir().mkpath(dir);
            const QString path = dir + QStringLiteral("/fixture-overview.bin");
            QFile file(path);
            if (file.open(QIODevice::WriteOnly)) file.write(QByteArray(bytes, 'x'));
            return path;
        };
        const QString videoPath = writeFixture(QStringLiteral("videos"), 200 * 1024);
        const QString avatarPath = writeFixture(QStringLiteral("avatars"), 320 * 1024);
        const QString soundPath = writeFixture(QStringLiteral("sounds"), 90 * 1024);
        const auto cleanup = qScopeGuard([&]() {
            for (const QString& path : {videoPath, avatarPath, soundPath}) QFile::remove(path);
        });

        ZaloClient client;
        client.setLoggedInForTesting(true);
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 900));
        QVERIFY(window != nullptr);
        client.openSettings(QStringLiteral("data"));
        TestSupport::waitForUiSettled(window, 1000);
        const auto find = [window](const char* name) { return window->findChild<QQuickItem*>(QString::fromLatin1(name)); };
        const auto toggle = [](QQuickItem* tile, bool on) { QMetaObject::invokeMethod(tile, "toggled", Q_ARG(bool, on)); };

        QVERIFY(find("tempCacheSummaryCard") == nullptr);
        auto* archive = client.mediaArchive();
        const bool savedVideos = archive->autoSaveVideos();
        const int savedCap = archive->maxAutoSaveMb();
        QQuickItem* videos = find("autoSaveVideosTile");
        QQuickItem* photos = find("autoSavePhotosTile");
        QVERIFY(videos != nullptr && photos != nullptr);
        archive->setMaxAutoSaveMb(50);
        toggle(videos, true);
        QVERIFY(archive->autoSaveVideos());
        QVERIFY(videos->property("caption").toString().contains(QStringLiteral("50 MB")));
        archive->setMaxAutoSaveMb(0);
        QCOMPARE(videos->property("caption").toString(), photos->property("caption").toString());
        const QString savedCaption = videos->property("caption").toString();
        toggle(videos, false);
        QVERIFY(!archive->autoSaveVideos());
        QVERIFY(!videos->property("checked").toBool());
        QVERIFY(videos->property("caption").toString() != savedCaption);
        archive->setMaxAutoSaveMb(25);
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_storage_sections.png"));

        client.openSettings(QStringLiteral("cache"));
        TestSupport::waitForUiSettled(window, 600);
        QTRY_VERIFY(client.storage()->cacheTotalBytes() >= 200 * 1024);
        QQuickItem* bar = find("cacheUsageBar");
        QVERIFY(bar != nullptr && bar->isVisible());
        const auto shown = [window](const char* name) {
            QList<QQuickItem*> found;
            QList<QQuickItem*> pending{window->contentItem()};
            while (!pending.isEmpty()) {
                QQuickItem* item = pending.takeLast();
                if (!item->isVisible()) continue;
                if (item->objectName() == QLatin1String(name)) found << item;
                pending << item->childItems();
            }
            return found;
        };
        QTRY_COMPARE(shown("cacheKindRow").size(), client.storage()->cacheItemRows().size());
        QTRY_COMPARE(shown("cacheUsageSegment").size(), client.storage()->cacheUsedKinds());
        TestSupport::waitForUiSettled(window, 300);
        double drawn = 2.0 * (client.storage()->cacheUsedKinds() - 1);
        for (QQuickItem* segment : shown("cacheUsageSegment")) {
            drawn += segment->width();
            const auto color = segment->property("color").value<QColor>();
            QVERIFY(color.isValid() && color.alpha() == 255);
            QCOMPARE(color, segment->property(ThemeManager::s_instance->isDarkMode() ? "itemDark" : "itemLight").value<QColor>());
        }
        QVERIFY2(qAbs(drawn - bar->width()) <= 1.0, qPrintable(QStringLiteral("%1 vs %2").arg(drawn).arg(bar->width())));
        int clearable = 0;
        for (QQuickItem* button : shown("cacheKindClear")) clearable += button->isEnabled() ? 1 : 0;
        QCOMPARE(clearable, client.storage()->cacheUsedKinds());
        QVERIFY(find("cacheAgeRow") != nullptr && find("cacheLimitRow") != nullptr);
        QVERIFY(find("autoSaveVideosTile") == nullptr);
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_cache_sections.png"));

        client.openSettings(QStringLiteral("general"));
        TestSupport::waitForUiSettled(window, 400);
        QVERIFY(find("downloadFolderRow") != nullptr && find("recordingsFolderRow") != nullptr);
        QVERIFY(find("openDownloadsButton") != nullptr);
        QVERIFY(find("closeToTrayToggle") != nullptr && !find("closeToTrayToggle")->isVisible());
        client.setTrayAvailableForTesting(1);
        QTRY_VERIFY(find("closeToTrayToggle")->isVisible() && find("trayMonochromeToggle")->isVisible());
        QCOMPARE(find("startHiddenToggle")->isVisible(), client.autostart()->enabled());
        const bool savedClose = client.settings()->closeToTray();
        QMetaObject::invokeMethod(find("closeToTrayToggle"), "toggled", Q_ARG(bool, !savedClose));
        QCOMPARE(client.settings()->closeToTray(), !savedClose);
        client.settings()->setCloseToTray(savedClose);
        const bool savedFrame = client.settings()->customWindowFrame();
        QVERIFY(!find("generalRestartCard")->isVisible());
        QMetaObject::invokeMethod(find("customWindowFrameRow"), "toggled", Q_ARG(bool, !savedFrame));
        QCOMPARE(client.settings()->customWindowFrame(), !savedFrame);
        QTRY_VERIFY(find("generalRestartCard")->isVisible());
        client.settings()->setCustomWindowFrame(savedFrame);
        QTRY_VERIFY(!find("generalRestartCard")->isVisible());
        for (const char* row : {"languageRow", "autostartToggle", "closeToTrayToggle", "trayMonochromeToggle", "customWindowFrameRow", "recordingsFolderRow"})
            QVERIFY2(find(row)->property("subtitle").toString().isEmpty(), row);
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_general_folders.png"));

        archive->setAutoSaveVideos(savedVideos);
        archive->setMaxAutoSaveMb(savedCap);
    }

    void testNotificationAndPrivacyTabsStayCompact() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        const auto find = [window](const char* name) { return window->findChild<QQuickItem*>(QString::fromLatin1(name)); };
        const auto flip = [&find](const char* name, bool on) { QMetaObject::invokeMethod(find(name), "toggled", Q_ARG(bool, on)); };
        const auto fits = [&find]() {
            QQuickItem* flick = find("settingsScroll");
            return flick->property("contentHeight").toDouble() <= flick->property("height").toDouble() + 1.0;
        };
        const bool savedMessages = client.settings()->notifyNewMessage();
        const bool savedSound = client.settings()->notifySound();
        client.openSettings(QStringLiteral("notifications"));
        TestSupport::waitForUiSettled(window, 600);
        QVERIFY(find("notificationSwitches") != nullptr);
        flip("notifyNewMessageToggle", false);
        QVERIFY(!client.settings()->notifyNewMessage());
        flip("notifyNewMessageToggle", true);
        QVERIFY(client.settings()->notifyNewMessage());
        flip("notifySoundToggle", false);
        QTRY_VERIFY(!find("messageSoundPicker")->isVisible());
        QVERIFY(find("outgoingRingbackPicker")->isVisible());
        flip("notifySoundToggle", true);
        QTRY_VERIFY(find("messageSoundPicker")->isVisible());
        TestSupport::waitForUiSettled(window, 300);
        QTRY_VERIFY(fits());
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_notifications_compact.png"));
        client.openSettings(QStringLiteral("privacy"));
        TestSupport::waitForUiSettled(window, 600);
        QVERIFY(find("privacyLocalSwitches") != nullptr && find("privacyAccountSwitches") != nullptr);
        QTRY_VERIFY(fits());
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_privacy_compact.png"));
        client.settings()->setNotifyNewMessage(savedMessages);
        client.settings()->setNotifySound(savedSound);
    }

    void testSettingsWindowFitsItsLongestTab() {
        ZaloClient client;
        ThemeManager themeMgr;
        client.setLoggedInForTesting(true);
        const QString savedBackground = client.settings()->chatBackgroundMode();
        const QString savedLanguage = client.appLanguage();
        const auto restore = qScopeGuard([&]() {
            client.settings()->setChatBackgroundMode(savedBackground);
            client.setAppLanguage(savedLanguage);
            themeMgr.setInterfaceScalePercent(100);
        });
        client.setAppLanguage(QStringLiteral("vi"));
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1700, 1400));
        QVERIFY(window != nullptr);
        const auto find = [window](const char* name) { return window->findChild<QQuickItem*>(QString::fromLatin1(name)); };
        const QStringList tabs{QStringLiteral("general"), QStringLiteral("appearance"), QStringLiteral("navigation"), QStringLiteral("conversations"),
                               QStringLiteral("chat"), QStringLiteral("notifications"), QStringLiteral("privacy"), QStringLiteral("security"),
                               QStringLiteral("data"), QStringLiteral("cache"), QStringLiteral("about")};
        qreal plainHeight = 0;
        for (const int scale : {100, 125, 150}) {
            themeMgr.setInterfaceScalePercent(scale);
            for (const char* background : {"none", "custom"}) {
                client.settings()->setChatBackgroundMode(QString::fromLatin1(background));
                qreal spare = 10000;
                qreal height = 0;
                for (const QString& tab : tabs) {
                    client.openSettings(tab);
                    TestSupport::waitForUiSettled(window, 250);
                    QQuickItem* scroll = find("settingsScroll");
                    const qreal left = scroll->height() - scroll->property("contentHeight").toDouble();
                    const QString where = QStringLiteral("%1 at %2% with background %3").arg(tab).arg(scale).arg(QLatin1String(background));
                    QVERIFY2(left >= -1.0, qPrintable(QStringLiteral("%1 needs %2 px more").arg(where).arg(-left)));
                    spare = qMin(spare, left);
                    const qreal frame = find("settingsDialogBorder")->height();
                    if (height == 0) height = frame;
                    QVERIFY2(qAbs(frame - height) < 0.5, qPrintable(QStringLiteral("%1 changes the height to %2").arg(where).arg(frame)));
                    if (tab == QLatin1String("chat"))
                        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_fit_%1_%2.png").arg(scale).arg(QLatin1String(background)));
                }
                qInfo("settings window at %d%% with background %s: %.0f px, %.0f px spare", scale, background, height, spare);
                QVERIFY2(spare <= 1.0, qPrintable(QStringLiteral("%1 px left under the longest tab at %2%").arg(spare).arg(scale)));
                QCOMPARE(find("mapProviderCombo")->property("font").value<QFont>().pixelSize(),
                         Zalos::Core::Platform::scaledTextPx(Zalos::Core::Platform::TextRole::Compact,
                                                             ThemeManager::scaleFactorForPercent(scale)));
                if (scale == 100 && plainHeight == 0) plainHeight = height;
                if (scale == 150 && QLatin1String(background) == QLatin1String("none"))
                    QVERIFY(qAbs(height - plainHeight * (ThemeManager::scaleFactorForPercent(150) / ThemeManager::scaleFactorForPercent(100))) <= plainHeight * 0.05);
            }
        }
        window->resize(1700, 1000);
        TestSupport::waitForUiSettled(window, 250);
        QVERIFY(find("settingsDialogBorder")->height() <= 1000 - 2 * 16);
    }

    void testSecurityCardStatusPlacement() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        if (client.appLock()->hasPasscode() || client.hiddenChats()->hasHiddenPin()) QSKIP("a code from another run is set in this profile");
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 900));
        QVERIFY(window != nullptr);
        client.openSettings(QStringLiteral("security"));
        TestSupport::waitForUiSettled(window, 600);
        const auto find = [window](const char* name) { return window->findChild<QQuickItem*>(QString::fromLatin1(name)); };
        const auto centered = [](QQuickItem* item) {
            QQuickItem* header = item->parentItem()->parentItem();
            return qAbs(item->mapToItem(header, QPointF(0, item->height() / 2)).y() - header->height() / 2) <= 1.0;
        };
        QVERIFY(find("sessionStatusPill")->isVisible() && centered(find("sessionStatusPill")));
        QVERIFY(!find("passcodeStatusPill")->isVisible() && !find("hiddenPinStatusPill")->isVisible());
        QVERIFY(find("setPasscodeButton")->isVisible() && centered(find("setPasscodeButton")));
        QVERIFY(find("setHiddenPinButton")->isVisible() && centered(find("setHiddenPinButton")));
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_security_unset.png"));
        QVERIFY(client.appLock()->setPasscode("", "2468"));
        const auto clearPasscode = qScopeGuard([&]() { client.appLock()->removePasscode("2468"); });
        TestSupport::waitForUiSettled(window, 300);
        QVERIFY(find("passcodeStatusPill")->isVisible() && centered(find("passcodeStatusPill")));
        QVERIFY(!find("setPasscodeButton")->isVisible());
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_security_set.png"));
        client.appLock()->removePasscode("2468");
        window->resize(400, 720);
        TestSupport::waitForUiSettled(window, 400);
        QQuickItem* button = find("setPasscodeButton");
        QQuickItem* header = button->parentItem()->parentItem();
        QVERIFY(button->mapToItem(header, QPointF(0, 0)).y() > header->height() / 2);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_security_small.png"));
    }

    void testLabelBadgeOptionsShareOneLine() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        const bool savedFolders = client.settings()->showLabelFolders();
        const QString savedBadge = client.settings()->labelFolderBadge();
        client.settings()->setShowLabelFolders(true);
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine);
        QVERIFY(window != nullptr);
        const auto find = [window](const char* name) { return findItem(window->contentItem(), QString::fromLatin1(name)); };
        for (const QSize size : {QSize(1280, 800), QSize(360, 640)}) {
            client.ui()->setShowSettingsModal(false);
            window->resize(size);
            client.openSettings(QStringLiteral("navigation"));
            TestSupport::waitForUiSettled(window, 600);
            QQuickItem* row = find("labelFolderBadgeRow");
            QQuickItem* first = find("folderBadgeInitialsOption");
            QQuickItem* second = find("folderBadgeTagOption");
            QQuickItem* third = find("folderBadgeFolderOption");
            QVERIFY(row != nullptr && first != nullptr && second != nullptr && third != nullptr);
            const auto centerY = [](QQuickItem* item) { return item->mapToScene(QPointF(0, item->height() / 2)).y(); };
            QVERIFY(qAbs(centerY(first) - centerY(second)) <= 1.0);
            QVERIFY(qAbs(centerY(second) - centerY(third)) <= 1.0);
            QVERIFY(third->mapToItem(row, QPointF(third->width(), 0)).x() <= row->width());
            QMetaObject::invokeMethod(third, "chosen");
            QCOMPARE(client.settings()->labelFolderBadge(), QStringLiteral("folder"));
            QMetaObject::invokeMethod(second, "chosen");
            QCOMPARE(client.settings()->labelFolderBadge(), QStringLiteral("tag"));
            window->grabWindow().save(size.width() > 1000 ? QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_label_badge.png")
                                                          : QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_label_badge_small.png"));
        }
        client.settings()->setLabelFolderBadge(savedBadge);
        client.settings()->setShowLabelFolders(savedFolders);
    }

    void testDataSettingsSyncAndBackup() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 1000));
        QVERIFY(window != nullptr);
        client.openSettings(QStringLiteral("data"));
        for (QQuickItem* it : window->findChildren<QQuickItem*>()) {
            if (it->objectName() == QLatin1String("settingsScroll") || it->objectName() == QLatin1String("autoSaveTiles")
                || it->objectName() == QLatin1String("autoSaveLimitRow") || it->objectName() == QLatin1String("phoneSyncCard")) {
                std::fprintf(stderr, "[DBG-ST-OBJ] %s name=%s w=%.2f h=%.2f iw=%.2f ih=%.2f\n",
                             it->metaObject()->className(), it->objectName().toUtf8().constData(),
                             it->width(), it->height(), it->implicitWidth(), it->implicitHeight());
            }
        }
        TestSupport::waitForUiSettled(window, 1000);
        const auto find = [window](const char* name) {
            auto* item = window->findChild<QQuickItem*>(QString::fromLatin1(name));
            return item != nullptr ? item : findItem(window->contentItem(), QString::fromLatin1(name));
        };
        const auto toggle = [](QQuickItem* tile, bool on) { QMetaObject::invokeMethod(tile, "toggled", Q_ARG(bool, on)); };
        const auto shot = [window](const char* name) {
            TestSupport::waitForUiSettled(window, 300);
            window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_%1.png").arg(QString::fromLatin1(name)));
        };
        const auto sceneTop = [&find](const char* name) { return find(name)->mapToScene(QPointF(0, 0)).y(); };

        QQuickItem* syncButton = find("phoneSyncButton");
        QVERIFY(find("phoneSyncCard") != nullptr && syncButton != nullptr && find("backupRow") != nullptr);
        QVERIFY(sceneTop("phoneSyncCard") < sceneTop("autoSaveTiles"));
        QVERIFY(sceneTop("autoSaveTiles") < sceneTop("backupRow"));
        QVERIFY(!find("transferStatusCard")->isVisible());
        const QString idleText = syncButton->property("text").toString();
        shot("data_idle");
        client.setMobileSyncStateForTesting(1, QStringLiteral("Fixture waiting"), 10);
        QVERIFY(syncButton->isVisible());
        QVERIFY(syncButton->property("text").toString() != idleText);
        client.setMobileSyncStateForTesting(3, QStringLiteral("Fixture progress"), 60);
        QTRY_VERIFY(!syncButton->isVisible());
        shot("data_syncing");
        client.setMobileSyncStateForTesting(4, QStringLiteral("Fixture done"), 100);
        QTRY_VERIFY(syncButton->isVisible());
        shot("data_synced");
        client.setMobileSyncStateForTesting(0, QString(), 0);
        QCOMPARE(syncButton->property("text").toString(), idleText);

        const auto click = [&find](const char* name) { QMetaObject::invokeMethod(find(name), "clicked"); };
        click("openBackupButton");
        auto* dialog = window->findChild<QObject*>(QStringLiteral("backupDialog"));
        QVERIFY(dialog != nullptr);
        QTRY_VERIFY(dialog->property("opened").toBool());
        const auto plan = [dialog]() { return dialog->property("plan").value<QObject*>(); };
        QVERIFY(plan() != nullptr);
        QCOMPARE(plan()->property("step").toInt(), 1);
        QVERIFY(!find("backupBackButton")->isVisible());
        const QList<const char*> tiles{"expMessagesTile", "expPhotosTile", "expVideosTile", "expFilesTile", "expVoiceTile"};
        for (const char* tile : tiles) toggle(find(tile), false);
        QVERIFY(!find("backupNextButton")->isEnabled());
        for (const char* tile : tiles) toggle(find(tile), true);
        QVERIFY(find("backupNextButton")->isEnabled());
        shot("backup_step1");

        click("backupNextButton");
        QCOMPARE(plan()->property("step").toInt(), 2);
        QMetaObject::invokeMethod(find("backupTargetPc"), "chosen");
        QVERIFY(plan()->property("toPc").toBool());
        QVERIFY(find("backupTargetPc")->property("selected").toBool());
        QVERIFY(!find("backupTargetZalos")->property("selected").toBool());
        shot("backup_step2");
        click("backupBackButton");
        toggle(find("expMessagesTile"), false);
        click("backupNextButton");
        QVERIFY(!find("backupTargetPc")->property("available").toBool());
        QVERIFY(find("backupTargetZalos")->property("selected").toBool());

        click("backupNextButton");
        QCOMPARE(plan()->property("step").toInt(), 3);
        QCOMPARE(find("backupSummaryTarget")->property("value").toString(), QStringLiteral("Zalos (.zbak)"));
        QVERIFY(!find("backupSummaryContent")->property("value").toString().contains(
            find("expMessagesTile")->property("label").toString()));
        QVERIFY(!find("backupResultRow")->isVisible());
        shot("backup_step3");
        emit client.dataTransfer()->exportFinished(true, QString(), QStringLiteral("Fixture stray"));
        QVERIFY(!find("backupResultRow")->isVisible());
        QMetaObject::invokeMethod(plan(), "begin");
        QVERIFY(!find("backupBackButton")->isVisible());
        emit client.dataTransfer()->exportFinished(false, QString(), QStringLiteral("Fixture failure"));
        QTRY_VERIFY(find("backupResultRow")->isVisible());
        QCOMPARE(find("backupResultText")->property("text").toString(), QStringLiteral("Fixture failure"));
        QVERIFY(find("backupBackButton")->isVisible());
        QMetaObject::invokeMethod(plan(), "begin");
        QVERIFY(!find("backupResultRow")->isVisible());
        emit client.dataTransfer()->exportFinished(true, QString(), QStringLiteral("Fixture success"));
        QVERIFY(plan()->property("done").toBool());
        shot("backup_done");
        click("backupNextButton");
        QTRY_VERIFY(!dialog->property("visible").toBool());
        click("openBackupButton");
        QTRY_VERIFY(dialog->property("opened").toBool());
        QCOMPARE(plan()->property("step").toInt(), 1);
        QVERIFY(!plan()->property("done").toBool());

        client.ui()->setShowSettingsModal(false);
        window->resize(400, 600);
        TestSupport::waitForUiSettled(window, 300);
        client.openSettings(QStringLiteral("data:backup"));
        TestSupport::waitForUiSettled(window, 600);
        const auto viewBottom = [&]() { return sceneTop("settingsScroll") + find("settingsScroll")->height(); };
        QTRY_VERIFY2(sceneTop("backupRow") >= sceneTop("settingsScroll") - 1.0
                         && sceneTop("backupRow") + find("backupRow")->height() <= viewBottom() + 1.0,
                     qPrintable(QStringLiteral("%1 vs %2").arg(sceneTop("backupRow")).arg(viewBottom())));
        shot("data_backup_small");
        click("openBackupButton");
        QTRY_VERIFY(window->findChild<QObject*>(QStringLiteral("backupDialog"))->property("opened").toBool());
        QTRY_VERIFY(find("expVoiceTile")->y() > find("expMessagesTile")->y());
        QVERIFY(find("expVoiceTile")->x() + find("expVoiceTile")->width() <= find("exportTiles")->width() + 1.0);
        shot("backup_step1_small");
        QMetaObject::invokeMethod(window->findChild<QObject*>(QStringLiteral("backupDialog")), "close");

        client.openSettings(QStringLiteral("cache"));
        TestSupport::waitForUiSettled(window, 400);
        QVERIFY(find("tempCacheSummaryCard") != nullptr);
        QCOMPARE(find("settingsScroll")->property("contentItem").value<QObject*>()->property("contentY").toDouble(), 0.0);
    }

    void testUiFontNeverFallsBackToEmojiFamily() {
        using Zalos::Core::Platform::ThemeManager;
        const QString emojiFamily = ThemeManager::registerEmojiFallbackFont();
        const QString fallback = ThemeManager::fallbackUiFamily();
        QVERIFY(!fallback.isEmpty());
        QVERIFY(ThemeManager::isUsableUiFamily(fallback));
        QVERIFY(ThemeManager::isEmojiOrSymbolFamily(QStringLiteral("Noto Color Emoji")));
        QVERIFY(ThemeManager::isEmojiOrSymbolFamily(QStringLiteral("Symbol")));
        QVERIFY(!ThemeManager::isEmojiOrSymbolFamily(fallback));
        if (!emojiFamily.isEmpty()) {
            QVERIFY(ThemeManager::isEmojiOrSymbolFamily(emojiFamily));
            QVERIFY(!ThemeManager::isUsableUiFamily(emojiFamily));
        }
        QVERIFY(ThemeManager::installedFamilyName(QStringLiteral("Fixture Missing Sans")).isEmpty());
        QVERIFY(!ThemeManager::isUsableUiFamily(QStringLiteral("Fixture Missing Sans")));

        QFont::insertSubstitution(QStringLiteral("Fixture Missing Sans"), emojiFamily.isEmpty() ? fallback : emojiFamily);
        QVERIFY(!ThemeManager::isUsableUiFamily(QStringLiteral("Fixture Missing Sans")));

        QSettings settings;
        settings.setValue("appearance/cachedSystemFont", emojiFamily.isEmpty() ? QStringLiteral("Zalos Color Emoji") : emojiFamily);
        settings.setValue("appearance/cachedDesktopFont", emojiFamily.isEmpty() ? QStringLiteral("Zalos Color Emoji") : emojiFamily);
        settings.sync();
        {
            ThemeManager tm;
            QVERIFY(!tm.systemFontFamily().isEmpty());
            QVERIFY(!ThemeManager::isEmojiOrSymbolFamily(tm.systemFontFamily()));
            QVERIFY(!ThemeManager::isEmojiOrSymbolFamily(QGuiApplication::font().family()));
        }
        settings.sync();
        QVERIFY(!settings.contains("appearance/cachedSystemFont"));
        QVERIFY(!settings.contains("appearance/cachedDesktopFont"));
    }

    void testUserFontChoice() {
        QSettings settings;
        const QVariant saved = settings.value("appearance/fontFamily");
        auto restore = qScopeGuard([&settings, saved]() {
            if (saved.isValid()) settings.setValue("appearance/fontFamily", saved);
            else settings.remove("appearance/fontFamily");
        });
        settings.remove("appearance/fontFamily");
        const QString fallback = ThemeManager::fallbackUiFamily();

        ThemeManager tm;
        QVERIFY(tm.fontChoice().isEmpty());
        QCOMPARE(tm.defaultFontFamily(), fallback);
        QCOMPARE(tm.systemFontFamily(), fallback);

        const QStringList families = tm.availableFontFamilies();
        QVERIFY(!families.isEmpty());
        QVERIFY(!families.contains(fallback, Qt::CaseInsensitive));
        QCOMPARE(tm.defaultFontName(), QStringLiteral("Noto Sans"));
        QVERIFY(!families.contains(tm.defaultFontName(), Qt::CaseInsensitive));
        QVERIFY(ThemeManager::usableFontChoice(tm.defaultFontName()).isEmpty());
        for (const char* alias : {"Sans Serif", "Serif", "Monospace", "Sans", "Mono"})
            QVERIFY2(!families.contains(QString::fromLatin1(alias), Qt::CaseInsensitive), alias);
        for (const QString& family : families) {
            QVERIFY2(ThemeManager::isUsableUiFamily(family), qPrintable(family));
            QVERIFY(!family.startsWith(QLatin1Char('.')));
        }
        for (int i = 1; i < families.size(); ++i)
            QVERIFY(QString::compare(families[i - 1], families[i], Qt::CaseInsensitive) < 0);
        QStringList withDefault = families;
        withDefault << fallback;
        for (const QString& family : families)
            QCOMPARE(ThemeManager::baseFontFamily(family, withDefault), family);
        const QStringList fixtureFamilies{QStringLiteral("Fixture Sans"), QStringLiteral("Fixture Sans Mono"),
                                          QStringLiteral("Fixture Round")};
        QCOMPARE(ThemeManager::baseFontFamily(QStringLiteral("Fixture Sans Mono Condensed Black"), fixtureFamilies),
                 QStringLiteral("Fixture Sans Mono"));
        QCOMPARE(ThemeManager::baseFontFamily(QStringLiteral("Fixture Sans Extra Bold"), fixtureFamilies),
                 QStringLiteral("Fixture Sans"));
        QCOMPARE(ThemeManager::baseFontFamily(QStringLiteral("Fixture Sans SemiCondensed"), fixtureFamilies),
                 QStringLiteral("Fixture Sans"));
        QCOMPARE(ThemeManager::baseFontFamily(QStringLiteral("Fixture Sans Display"), fixtureFamilies),
                 QStringLiteral("Fixture Sans Display"));
        QCOMPARE(ThemeManager::baseFontFamily(QStringLiteral("Fixture Round Light"), fixtureFamilies),
                 QStringLiteral("Fixture Round"));
        QCOMPARE(ThemeManager::baseFontFamily(QStringLiteral("Fixture Serif Light"), fixtureFamilies),
                 QStringLiteral("Fixture Serif Light"));

        QSignalSpy choiceSpy(&tm, &ThemeManager::fontChoiceChanged);
        const QString custom = families.first();
        tm.setFontChoice(custom);
        QCOMPARE(choiceSpy.count(), 1);
        QCOMPARE(tm.systemFontFamily(), custom);
        QCOMPARE(QGuiApplication::font().family(), custom);
        QCOMPARE(settings.value("appearance/fontFamily").toString(), custom);
        {
            ThemeManager reloaded;
            QCOMPARE(reloaded.fontChoice(), custom);
            QCOMPARE(reloaded.systemFontFamily(), custom);
        }

        tm.setFontChoice(QStringLiteral("Fixture Missing Sans"));
        QCOMPARE(tm.systemFontFamily(), fallback);

        QVERIFY(tm.fontChoice().isEmpty());
        QVERIFY(!settings.contains("appearance/fontFamily"));

        tm.setFontChoice(custom);
        tm.setFontChoice(QString());
        QCOMPARE(tm.systemFontFamily(), fallback);
        QVERIFY(!settings.contains("appearance/fontFamily"));

        settings.setValue("appearance/fontFamily", QStringLiteral(":desktop"));
        {
            ThemeManager reloaded;
            QVERIFY(reloaded.fontChoice().isEmpty());
            QCOMPARE(reloaded.systemFontFamily(), fallback);
            QVERIFY(!settings.contains("appearance/fontFamily"));
        }

        settings.setValue("appearance/fontFamily", QStringLiteral("Fixture Missing Sans"));
        {
            ThemeManager reloaded;
            QVERIFY(reloaded.fontChoice().isEmpty());
            QCOMPARE(reloaded.systemFontFamily(), fallback);
            QCOMPARE(settings.value("appearance/fontFamily").toString(), QStringLiteral("Fixture Missing Sans"));
        }
    }

    void testRenderProfileDecisions() {
        using RP = Zalos::Core::Platform::RenderProfile;
        RP::Inputs fresh;
        fresh.hasRenderNode = true;
        fresh.qtHasVulkan = true;
        QCOMPARE(RP::decide(fresh).backend, RP::Backend::Software);
        QVERIFY(!RP::decide(fresh).guarded());

        RP::Inputs vm;
        vm.hardwareAcceleration = true;
        vm.memTotalKb = 8LL * 1024 * 1024;
        vm.cpuCores = 8;
        QCOMPARE(RP::decide(vm).backend, RP::Backend::Software);
        QVERIFY(!RP::decide(vm).basicRenderLoop);

        RP::Inputs amd = vm;
        amd.hasRenderNode = true;
        amd.qtHasVulkan = true;
        QCOMPARE(RP::decide(amd).backend, RP::Backend::OpenGL);
        QVERIFY(RP::decide(amd).guarded());
        amd.backendChoice = "vulkan";
        QCOMPARE(RP::decide(amd).backend, RP::Backend::Vulkan);
        QVERIFY(RP::decide(amd).guarded());
        amd.backendChoice = "opengl";

        RP::Inputs nvidia = vm;
        nvidia.hasRenderNode = true;
        QCOMPARE(RP::decide(nvidia).backend, RP::Backend::OpenGL);

        RP::Inputs small = amd;
        small.vulkanFailedBefore = false;
        small.memTotalKb = 2LL * 1024 * 1024;
        QVERIFY(RP::decide(small).basicRenderLoop);

        const QByteArray partialBefore = qgetenv("QSG_SOFTWARE_RENDERER_FORCE_PARTIAL_UPDATES");
        const QByteArray quickBefore = qgetenv("QT_QUICK_BACKEND");
        qunsetenv("QSG_SOFTWARE_RENDERER_FORCE_PARTIAL_UPDATES");
        RP::decide(vm).apply();
        QCOMPARE(qgetenv("QSG_SOFTWARE_RENDERER_FORCE_PARTIAL_UPDATES"), QByteArray("1"));
        qputenv("QSG_SOFTWARE_RENDERER_FORCE_PARTIAL_UPDATES", "0");
        RP::decide(vm).apply();
        QCOMPARE(qgetenv("QSG_SOFTWARE_RENDERER_FORCE_PARTIAL_UPDATES"), QByteArray("0"));
        partialBefore.isEmpty() ? qunsetenv("QSG_SOFTWARE_RENDERER_FORCE_PARTIAL_UPDATES")
                                : qputenv("QSG_SOFTWARE_RENDERER_FORCE_PARTIAL_UPDATES", partialBefore);
        quickBefore.isEmpty() ? qunsetenv("QT_QUICK_BACKEND") : qputenv("QT_QUICK_BACKEND", quickBefore);

        RP::Inputs forced = vm;
        forced.override = "opengl";
        QCOMPARE(RP::decide(forced).backend, RP::Backend::OpenGL);
        QVERIFY(!RP::decide(forced).guarded());

        RP::Inputs sw = amd;
        sw.vulkanFailedBefore = false;
        sw.hardwareAcceleration = false;
        QCOMPARE(RP::decide(sw).backend, RP::Backend::Software);
        sw.hardwareFailed = "opengl";
        QVERIFY(RP::decide(sw).reason.contains("software fallback"));
        sw.override = "vulkan";
        QCOMPARE(RP::decide(sw).backend, RP::Backend::Vulkan);

        RP::Inputs wl = amd;
        wl.vulkanFailedBefore = false;
        wl.wayland = true;
        QCOMPARE(RP::decide(wl).backend, RP::Backend::OpenGL);
        wl.backendChoice = "vulkan";
        QCOMPARE(RP::decide(wl).backend, RP::Backend::Vulkan);
        QVERIFY(RP::decide(wl).guarded());
        wl.vulkanProbeFailed = true;
        QCOMPARE(RP::decide(wl).backend, RP::Backend::Software);
        QVERIFY(!RP::decide(wl).guarded());
        wl.vulkanProbeFailed = false;
        wl.vulkanFailedBefore = true;
        QCOMPARE(RP::decide(wl).backend, RP::Backend::Software);
        wl.vulkanFailedBefore = false;
        wl.qtHasVulkan = false;
        QCOMPARE(RP::decide(wl).backend, RP::Backend::Software);
        RP::Inputs probeFailed = amd;
        probeFailed.vulkanFailedBefore = false;
        probeFailed.vulkanProbeFailed = true;
        QCOMPARE(RP::decide(probeFailed).backend, RP::Backend::OpenGL);
        RP::Inputs gl = amd;
        gl.vulkanFailedBefore = false;
        gl.backendChoice = "opengl";
        QCOMPARE(RP::decide(gl).backend, RP::Backend::OpenGL);
        RP::Inputs nv = nvidia;
        nv.qtHasVulkan = true;
        nv.backendChoice = "vulkan";
        QCOMPARE(RP::decide(nv).backend, RP::Backend::Vulkan);
    }

    void testContactAvatarTooltipStaysOnOneLine() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        Zalos::Core::Models::ContactItem contact;
        contact.id = QStringLiteral("u-friend");
        contact.name = QStringLiteral("Fixture Friend");
        contact.category = QStringLiteral("friends");
        client.contactModel()->setContacts({contact});
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        client.setCurrentNavigationTab(QStringLiteral("contacts"));
        client.contactModel()->setCategoryFilter(QStringLiteral("friends"));
        TestSupport::waitForUiSettled(window, 600);
        QList<QQuickItem*> rows;
        QTRY_VERIFY(([&]() {
            rows.clear();
            findVisual(window->contentItem(), QStringLiteral("contactListRow"), rows);
            return !rows.isEmpty() && rows.first()->isVisible();
        }()));
        QQuickItem* row = rows.first();
        QTest::mouseMove(window, QPoint(2, 2));
        QTest::qWait(50);
        QTest::mouseMove(window, row->mapToScene(QPointF(42, row->height() / 2)).toPoint());
        auto* tip = window->findChild<QQuickItem*>(QStringLiteral("globalTooltip"));
        QVERIFY(tip != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(tip->property("opened").toBool(), 3000);
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_contact_avatar_tooltip.png"));
        auto* label = tip->property("contentItem").value<QQuickItem*>();
        QVERIFY(label != nullptr);
        QVERIFY(!label->property("text").toString().isEmpty());
        QCOMPARE(label->property("lineCount").toInt(), 1);
        QVERIFY(label->property("contentWidth").toReal() <= label->width() + 0.5);
        QVERIFY(label->property("contentHeight").toReal() <= label->height() + 0.5);
    }

    void testQuickReactBarExistsOnlyWhileShown() {
        ZaloClient client;
        ThemeManager themeMgr;
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent component(&engine);
        component.setData(R"(import QtQuick
import Zalos
Window {
    width: 500; height: 300; visible: true
    Loader {
        objectName: "holder"
        x: 240; y: 200
        sourceComponent: ChatQuickReactButton { msgId: "m-fixture" }
    }
})", QUrl());
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(!root.isNull(), qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(window != nullptr && QTest::qWaitForWindowExposed(window));
        auto* holder = window->findChild<QQuickItem*>(QStringLiteral("holder"));
        QVERIFY(holder != nullptr);
        QPointer<QQuickItem> button = holder->property("item").value<QQuickItem*>();
        QVERIFY(button != nullptr);
        QSignalSpy opened(button, SIGNAL(barOpened()));
        QSignalSpy closed(button, SIGNAL(barClosed()));
        const auto bar = [&button]() { return button->findChild<QQuickItem*>(QStringLiteral("quickReactBar")); };
        const auto centre = [](const QQuickItem* item) {
            return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
        };
        const auto strip = [](const QQuickItem* popup) { return popup->property("contentItem").value<QQuickItem*>(); };
        const QPoint away(5, 5);
        QTest::mouseMove(window, away);
        QVERIFY(bar() == nullptr);

        QElapsedTimer hover;
        hover.start();
        QTest::mouseMove(window, centre(button));
        QTest::qWait(150);
        if (hover.elapsed() < 300) QVERIFY(bar() == nullptr);
        QTest::mouseMove(window, away);
        QTest::qWait(450);
        QVERIFY(bar() == nullptr);
        QCOMPARE(opened.count(), 0);

        hover.restart();
        QTest::mouseMove(window, centre(button));
        QTRY_VERIFY(bar() != nullptr);
        QVERIFY2(hover.elapsed() >= 300, qPrintable(QString::number(hover.elapsed())));
        QPointer<QQuickItem> shown = bar();
        QTRY_VERIFY(shown->property("opened").toBool());
        QCOMPARE(opened.count(), 1);
        QVERIFY(strip(shown) != nullptr && strip(shown)->width() > 0);
        QCOMPARE(shown->property("cornerRadius").toReal(), shown->height() / 2);
        QCOMPARE(shown->x(), std::round((button->width() - shown->width()) / 2));

        QTest::mouseMove(window, centre(button) - QPoint(0, int(button->height() / 2) + 3));
        QTest::qWait(60);
        QTest::mouseMove(window, centre(strip(shown)));
        QTest::qWait(500);
        QVERIFY(!shown.isNull() && shown->property("opened").toBool());
        QCOMPARE(closed.count(), 0);

        QTest::mouseMove(window, away);
        QTRY_VERIFY(shown.isNull());
        QVERIFY(bar() == nullptr);
        QCOMPARE(opened.count(), 1);
        QCOMPARE(closed.count(), 1);

        QTest::mouseMove(window, centre(button));
        QTRY_COMPARE(opened.count(), 2);
        shown = bar();
        QVERIFY(!shown.isNull());
        QTest::mouseMove(window, centre(strip(shown)));
        QVERIFY(QMetaObject::invokeMethod(strip(shown), "picked"));
        QTRY_VERIFY(shown.isNull());
        QCOMPARE(closed.count(), 2);

        QTest::mouseMove(window, away);
        QTest::mouseMove(window, centre(button));
        QTRY_COMPARE(opened.count(), 3);
        shown = bar();
        QVERIFY(!shown.isNull());
        holder->setProperty("active", false);
        QTRY_VERIFY(button.isNull() && shown.isNull());
    }

    void testSettingsDialogKeepsItsSizeAcrossTabs() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        QRectF first;
        for (const QString& tab : {QStringLiteral("general"), QStringLiteral("appearance"), QStringLiteral("navigation"),
                                   QStringLiteral("conversations"), QStringLiteral("privacy"), QStringLiteral("security"),
                                   QStringLiteral("cache"), QStringLiteral("about")}) {
            client.openSettings(tab);
            TestSupport::waitForUiSettled(window, 600);
            auto* border = window->findChild<QQuickItem*>(QStringLiteral("settingsDialogBorder"));
            QVERIFY2(border != nullptr && border->isVisible(), qPrintable(tab));
            const QRectF frame = border->mapRectToScene(QRectF(0, 0, border->width(), border->height()));
            if (first.isNull()) first = frame;
            QCOMPARE(frame, first);
            window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_frame_%1.png").arg(tab));
        }
        client.ui()->closeSettings();
    }

    void testVulkanOptionExplainsWhyItIsDisabled() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        const auto restore = qScopeGuard([&client]() {
            client.render()->setBackendChoice(QStringLiteral("opengl"));
            client.render()->setHardwareAcceleration(false);
        });
        client.setLoggedInForTesting(true);
        client.setTrayAvailableForTesting(1);
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 760));
        QVERIFY(window != nullptr);
        client.openSettings(QStringLiteral("general"));
        TestSupport::waitForUiSettled(window, 600);
        QQuickItem* row = nullptr;
        QTRY_VERIFY((row = window->findChild<QQuickItem*>(QStringLiteral("renderBackendRow"))) != nullptr);
        QVERIFY(row->isVisible());
        auto* off = findItem(row, QStringLiteral("renderOffOption"));
        auto* vulkan = findItem(row, QStringLiteral("renderVulkanOption"));
        auto* openGl = findItem(row, QStringLiteral("renderOpenGlOption"));
        QVERIFY(off != nullptr && vulkan != nullptr && openGl != nullptr);
        QVERIFY(off->property("selected").toBool());
        QCOMPARE(client.render()->graphicsMode(), QStringLiteral("off"));
        QCOMPARE(client.render()->hardwareAcceleration(), false);
        QCOMPARE(client.render()->vulkanSupport(), -1);
        const QPoint openGlCentre = openGl->mapToScene(QPointF(openGl->width() / 2, openGl->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, openGlCentre);
        QCOMPARE(client.render()->graphicsMode(), QStringLiteral("opengl"));
        QCOMPARE(client.render()->hardwareAcceleration(), true);
        QVERIFY(client.render()->restartRequired());
        QVERIFY(openGl->property("selected").toBool());
        client.render()->finishVulkanProbeForTesting(1);
        QVERIFY(!vulkan->property("available").toBool());
        QVERIFY(vulkan->property("tip").toString().contains(QStringLiteral("libvulkan.so.1")));
        TestSupport::waitForUiSettled(window, 500);
        const QPoint centre = vulkan->mapToScene(QPointF(vulkan->width() / 2, vulkan->height() / 2)).toPoint();
        QTest::mouseMove(window, QPoint(2, 2));
        QTest::qWait(50);
        QTest::mouseMove(window, centre);
        QObject* tip = nullptr;
        QTRY_VERIFY((tip = window->findChild<QObject*>(QStringLiteral("globalTooltip"))) != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(tip->property("opened").toBool(), 3000);
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_vulkan_missing.png"));
        auto* tipContent = tip->property("contentItem").value<QQuickItem*>();
        QVERIFY(tipContent != nullptr);
        QCOMPARE(tipContent->property("text").toString(), vulkan->property("tip").toString());
        QVERIFY(tipContent->property("lineCount").toInt() > 1);
        QVERIFY(tip->property("width").toReal() <= 300.0 * themeMgr.uiScale());
        QVERIFY(tipContent->property("contentHeight").toReal() <= tipContent->height() + 0.5);
        const QRectF tipRect = tipContent->mapRectToScene(QRectF(0, 0, tipContent->width(), tipContent->height()));
        QVERIFY2(tipRect.left() >= 0 && tipRect.right() <= window->width(), qPrintable(QStringLiteral("%1..%2").arg(tipRect.left()).arg(tipRect.right())));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centre);
        QCOMPARE(client.render()->backendChoice(), QStringLiteral("opengl"));
        client.render()->finishVulkanProbeForTesting(0);
        QTRY_VERIFY(vulkan->property("available").toBool());
        QVERIFY(vulkan->property("tip").toString().isEmpty());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centre);
        QCOMPARE(client.render()->backendChoice(), QStringLiteral("vulkan"));
        QCOMPARE(client.render()->graphicsMode(), QStringLiteral("vulkan"));
        const QPoint offCentre = off->mapToScene(QPointF(off->width() / 2, off->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, offCentre);
        QCOMPARE(client.render()->graphicsMode(), QStringLiteral("off"));
        QCOMPARE(client.render()->hardwareAcceleration(), false);
        QVERIFY(!client.render()->restartRequired());
        client.ui()->closeSettings();
    }

    void testSendingReturnsToNewestMessage() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        const qint64 base = QDateTime::currentMSecsSinceEpoch() - 200LL * 60000;
        const auto line = [base](int i, const QString& from, const QString& to) {
            const QString id = QString::number(60000 + i);
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", from}, {"idTo", to}, {"msgType", "webchat"},
                               {"content", QString::fromUtf8("Fixture line %1 ").arg(i).repeated(1 + (i * 7) % 9)},
                               {"ts", QString::number(base + qint64(i) * 60000)}};
        };
        QJsonArray msgs;
        for (int i = 0; i < 120; ++i) msgs.append(line(i, QStringLiteral("u-send"), QStringLiteral("u-me")));
        client.setUserForTesting(QStringLiteral("u-send"), QStringLiteral("Fixture Send"), QString());
        auto* session = client.apiClient()->session();
        emit session->messagesReceived(msgs, false, true);
        client.selectConversation(QStringLiteral("u-send"), QStringLiteral("Fixture Send"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 700));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 600);
        auto* list = window->findChild<QQuickItem*>("messageList");
        auto* chatArea = window->findChild<QQuickItem*>("chatArea");
        auto* input = window->findChild<QQuickItem*>("msgInput");
        auto* composerBox = window->findChild<QQuickItem*>("composerBox");
        QVERIFY(list != nullptr && chatArea != nullptr && input != nullptr && composerBox != nullptr);
        QTRY_VERIFY(list->property("atYEnd").toBool());

        const auto readOld = [&](const QString& id) {
            QMetaObject::invokeMethod(chatArea, "revealAndFlash", Q_ARG(int, client.messageModel()->rowOfMessage(id)), Q_ARG(QString, id));
            QTest::qWait(300);
            return !list->property("stickToBottom").toBool() && list->property("distanceToEnd").toDouble() > 1000;
        };
        const auto send = [&](const QString& text) {
            input->setProperty("text", text);
            QMetaObject::invokeMethod(composerBox, "send");
        };
        const auto staysAtEnd = [&]() {
            QTest::qWait(500);
            return list->property("stickToBottom").toBool() && list->property("distanceToEnd").toDouble() <= 2;
        };

        QVERIFY(readOld(QStringLiteral("60010")));
        int count = list->property("count").toInt();
        send(QStringLiteral("Fixture plain"));
        QCOMPARE(client.messageModel()->rowCount(), count + 1);
        QVERIFY2(staysAtEnd(), "sending a message must show it");

        QVERIFY(readOld(QStringLiteral("60020")));
        client.setReplyTarget(QStringLiteral("60020"));
        QVERIFY(!client.replyTarget().isEmpty());
        count = list->property("count").toInt();
        QMetaObject::invokeMethod(chatArea, "revealAndFlash", Q_ARG(int, 20), Q_ARG(QString, QStringLiteral("60020")));
        send(QStringLiteral("Fixture reply\nsecond line"));
        QCOMPARE(client.messageModel()->rowCount(), count + 1);
        QVERIFY(client.replyTarget().isEmpty());
        QVERIFY2(staysAtEnd(), "sending a reply must show it");

        QVERIFY(readOld(QStringLiteral("60010")));
        count = list->property("count").toInt();
        emit session->messagesReceived(QJsonArray{line(300, QStringLiteral("u-send"), QStringLiteral("u-me"))}, false, true);
        emit session->messagesReceived(QJsonArray{line(301, QStringLiteral("0"), QStringLiteral("u-send"))}, false, true);
        QTRY_COMPARE(client.messageModel()->rowCount(), count + 2);
        QTest::qWait(500);
        QVERIFY2(list->property("distanceToEnd").toDouble() > 1000, "messages from others or from the phone must not move the view");
    }

    void testChatScrollbarDragIsNotPulledBack() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.settings()->setComposerToolsOnTop(true);
        client.setLoggedInForTesting(true);
        QImage pic(480, 640, QImage::Format_RGB32);
        pic.fill(qRgb(90, 120, 160));
        const QString picPath = QDir::temp().filePath("zalos-scroll-photo.png");
        pic.save(picPath);
        QFile picFile(picPath);
        QVERIFY(picFile.open(QIODevice::ReadOnly));
        const QByteArray picBytes = picFile.readAll();
        TestSupport::LoopbackApi photoServer([picBytes](const TestSupport::LoopbackApi::Request&) { return picBytes; });
        const QString picUrl = photoServer.baseUrl() + QStringLiteral("/scroll-photo.png");
        auto* session = client.apiClient()->session();
        const qint64 base = QDateTime::currentMSecsSinceEpoch() - 200LL * 60000;
        QJsonArray msgs;
        for (int i = 0; i < 160; ++i) {
            const bool mine = i % 3 == 0;
            const QString id = QString::number(50000 + i);
            QJsonValue content = QString::fromUtf8("Fixture line %1 ").arg(i).repeated(1 + (i * 7) % 9);
            QString type = QStringLiteral("webchat");
            if (i % 11 == 5) {
                type = QStringLiteral("chat.photo");
                content = QJsonObject{{"thumb", picUrl}, {"href", picUrl}, {"title", ""}};
            }
            msgs.append(QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", mine ? "0" : "u-scroll"},
                                    {"idTo", mine ? "u-scroll" : "u-me"}, {"msgType", type}, {"content", content},
                                    {"ts", QString::number(base + qint64(i) * 60000)}});
        }
        client.setUserForTesting("u-scroll", "Fixture Scroll", "");
        emit session->messagesReceived(msgs, false, true);
        client.selectConversation("u-scroll", "Fixture Scroll", "");
        client.setMyUidForTesting("u-me");

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 600);
        auto* list = window->findChild<QQuickItem*>("messageList");
        QVERIFY(list != nullptr);
        QTRY_VERIFY(list->property("atYEnd").toBool());

        auto* bar = window->findChild<QQuickItem*>("messageScrollBar");
        QVERIFY(bar != nullptr);
        const double start = list->property("contentY").toDouble();
        const double size = bar->property("size").toDouble();
        const QPointF barTop = bar->mapToScene(QPointF(bar->width() / 2, 0));
        QPoint grab = (barTop + QPointF(0, bar->height() * (1.0 - size / 2))).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, grab);
        for (int step = 1; step <= 10; ++step) {
            grab.ry() -= 20;
            QTest::mouseMove(window, grab);
            QTest::qWait(40);
        }
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, grab);
        auto* datePill = window->findChild<QQuickItem*>("floatingDatePill");
        QVERIFY(datePill != nullptr);
        QVERIFY(!datePill->property("label").toString().isEmpty());
        QTest::qWait(1200);
        const double afterDrag = list->property("contentY").toDouble();
        QVERIFY2(!list->property("atYEnd").toBool(),
                 qPrintable(QStringLiteral("scrollbar drag pulled back: start %1 now %2").arg(start).arg(afterDrag)));
        QVERIFY(!list->property("stickToBottom").toBool());

        QMetaObject::invokeMethod(list, "scrollToEnd");
        QTRY_VERIFY(list->property("atYEnd").toBool());
        QVERIFY(list->property("stickToBottom").toBool());
        QTRY_VERIFY(!datePill->property("shown").toBool());

        QMetaObject::invokeMethod(list, "scrollToEnd");
        QTRY_VERIFY(list->property("atYEnd").toBool());
        list->setProperty("contentY", list->property("contentY").toDouble() - 30);
        QVERIFY2(!list->property("stickToBottom").toBool(), "a 30 px scroll up (one wheel notch) must stop following");
        QMetaObject::invokeMethod(list, "scrollToEnd");
        QTRY_VERIFY(list->property("atYEnd").toBool());

        QQuickItem* chatArea = window->findChild<QQuickItem*>("chatArea");
        QVERIFY(chatArea != nullptr);
        chatArea->setProperty("searchHits", QStringList{QStringLiteral("50000")});
        chatArea->setProperty("searchCursor", 0);
        QMetaObject::invokeMethod(chatArea, "showSearchHit");
        QVERIFY(!chatArea->property("searchFocusId").toString().isEmpty());
        QTRY_VERIFY(!list->property("stickToBottom").toBool());
        chatArea->setProperty("searchHits", QStringList{});
        chatArea->setProperty("searchCursor", -1);
        QMetaObject::invokeMethod(list, "scrollToEnd");
        QTRY_VERIFY(list->property("atYEnd").toBool());

        const QPointF center = list->mapToScene(QPointF(list->width() / 2, list->height() / 2));
        ulong stamp = 5000;
        for (int n = 0; n < 3; ++n) {
            QWheelEvent notch(center, window->mapToGlobal(center), QPoint(0, 0), QPoint(0, 120), Qt::NoButton,
                              Qt::NoModifier, Qt::NoScrollPhase, false);
            notch.setTimestamp(stamp += 40);
            QCoreApplication::sendEvent(window, &notch);
            QTest::qWait(40);
        }
        QTest::qWait(400);
        QVERIFY2(!list->property("stickToBottom").toBool(), "a wheel scroll up must stop following the bottom");
        const QString lateId = QStringLiteral("59999");
        emit session->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", lateId}, {"cliMsgId", lateId}, {"uidFrom", "u-scroll"}, {"idTo", "u-me"}, {"msgType", "chat.photo"},
            {"content", QJsonObject{{"thumb", picUrl}, {"href", picUrl}, {"title", ""}}},
            {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}}, false, true);
        QTest::qWait(1500);
        QVERIFY2(!list->property("atYEnd").toBool(), "a wheel scroll up was pulled back to the end");

        auto dragsPanel = [window](const char* barName, const char* viewName) {
            QQuickItem* bar = nullptr;
            QQuickItem* view = nullptr;
            QTRY_VERIFY_WITH_TIMEOUT((bar = window->findChild<QQuickItem*>(barName)) != nullptr, 3000);
            QTRY_VERIFY_WITH_TIMEOUT((view = window->findChild<QQuickItem*>(viewName)) != nullptr, 3000);
            QQuickItem* flick = view->inherits("QQuickFlickable")
                ? view : qvariant_cast<QQuickItem*>(view->property("contentItem"));
            QVERIFY(flick != nullptr);
            QTRY_VERIFY2(bar->property("size").toDouble() < 0.95, barName);
            const double before = flick->property("contentY").toDouble();
            QPoint grab = bar->mapToScene(QPointF(bar->width() / 2, 6)).toPoint();
            QTest::mouseMove(window, grab);
            QTest::qWait(60);
            QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, grab);
            for (int step = 1; step <= 8; ++step) {
                grab.ry() += 15;
                QTest::mouseMove(window, grab);
                QTest::qWait(30);
            }
            QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, grab);
            QTest::qWait(100);
            QVERIFY2(flick->property("contentY").toDouble() > before + 20,
                     qPrintable(QStringLiteral("%1 drag did not scroll").arg(QString::fromLatin1(barName))));
        };
        window->resize(1100, 520);
        TestSupport::waitForUiSettled(window, 200);
        client.ui()->setShowConversationInfo(true);
        TestSupport::waitForUiSettled(window, 400);
        dragsPanel("infoScrollBar", "infoScroll");
        client.ui()->setShowConversationInfo(false);
        QTest::qWait(100);
        window->resize(1100, 440);
        TestSupport::waitForUiSettled(window, 200);
        client.openSettings(QStringLiteral("privacy"));
        TestSupport::waitForUiSettled(window, 400);
        dragsPanel("settingsScrollBar", "settingsScroll");
        client.ui()->setShowSettingsModal(false);
        QTest::qWait(100);
        client.openSettings(QStringLiteral("data:backup"));
        QTRY_VERIFY(window->findChild<QQuickItem*>("backupRow") != nullptr);
        {
            auto* scroll = window->findChild<QQuickItem*>("settingsScroll");
            QVERIFY(scroll != nullptr);
            QQuickItem* flick = scroll->inherits("QQuickFlickable")
                ? scroll : qvariant_cast<QQuickItem*>(scroll->property("contentItem"));
            QVERIFY(flick != nullptr);
            QTRY_VERIFY(flick->property("contentY").toDouble() > 0);
        }
        client.ui()->setShowSettingsModal(false);
        QTest::qWait(100);
        {
            auto* emojiBtn = window->findChild<QQuickItem*>("composerEmojiButton");
            QVERIFY(emojiBtn != nullptr && emojiBtn->isVisible());
            QMetaObject::invokeMethod(chatArea, "openEmojiPicker", Q_ARG(int, 1));
            QTRY_VERIFY(chatArea->property("emojiPickerOpen").toBool());
            QCOMPARE(chatArea->property("emojiPickerTab").toInt(), 1);
            QMetaObject::invokeMethod(chatArea, "openEmojiPicker", Q_ARG(int, 0));
            QCOMPARE(chatArea->property("emojiPickerTab").toInt(), 0);
            QMetaObject::invokeMethod(chatArea, "openEmojiPicker", Q_ARG(int, 2));
            QCOMPARE(chatArea->property("emojiPickerTab").toInt(), 2);
            chatArea->setProperty("emojiPickerOpen", false);
            window->resize(1100, 700);
            TestSupport::waitForUiSettled(window, 200);

            auto* stickerBtn = window->findChild<QQuickItem*>("composerStickerButton");
            auto* gifBtn = window->findChild<QQuickItem*>("composerGifButton");
            auto* input = window->findChild<QQuickItem*>("msgInput");
            QVERIFY(stickerBtn != nullptr && gifBtn != nullptr && input != nullptr);
            QVERIFY(!stickerBtn->isVisible() && !gifBtn->isVisible());
            const qreal mergedX = emojiBtn->mapToScene(QPointF(0, 0)).x();
            client.settings()->setComposerPickerSplit(true);
            const auto restorePickers = qScopeGuard([&client]() { client.settings()->setComposerPickerSplit(false); });
            TestSupport::waitForUiSettled(window, 200);
            QVERIFY(emojiBtn->isVisible() && stickerBtn->isVisible() && gifBtn->isVisible());
            const auto centerOf = [](const QQuickItem* item) {
                return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
            };
            QCOMPARE(gifBtn->mapToScene(QPointF(0, 0)).x(), mergedX);
            QVERIFY(centerOf(emojiBtn).x() < centerOf(stickerBtn).x() && centerOf(stickerBtn).x() < centerOf(gifBtn).x());
            window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/test_chat_composer_three_pickers.png"));

            input->forceActiveFocus();
            QTest::mouseMove(window, centerOf(stickerBtn));
            QTRY_VERIFY(chatArea->property("emojiPickerOpen").toBool());
            QCOMPARE(chatArea->property("emojiPickerTab").toInt(), 1);
            QTest::qWait(150);
            QVERIFY2(!chatArea->property("activeEmojiPicker").value<QObject*>()->property("searchFocused").toBool(),
                     "passing over a button must not take the typing focus");
            QTest::mouseMove(window, centerOf(gifBtn));
            QTRY_COMPARE(chatArea->property("emojiPickerTab").toInt(), 2);
            QTest::mouseMove(window, QPoint(centerOf(input).x(), centerOf(input).y()));
            QTRY_VERIFY(!chatArea->property("emojiPickerOpen").toBool());

            QMetaObject::invokeMethod(stickerBtn, "clicked");
            QTRY_VERIFY(chatArea->property("emojiPickerOpen").toBool());
            QCOMPARE(chatArea->property("emojiPickerTab").toInt(), 1);
            QTRY_VERIFY(chatArea->property("activeEmojiPicker").value<QObject*>()->property("searchFocused").toBool());
            chatArea->setProperty("emojiPickerOpen", false);
            client.settings()->setComposerPickerSplit(false);
            TestSupport::waitForUiSettled(window, 200);
            QCOMPARE(emojiBtn->mapToScene(QPointF(0, 0)).x(), mergedX);
            QVERIFY(!stickerBtn->isVisible() && !gifBtn->isVisible());
        }

        window->resize(1100, 700);
        TestSupport::waitForUiSettled(window, 200);
        QSignalSpy hitsSpy(&client, &ZaloClient::conversationHitsReady);
        client.requestConversationHits(QStringLiteral("Fixture line 12"));
        QTRY_COMPARE(hitsSpy.count(), 1);
        const QVariantList hits = hitsSpy.takeFirst().at(0).toList();
        QVERIFY(hits.size() >= 2);
        for (int i = 1; i < hits.size(); ++i)
            QVERIFY(hits.at(i - 1).toMap().value("ts").toLongLong() <= hits.at(i).toMap().value("ts").toLongLong());
        for (const QVariant& v : hits) {
            const QVariantMap hit = v.toMap();
            QVERIFY(hit.value("text").toString().contains(QStringLiteral("12")));
            QVERIFY(!hit.value("senderName").toString().isEmpty());
        }
        QMetaObject::invokeMethod(chatArea, "openSearch");
        auto* searchInput = window->findChild<QQuickItem*>("inChatSearchInput");
        QVERIFY(searchInput != nullptr);
        searchInput->setProperty("text", QStringLiteral("Fixture line 12"));
        QTRY_COMPARE(hitsSpy.count(), 1);
        QTRY_COMPARE(chatArea->property("searchHits").toStringList().size(), int(hits.size()));
        auto* resultsButton = window->findChild<QQuickItem*>("searchResultsButton");
        QVERIFY(resultsButton != nullptr);
        QTRY_VERIFY(resultsButton->isVisible());
        TestSupport::waitForUiSettled(window, 300);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          resultsButton->mapToScene(QPointF(resultsButton->width() / 2, resultsButton->height() / 2)).toPoint());
        auto* resultsList = window->findChild<QQuickItem*>("searchResultsList");
        QTRY_VERIFY(resultsList != nullptr && resultsList->isVisible());
        QTRY_COMPARE(resultsList->property("count").toInt(), int(hits.size()));
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_chat_search_results.png"));
        const auto pressInBar = [&](qreal offset) {
            const QPointF middle(resultsButton->width() / 2 + offset, resultsButton->height() / 2);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, resultsButton->mapToScene(middle).toPoint());
            TestSupport::waitForUiSettled(window, 300);
        };
        pressInBar(0);
        QVERIFY(!resultsList->isVisible());
        pressInBar(0);
        QVERIFY(resultsList->isVisible());
        const int cursor = chatArea->property("searchCursor").toInt();
        pressInBar(-resultsButton->width() * 1.2);
        QVERIFY(chatArea->property("searchCursor").toInt() != cursor || hits.size() == 1);
        QVERIFY(resultsList->isVisible());
        const int last = int(hits.size()) - 1;
        QVERIFY(QMetaObject::invokeMethod(resultsList, "positionViewAtEnd"));
        QTest::qWait(100);
        QQuickItem* lastRow = nullptr;
        for (QQuickItem* child : resultsList->property("contentItem").value<QQuickItem*>()->childItems()) {
            if (child->property("index").toInt() == last && child->isVisible()) lastRow = child;
        }
        QVERIFY(lastRow != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          lastRow->mapToScene(QPointF(lastRow->width() / 2, lastRow->height() / 2)).toPoint());
        QTRY_VERIFY(!resultsList->isVisible());
        QCOMPARE(chatArea->property("searchCursor").toInt(), 0);
        QCOMPARE(chatArea->property("searchFocusId").toString(), hits.first().toMap().value("msgId").toString());
        QCOMPARE(chatArea->property("flashMsgId").toString(), hits.first().toMap().value("msgId").toString());
        QMetaObject::invokeMethod(chatArea, "closeSearch");
        auto flashOpacity = [window]() {
            qreal top = 0;
            QList<QQuickItem*> pending{window->contentItem()};
            while (!pending.isEmpty()) {
                QQuickItem* item = pending.takeLast();
                if (item->objectName() == QLatin1String("messageFlash") && item->isVisible()) top = qMax(top, item->opacity());
                pending.append(item->childItems());
            }
            return top;
        };
        QTRY_COMPARE_WITH_TIMEOUT(flashOpacity(), qreal(0), 3000);
        const QString globalId = hits.at(hits.size() / 2).toMap().value("msgId").toString();
        client.openMessageFromSearch(QStringLiteral("u-scroll"), globalId);
        QTRY_COMPARE(chatArea->property("foundMsgId").toString(), globalId);
        QCOMPARE(chatArea->property("flashMsgId").toString(), globalId);
        QTRY_VERIFY_WITH_TIMEOUT(flashOpacity() > 0.3, 2000);
        QTRY_COMPARE_WITH_TIMEOUT(flashOpacity(), qreal(0), 3000);
        QTRY_VERIFY(chatArea->property("flashMsgId").toString().isEmpty());
        QCOMPARE(chatArea->property("foundMsgId").toString(), globalId);
        QMetaObject::invokeMethod(chatArea, "openSearch");
        QVERIFY(chatArea->property("foundMsgId").toString().isEmpty());
        QMetaObject::invokeMethod(chatArea, "closeSearch");
    }

    void testConversationSwitchKeepsNewestMessage() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.settings()->setComposerToolsOnTop(true);
        client.setLoggedInForTesting(true);
        const qint64 base = QDateTime::currentMSecsSinceEpoch() - 200LL * 60000;
        const auto threadMessages = [base](int firstId, const QString& peer, int page = 0) {
            QJsonArray msgs;
            for (int i = 0; i < 120; ++i) {
                const bool mine = i % 3 == 0;
                const QString id = QString::number(firstId + i);
                const QJsonValue content = QString::fromUtf8("Fixture line %1 ").arg(i).repeated(1 + (i * 7) % 9);
                msgs.append(QJsonObject{{"msgId", id}, {"cliMsgId", id},
                                        {"uidFrom", mine ? QStringLiteral("0") : peer},
                                        {"idTo", mine ? peer : QStringLiteral("u-me")}, {"msgType", "webchat"},
                                        {"content", content}, {"ts", QString::number(base + qint64(i + page * 120) * 60000)}});
            }
            return msgs;
        };
        auto* session = client.apiClient()->session();
        client.setUserForTesting("u-left", "Fixture Left", "");
        client.setUserForTesting("u-right", "Fixture Right", "");
        emit session->messagesReceived(threadMessages(61000, QStringLiteral("u-left")), false, true);
        emit session->messagesReceived(threadMessages(62000, QStringLiteral("u-right")), false, true);
        client.selectConversation("u-left", "Fixture Left", "");
        client.setMyUidForTesting("u-me");

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 600);
        auto* list = window->findChild<QQuickItem*>("messageList");
        QVERIFY(list != nullptr);
        const auto atEnd = [list]() { return list->property("atYEnd").toBool(); };
        const auto scrollAway = [list]() { list->setProperty("contentY", list->property("contentY").toDouble() - 300); };
        QTRY_VERIFY(atEnd());

        scrollAway();
        QVERIFY(!list->property("stickToBottom").toBool());
        QTest::qWait(1200);
        QMetaObject::invokeMethod(list, "scrollToEnd");
        QTRY_VERIFY(atEnd());
        client.selectConversation("u-right", "Fixture Right", "");
        QTRY_VERIFY(atEnd());
        scrollAway();
        QVERIFY(!list->property("stickToBottom").toBool());
        QTest::qWait(1200);

        client.selectConversation("u-left", "Fixture Left", "");
        QTRY_VERIFY2(atEnd(), "a conversation left at the newest message must reopen at the newest message");
        QVERIFY(list->property("stickToBottom").toBool());

        auto* chatArea = window->findChild<QQuickItem*>("chatArea");
        QVERIFY(chatArea != nullptr);
        QMetaObject::invokeMethod(chatArea, "revealAndFlash", Q_ARG(int, 3), Q_ARG(QString, QStringLiteral("61003")));
        QTest::qWait(1500);
        QVERIFY(!list->property("stickToBottom").toBool());
        emit session->messagesReceived(threadMessages(60000, QStringLiteral("u-left"), -1), false, true);
        QTRY_COMPARE(client.messageModel()->rowCount(), 240);
        QTest::qWait(1000);
        int frames = 0;
        const auto counter = connect(window, &QQuickWindow::frameSwapped, window, [&frames]() { ++frames; });
        QTest::qWait(1000);
        disconnect(counter);
        QVERIFY2(frames <= 6, qPrintable(QStringLiteral("an idle chat rendered %1 frames in one second").arg(frames)));
    }

    void testPartialRepaintMatchesFullRepaint() {
        if (qgetenv("QSG_SOFTWARE_RENDERER_FORCE_PARTIAL_UPDATES") != "1")
            QSKIP("runs as test_system_partial_repaint at a fractional scale");
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        const qint64 base = QDateTime::currentMSecsSinceEpoch() - 200LL * 60000;
        const auto line = [base](int id, const QString& peer, bool mine) {
            const QString msgId = QString::number(id);
            const QJsonValue content = QString::fromUtf8("Fixture line %1 ").arg(id).repeated(1 + (id * 7) % 6);
            return QJsonObject{{"msgId", msgId}, {"cliMsgId", msgId},
                               {"uidFrom", mine ? QStringLiteral("0") : peer},
                               {"idTo", mine ? peer : QStringLiteral("u-me")}, {"msgType", "webchat"},
                               {"content", content}, {"ts", QString::number(base + qint64(id - 71000) * 60000)}};
        };
        auto* session = client.apiClient()->session();
        client.setUserForTesting("u-left", "Fixture Left", "");
        client.setUserForTesting("u-right", "Fixture Right", "");
        QJsonArray left;
        QJsonArray right;
        for (int i = 0; i < 40; ++i) {
            left.append(line(71000 + i, QStringLiteral("u-left"), i % 3 == 0));
            right.append(line(71100 + i, QStringLiteral("u-right"), i % 4 == 0));
        }
        emit session->messagesReceived(left, false, true);
        emit session->messagesReceived(right, false, true);
        client.selectConversation("u-left", "Fixture Left", "");
        client.setMyUidForTesting("u-me");

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 600);
        const qreal dpr = window->effectiveDevicePixelRatio();
        QVERIFY2(!qFuzzyIsNull(dpr - qFloor(dpr)), "the scale must be fractional");
        auto* list = window->findChild<QQuickItem*>("messageList");
        QVERIFY(list != nullptr);

        const auto staleAfter = [window](const char* step) {
            QTest::qWait(350);
            window->contentItem()->forceActiveFocus();
            QTest::qWait(100);
            const QImage incremental = window->grabWindow().convertToFormat(QImage::Format_RGB32);
            Zalos::Core::Paint::requestFullRepaint(window);
            const QImage full = window->grabWindow().convertToFormat(QImage::Format_RGB32);
            if (incremental.size() != full.size()) return QStringLiteral("%1: size changed").arg(QLatin1String(step));
            QRect stale;
            for (int y = 0; y < full.height(); ++y) {
                const auto* a = reinterpret_cast<const QRgb*>(incremental.constScanLine(y));
                const auto* b = reinterpret_cast<const QRgb*>(full.constScanLine(y));
                for (int x = 0; x < full.width(); ++x) {
                    if (a[x] != b[x]) stale |= QRect(x, y, 1, 1);
                }
            }
            if (stale.isNull()) return QString();
            incremental.save(QStringLiteral("%1/partial_%2.png").arg(QStringLiteral(ZALOS_BUILD_DIR), QLatin1String(step)));
            full.save(QStringLiteral("%1/full_%2.png").arg(QStringLiteral(ZALOS_BUILD_DIR), QLatin1String(step)));
            return QStringLiteral("%1: stale pixels in %2,%3 %4x%5").arg(QLatin1String(step))
                .arg(stale.x()).arg(stale.y()).arg(stale.width()).arg(stale.height());
        };
        QVERIFY(!window->grabWindow().isNull());

        for (int y = 90; y < 760; y += 47) QTest::mouseMove(window, QPoint(180 + y % 60, y));
        for (int y = 90; y < 700; y += 61) QTest::mouseMove(window, QPoint(560 + y % 300, y));
        QTest::mouseMove(window, QPoint(640, 30));
        QString stale = staleAfter("hover");
        QVERIFY2(stale.isEmpty(), qPrintable(stale));

        for (int i = 0; i < 8; ++i) {
            list->setProperty("contentY", list->property("contentY").toDouble() - 37.0 - i * 3);
            window->grabWindow();
        }
        stale = staleAfter("scroll");
        QVERIFY2(stale.isEmpty(), qPrintable(stale));

        const auto visibleRows = [&]() {
            QList<QQuickItem*> rows;
            const QRectF view(list->mapToScene(QPointF(0, 0)), list->size());
            for (QQuickItem* child : list->property("contentItem").value<QQuickItem*>()->childItems()) {
                if (child->property("msgId").toString().isEmpty() || !child->isVisible()) continue;
                const QRectF box = child->mapRectToScene(child->boundingRect());
                if (box.top() >= view.top() + 40.0 && box.bottom() <= view.bottom() - 40.0) rows.append(child);
            }
            return rows;
        };
        QQuickItem* peerPick = nullptr;
        QQuickItem* ownPick = nullptr;
        for (QQuickItem* row : visibleRows()) {
            if (!peerPick && !row->property("isMine").toBool()) peerPick = row;
            else if (!ownPick && row->property("isMine").toBool()) ownPick = row;
        }
        QVERIFY(peerPick != nullptr && ownPick != nullptr);
        const auto clickRow = [window](QQuickItem* row, Qt::KeyboardModifiers mods) {
            const QPoint pt = row->mapToScene(QPointF(row->width() / 2.0, qMin(20.0, row->height() / 2.0))).toPoint();
            QTest::mouseClick(window, Qt::LeftButton, mods, pt);
        };
        clickRow(peerPick, Qt::ControlModifier);
        QTRY_VERIFY_WITH_TIMEOUT(findVisible(window->contentItem(), QStringLiteral("selectionCancelButton")) != nullptr, 5000);
        clickRow(ownPick, Qt::NoModifier);
        window->grabWindow();
        QQuickItem* cancelBtn = findVisible(window->contentItem(), QStringLiteral("selectionCancelButton"));
        QVERIFY(cancelBtn != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          cancelBtn->mapToScene(QPointF(cancelBtn->width() / 2.0, cancelBtn->height() / 2.0)).toPoint());
        QTest::mouseMove(window, QPoint(640, 30));
        stale = staleAfter("selection_cancel");
        QVERIFY2(stale.isEmpty(), qPrintable(stale));

        client.openSettings(QStringLiteral("general"));
        QTest::qWait(400);
        window->grabWindow();
        client.ui()->setProperty("showSettingsModal", false);
        stale = staleAfter("popup");
        QVERIFY2(stale.isEmpty(), qPrintable(stale));

        client.selectConversation("u-right", "Fixture Right", "");
        QTest::qWait(300);
        window->grabWindow();
        emit session->messagesReceived(QJsonArray{line(71200, QStringLiteral("u-right"), false)}, false, false);
        stale = staleAfter("switch");
        QVERIFY2(stale.isEmpty(), qPrintable(stale));

        namespace ScenePaint = Zalos::Core::Paint::ScenePaint;
        QQuickWindow glyphWin;
        glyphWin.setColor(QColor(QStringLiteral("#083551")));
        glyphWin.resize(300, 260);
        struct GlyphProbeItem : QQuickItem {
            QFont font;
            GlyphProbeItem() { setFlag(ItemHasContents, true); }
            QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) override {
                delete oldNode;
                auto* root = new QSGNode;
                Zalos::Core::Paint::ScenePaint::TextLine textLine(QStringLiteral("17:38 21:41 15:24 15:56"), font);
                Zalos::Core::Paint::ScenePaint::addText(root, window(), textLine, QPointF(0.0, 0.0), QColor(QStringLiteral("#9fabbc")));
                return root;
            }
        };
        QList<GlyphProbeItem*> probes;
        const QFont probeFont = ScenePaint::uiFont(15);
        for (int i = 0; i < 8; ++i) {
            auto* probe = new GlyphProbeItem;
            probe->font = probeFont;
            probe->setParentItem(glyphWin.contentItem());
            probe->setPosition(QPointF(10.0, 10.0 + i * 21.0));
            probe->setSize(QSizeF(280.0, 22.0));
            probes.append(probe);
        }
        glyphWin.show();
        QVERIFY(QTest::qWaitForWindowExposed(&glyphWin));
        const QImage glyphImg = glyphWin.grabWindow().convertToFormat(QImage::Format_RGB32);
        const QRgb glyphBg = glyphImg.pixel(0, 0);
        QList<int> bandHeights;
        for (int y = 0; y < glyphImg.height();) {
            bool any = false;
            for (int x = 0; x < glyphImg.width(); ++x) {
                if (glyphImg.pixel(x, y) != glyphBg) { any = true; break; }
            }
            if (!any) { ++y; continue; }
            const int y0 = y;
            while (y < glyphImg.height()) {
                bool rowHasInk = false;
                for (int x = 0; x < glyphImg.width(); ++x) {
                    if (glyphImg.pixel(x, y) != glyphBg) { rowHasInk = true; break; }
                }
                if (!rowHasInk) break;
                ++y;
            }
            bandHeights.append(y - y0);
        }
        qDeleteAll(probes);
        QCOMPARE(bandHeights.size(), 8);
        const auto [minIt, maxIt] = std::minmax_element(bandHeights.cbegin(), bandHeights.cend());
        QVERIFY2(*minIt == *maxIt,
                 qPrintable(QStringLiteral("glyph rows clipped across fractional y offsets: min=%1 max=%2").arg(*minIt).arg(*maxIt)));
    }

    void testChatBackgroundModes() {
        {
            QSettings settings;
            settings.remove("settings/chatBackgroundMode");
            settings.remove("settings/chatBackgroundImage");
            settings.remove("settings/useAvatarAsChatBackground");
            settings.setValue("settings/chatBackgroundMode", "background");
        }
        ZaloClient client;
        QCOMPARE(client.settings()->chatBackgroundMode(), QString("none"));
        QCOMPARE(client.currentConversationBackground(), QString());

        QCOMPARE(UserProfile::backgroundOf({{"cover", "https://x/cover.jpg"},
                                           {"bgavatar", "https://x/bg.jpg"}}),
                 QString("https://x/cover.jpg"));
        QCOMPARE(UserProfile::backgroundOf({{"avatar", "https://x/av.jpg"},
                                           {"bgavatar", "https://x/bg.jpg"}}),
                 QString("https://x/bg.jpg"));
        QCOMPARE(UserProfile::backgroundOf({{"avt", "https://x/avt.jpg"},
                                           {"fullAvt", "https://x/full.jpg"}}),
                 QString("https://x/full.jpg"));
        QCOMPARE(UserProfile::backgroundOf({{"avatar", "https://x/av.jpg"}}),
                 QString("https://cover-talk.zadn.vn/default"));

        QSignalSpy bgSpy(&client, &ZaloClient::currentConversationBackgroundChanged);
        client.setGroupForTesting("grp-1", "Nh\u1ed3m th\u1eed", "https://x/group_av.jpg");
        client.setUserForTesting("u-peer-2", "B\u1ea1n th\u1eed", "https://x/peer2_av.jpg");
        client.selectConversation("grp-1", "Nh\u1ee9m th\u1eed", "https://x/group_av.jpg");
        QCOMPARE(client.currentConversationBackground(), QString());
        const int spyBeforeMode = bgSpy.count();
        client.settings()->setChatBackgroundMode("avatar");
        QCOMPARE(client.settings()->chatBackgroundMode(), QString("avatar"));
        QCOMPARE(client.currentConversationBackground(), QString("https://x/group_av.jpg"));
        QCOMPARE(bgSpy.count(), spyBeforeMode + 1);

        client.selectConversation("u-peer-2", QString(), QString());
        QCOMPARE(client.currentConversationBackground(), QString("https://x/peer2_av.jpg"));
        QCOMPARE(bgSpy.count(), spyBeforeMode + 2);

        client.openWelcomeScreen();
        QCOMPARE(client.currentConversationBackground(), QString());
        QCOMPARE(bgSpy.count(), spyBeforeMode + 3);

        client.selectConversation("grp-1", "Nh\u1ee9m th\u1eed", "https://x/group_av.jpg");
        QCOMPARE(client.currentConversationBackground(), QString("https://x/group_av.jpg"));
        QCOMPARE(bgSpy.count(), spyBeforeMode + 4);

        client.settings()->setChatBackgroundMode("wallpaper");
        QCOMPARE(client.settings()->chatBackgroundMode(), QString("none"));
        QCOMPARE(client.currentConversationBackground(), QString());

        QTemporaryFile source;
        source.setFileTemplate(QDir::tempPath() + QStringLiteral("/zalos_bg_XXXXXX.png"));
        QVERIFY(source.open());
        source.write("fake-image-bytes");
        source.flush();

        client.settings()->setChatBackgroundImage(QUrl::fromLocalFile(source.fileName()).toString());
        QCOMPARE(client.settings()->chatBackgroundMode(), QString("custom"));
        QVERIFY(!client.settings()->chatBackgroundImage().isEmpty());
        QVERIFY(QFileInfo::exists(client.settings()->chatBackgroundImage()));
        QVERIFY(client.currentConversationBackground().startsWith(QStringLiteral("file://")));
        const QString firstCopy = client.settings()->chatBackgroundImage();
        const QString firstUrl = client.currentConversationBackground();
        QTest::qWait(2);
        client.settings()->setChatBackgroundImage(QUrl::fromLocalFile(source.fileName()).toString());
        QVERIFY(client.currentConversationBackground() != firstUrl);
        QVERIFY(!QFileInfo::exists(firstCopy));
        QVERIFY(QFileInfo::exists(client.settings()->chatBackgroundImage()));

        client.settings()->clearChatBackgroundImage();
        QCOMPARE(client.settings()->chatBackgroundMode(), QString("none"));
        QVERIFY(client.settings()->chatBackgroundImage().isEmpty());
        QCOMPARE(client.currentConversationBackground(), QString());

        {
            QSettings legacySettings;
            legacySettings.setValue("settings/useAvatarAsChatBackground", true);
            legacySettings.setValue("settings/chatBackgroundMode", "none");
        }
        {
            ZaloClient clientNone;
            QCOMPARE(clientNone.settings()->chatBackgroundMode(), QString("none"));
            QSettings legacySettings;
            QVERIFY(!legacySettings.contains("settings/useAvatarAsChatBackground"));
        }

        QSettings settings;
        settings.remove("settings/chatBackgroundMode");
        settings.remove("settings/chatBackgroundImage");
        settings.remove("settings/useAvatarAsChatBackground");
    }

    void testIconProviderAntialiases() {
        Zalos::Core::Platform::IconImageProvider provider;
        const QString check = "M9 16.17L4.83 12l-1.42 1.41L9 19 21 7l-1.41-1.41z";
        QSize size;
        const QImage img = provider.requestImage(
            "f/" + QString::fromLatin1(QUrl::toPercentEncoding("#0068ff")) + "/check",
            &size, QSize(36, 36));
        QCOMPARE(size, QSize(36, 36));
        int opaque = 0, partial = 0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x) {
                const int a = qAlpha(img.pixel(x, y));
                if (a == 255) ++opaque;
                else if (a > 0) ++partial;
            }
        QVERIFY(opaque > 20);
        QVERIFY(partial > 10);
        QVERIFY(Zalos::Core::Platform::IconImageProvider::svgFor(false, QColor("#123456"), check).contains("stroke=\"#123456\""));
        Zalos::Core::Platform::IconImageProvider icons;
        auto painted = [&icons](const QString& id) {
            const QImage image = icons.requestImage(id, nullptr, QSize(24, 24));
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x)
                    if (image.pixelColor(x, y).alpha() > 0) return true;
            return false;
        };
        QVERIFY(painted(QStringLiteral("f/%23ffffff/share")));
        QVERIFY(painted(QStringLiteral("f/%23ffffff/add_to_group")));
        QVERIFY(painted(QStringLiteral("s/%23ffffff/zalos")));
        QVERIFY(!painted(QStringLiteral("f/%23ffffff/fixture_unknown")));
        QVERIFY(!provider.requestImage("f/x/", &size, QSize(16, 16)).isNull());
    }

    void testSettingsNavIconsAndLabelsAcrossScales() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 1040, 1000);
        const int origThemeMode = themeMgr.themeMode();
        themeMgr.setThemeMode(0);
        QCOMPARE(themeMgr.borderColor(), themeMgr.popupBorderColor());
        QVERIFY(themeMgr.dividerColor().alpha() <= 0x18);
        themeMgr.setThemeMode(origThemeMode);

        client.ui()->setProperty("showSettingsModal", true);

        QList<Paint::TileItem*> tabs;
        const auto collect = [&]() {
            QList<QQuickItem*> found;
            findVisual(window->contentItem(), QStringLiteral("settingsNavTab"), found);
            tabs.clear();
            for (QQuickItem* item : std::as_const(found)) tabs << qobject_cast<Paint::TileItem*>(item);
            return tabs.size() == 11 && !tabs.contains(nullptr);
        };
        const auto iconBox = [](const Paint::TileItem* tab) { return tab->layoutParts().icon; };
        const auto labelFits = [](Paint::TileItem* tab) {
            tab->ensurePolished();
            return !tab->text().isEmpty() && tab->layoutParts().text.right() <= tab->width() && tab->implicitWidth() <= tab->width() + 0.5;
        };
        QTRY_VERIFY_WITH_TIMEOUT(collect(), 2000);

        for (const int pct : {100, 150, 75, 125, 110, 90, 100}) {
            themeMgr.setInterfaceScalePercent(pct);
            const qreal expectedPx = std::round(16.0 * ThemeManager::scaleFactorForPercent(pct));
            QTRY_VERIFY_WITH_TIMEOUT(qAbs(iconBox(tabs.first()).width() - expectedPx) <= 1.0, 2000);
            QTest::qWait(20);

            QVERIFY(collect());

            for (Paint::TileItem* tab : std::as_const(tabs)) {
                const QRectF icon = iconBox(tab);
                QVERIFY2(qAbs(icon.width() - icon.height()) <= 0.5,
                         qPrintable(QStringLiteral("scale=%1 icon %2x%3 stretched").arg(pct).arg(icon.width()).arg(icon.height())));
                QVERIFY2(qAbs(icon.width() - expectedPx) <= 1.0,
                         qPrintable(QStringLiteral("scale=%1 icon width %2 != %3").arg(pct).arg(icon.width()).arg(expectedPx)));
                QVERIFY2(labelFits(tab), qPrintable(QStringLiteral("scale=%1 nav label '%2' truncated (w=%3, imp=%4)")
                                                        .arg(pct).arg(tab->text()).arg(tab->width()).arg(tab->implicitWidth())));
            }
        }

        QList<QQuickItem*> borders;
        QList<QQuickItem*> rails;
        findVisual(window->contentItem(), QStringLiteral("settingsDialogBorder"), borders);
        findVisual(window->contentItem(), QStringLiteral("settingsNavRail"), rails);
        QCOMPARE(borders.size(), 1);
        QCOMPARE(rails.size(), 1);
        QVERIFY(rails.first()->mapToItem(borders.first(), QPointF(0, 0)).x() >= 1.0);

        window->resize(800, 600);
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 800, 1000);
        themeMgr.setInterfaceScalePercent(150);
        const qreal px150 = std::round(16.0 * ThemeManager::scaleFactorForPercent(150));
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(iconBox(tabs.first()).width() - px150) <= 1.0, 2000);
        QTest::qWait(20);
        QVERIFY(collect());
        for (Paint::TileItem* tab : std::as_const(tabs))
            QVERIFY2(labelFits(tab), qPrintable(QStringLiteral("800px/150%% nav label '%1' truncated").arg(tab->text())));

        themeMgr.setInterfaceScalePercent(100);
        client.ui()->setProperty("showSettingsModal", false);
    }
};

int runChatRenderTests(int argc, char** argv, int shard, int shards) {
    static const QList<QByteArray> heavy{"testChatScrollbarDragIsNotPulledBack",
                                         "testConversationSwitchKeepsNewestMessage",
                                         "testSendingReturnsToNewestMessage"};
    return runShardedSuite<TestSystemChatRender>(argc, argv, shard, shards, heavy);
}

#include "test_system_chat_render.moc"
