#include <vector>
#include "models/zalo_icon_emoticons.h"
#include "core/base/image_failures.h"
#include "test_system_support.h"
#include "core/media/voice_playback.h"
#include "core/media/video_frame_image.h"
#include "core/platform/popup_placement.h"
#include "core/platform/z_overlay.h"
#include "core/platform/shortcut_map.h"
#include "core/platform/sound_engine.h"
#include "core/network/hidden_chats.h"
#include "core/sync/mobile_history_sync.h"
#include "core/models/conversation_model.h"
#include <QPainter>
#include "core/network/message_parse_helpers.h"
#include "core/platform/app_lock.h"
#include "core/network/app_preferences.h"
#include "core/platform/autostart.h"
#include "core/platform/avatar_image_provider.h"
#include "core/network/blocked_users.h"
#include "core/views/business_views.h"
#include "core/network/business_tools.h"
#ifdef ZALOS_PLATFORM_LINUX
#include "core/platform/linux/system_tray_dbus.h"
#endif
#include "core/network/message_parser.h"
#include "core/network/presence.h"
#include "core/network/server_settings.h"
#include "core/network/people_finder.h"
#include "core/network/group_admin.h"
#include "core/platform/icon_image_provider.h"
#include "core/network/label_manager.h"
#include "core/network/link_opener.h"
#include "core/network/linked_devices.h"
#include "test_support_loopback.h"
#include "core/models/message_search_model.h"
#include "core/models/rich_composer.h"
#include "core/platform/middle_autoscroll.h"
#include "core/platform/smooth_scroll.h"
#include "multimedia_support.h"
#include "core/network/pin_board.h"
#include <QDBusMetaType>
#include <QDBusVariant>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QPalette>
#include <QQuickImageProvider>
#include <QQuickImageResponse>
#include <QQuickTextureFactory>
#include <QStyleHints>
#include <QSvgRenderer>
#include "core/media/miniaudio_engine.h"
#include "core/media/z_media_player.h"
#include "core/media/z_video_frame.h"
#include "core/network/reaction_board.h"
#include "core/platform/render_profile.h"
#include "core/platform/screenshot_service.h"
#include "core/network/zalo_session.h"
#include "core/network/shared_media.h"
#include "core/media/software_video_item.h"
#include "core/paint/scene_paint.h"
#include "core/platform/sound_preview.h"
#include "core/platform/system_tray.h"
#include "core/platform/theme_manager.h"
#include "core/platform/tooltip_controller.h"
#include "core/platform/ui_state.h"
#include "core/views/confirm_actions.h"
#include "core/views/chat_pin_views.h"
#include "core/views/conversation_menu_model.h"
#include "core/views/message_menu_model.h"
#include "core/views/page_list.h"
#include "core/network/setting_entry.h"
#include "core/views/shell_menu_model.h"
#include "core/models/cloud_items_model.h"
#include "core/views/cloud_page.h"
#include "core/views/group_setting_rows.h"
#include <QAccessible>
#include "core/platform/wheel_boost.h"
#include "core/platform/wheel_zoom.h"
#include "core/platform/window_frame.h"
#include "core/network/zalo_api_client.h"
#include "test_settle.h"
#include "platform/text_utils.h"
#include "paint/avatar_item.h"
#include "paint/button_item.h"
#include "paint/icon_item.h"
#include "paint/label_folder_item.h"
#include "platform/window_state_keeper.h"
#include "paint/seek_bar_item.h"
#include "paint/tile_item.h"
#include <QQuickAsyncImageProvider>
#include <QTimer>
#include "paint/page_dots_item.h"
#include "paint/welcome_art_item.h"
#include "platform/input_activity.h"
#include "views/settings_views.h"

static QQuickItem* findVisualChild(QQuickItem* item, const QString& name) {
    if (item->objectName() == name) return item;
    for (QQuickItem* child : item->childItems())
        if (QQuickItem* found = findVisualChild(child, name)) return found;
    return nullptr;
}

static QQuickItem* welcomeSlideButton(QQuickWindow* window, int slot) {
    auto* discover = window->findChild<QQuickItem*>(QStringLiteral("welcomeDiscover"));
    if (!discover) return nullptr;
    return findVisualChild(discover, QStringLiteral("welcomeSlideButton%1").arg(slot));
}

class SlowAvatarResponse : public QQuickImageResponse {
public:
    SlowAvatarResponse() { QTimer::singleShot(300, this, [this] { emit finished(); }); }
    QQuickTextureFactory* textureFactory() const override {
        QImage image(64, 64, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::magenta);
        return QQuickTextureFactory::textureFactoryForImage(image);
    }
};

class SlowAvatarProvider : public QQuickAsyncImageProvider {
public:
    QQuickImageResponse* requestImageResponse(const QString&, const QSize&) override { return new SlowAvatarResponse; }
};

class TestSystemUi : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testStartupObjectCount() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(90);
        const auto restoreScale = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        QQmlApplicationEngine engine;
        prepareEngine(engine);
        const qint64 heapBefore = heapInUse();
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1040, 680);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        TestSupport::waitForUiSettled(window, 500);
        std::function<int(QQuickItem*)> visual = [&](QQuickItem* item) {
            int n = 1;
            for (QQuickItem* c : item->childItems()) n += visual(c);
            return n;
        };
        const int objects = int(window->findChildren<QObject*>().size());
        qInfo("[startup] visual items %d, QObjects %d, heap +%lld KiB", visual(window->contentItem()),
              objects, (heapInUse() - heapBefore) / 1024);
        QVERIFY2(objects < 2000, qPrintable(QStringLiteral("startup builds too many objects: %1").arg(objects)));

        auto* art = window->findChild<QQuickItem*>(QStringLiteral("welcomeIllustration"));
        QVERIFY(art != nullptr);
        QCOMPARE(art->childItems().size(), qsizetype(1));
        auto* splash = window->findChild<QObject*>(QStringLiteral("startupSplashLoader"));
        QVERIFY(splash != nullptr);
        QVERIFY(splash->property("item").value<QObject*>() == nullptr);
        for (const char* name : {"selectManyRow", "bulkExitRow", "muteSubMenu", "labelSubMenu", "bulkDeleteConfirm",
                                 "accountMenu", "snipMenu", "bizMenu", "labelFolderMenu", "labelRemoveConfirm",
                                 "undoRecallBar", "undoMessageDeleteBar", "undoDeleteBar", "friendRequestToast",
                                 "searchTabBar", "sidebarQuickLookupCard"})
            QVERIFY2(window->findChild<QObject*>(QLatin1String(name)) == nullptr, name);
    }

    void testWelcomeDotsAndButtonsAreDrawnOnce() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(90);
        const auto restoreScale = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QQuickItem* welcome = nullptr;
        QTRY_VERIFY((welcome = window->findChild<QQuickItem*>(QStringLiteral("welcomeArea"))) != nullptr);
        TestSupport::waitForUiSettled(window, 200);

        auto* dots = window->findChild<Paint::PageDotsItem*>(QStringLiteral("welcomeDots"));
        QVERIFY(dots != nullptr);
        QCOMPARE(dots->count(), welcome->property("totalSlides").toInt());
        QVERIFY(dots->childItems().isEmpty());
        const qreal step = (dots->width() + 8.0) / dots->count();
        const auto dotCenter = [&](int index) {
            return dots->mapToScene(QPointF(index * step + dots->height() / 2.0, dots->height() / 2.0)).toPoint();
        };
        for (const int slide : {4, 13, 0, 6}) {
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, dotCenter(slide));
            QCOMPARE(welcome->property("currentSlide").toInt(), slide);
            QCOMPARE(dots->current(), slide);
        }
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, dotCenter(2));
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, dotCenter(9));
        QCOMPARE(welcome->property("currentSlide").toInt(), 6);

        auto* flow = window->findChild<QQuickItem*>(QStringLiteral("welcomeDiscover"));
        QVERIFY(flow != nullptr);
        QCOMPARE(flow->childItems().size(), qsizetype(3));
        const auto shown = [&] {
            QList<QQuickItem*> items;
            for (QQuickItem* item : flow->childItems())
                if (item->isVisible()) items.append(item);
            return items;
        };
        QVERIFY(shown().isEmpty());
        const qreal emptyTop = flow->mapToScene({}).y();
        QVERIFY(flow->height() > 0.0);

        welcome->setProperty("currentSlide", 4);
        TestSupport::waitForUiSettled(window, 50);
        const QList<QQuickItem*> buttons = shown();
        QCOMPARE(buttons.size(), qsizetype(3));
        QCOMPARE(buttons.at(0)->y(), buttons.at(2)->y());
        QVERIFY2(qAbs(flow->mapToScene({}).y() - emptyTop) <= 20.0, qPrintable(QString::number(flow->mapToScene({}).y() - emptyTop)));
        const qreal left = buttons.at(0)->x();
        const qreal right = flow->width() - buttons.at(2)->x() - buttons.at(2)->width();
        QVERIFY2(qAbs(left - right) <= 2.0, qPrintable(QStringLiteral("%1 %2").arg(left).arg(right)));
    }

    void testFadedLayersStayInsideTheirItem() {
        ZaloClient client;
        ThemeManager themeMgr;
        themeMgr.setInterfaceScalePercent(90);
        const auto restoreScale = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        QQmlEngine engine;
        prepareEngine(engine);
        engine.addImageProvider(QStringLiteral("avatar"), new SlowAvatarProvider);
        QQmlComponent component(&engine);
        component.setData(
            "import QtQuick\n"
            "import Zalos\n"
            "Window {\n"
            "    width: 500; height: 460; visible: true; color: 'white'\n"
            "    PersonRowItem { objectName: 'row'; x: 220; y: 200; width: 240; height: 40; personName: 'Fixture'; title: 'Fixture' }\n"
            "    PersonRowItem { objectName: 'filled'; x: 220; y: 250; width: 240; height: 40; fillColor: 'yellow'; personName: 'Fixture'; title: 'Fixture' }\n"
            "    ZButton { objectName: 'button'; x: 220; y: 300; text: 'Fixture' }\n"
            "    ZIconButton { objectName: 'icon'; x: 340; y: 300; iconName: 'check' }\n"
            "    ZSwitch { objectName: 'switch'; x: 400; y: 300; onToggled: function(on: bool): void { checked = on; } }\n"
            "    ZAvatar { objectName: 'avatar'; x: 220; y: 360; size: 48; name: 'Fixture' }\n"
            "    ZMenuRow { objectName: 'menu'; x: 220; y: 415; width: 240; label: 'Fixture' }\n"
            "}\n", QUrl());
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(root, qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        TestSupport::waitForUiSettled(window, 200);
        auto* avatar = window->findChild<QQuickItem*>(QStringLiteral("avatar"));
        QVERIFY(avatar != nullptr);
        const auto strayPixels = [window] {
            const QImage shot = window->grabWindow().convertToFormat(QImage::Format_RGB32);
            const qreal dpr = window->effectiveDevicePixelRatio();
            int stray = 0;
            for (int y = 0; y < int(190 * dpr); ++y)
                for (int x = 0; x < shot.width(); ++x)
                    if ((shot.pixel(x, y) & 0xFFFFFF) != 0xFFFFFF) ++stray;
            return stray;
        };
        QCOMPARE(strayPixels(), 0);
        for (const char* name : {"row", "filled", "button", "icon", "menu", "switch"}) {
            auto* item = window->findChild<QQuickItem*>(QLatin1String(name));
            QVERIFY2(item != nullptr, name);
            const QRect area = item->mapRectToScene(item->boundingRect()).toRect();
            const auto look = [&] {
                const QImage shot = window->grabWindow();
                const qreal dpr = window->effectiveDevicePixelRatio();
                return shot.copy(QRectF(area.topLeft() * dpr, QSizeF(area.size()) * dpr).toRect());
            };
            QTest::mouseMove(window, QPoint(490, 450));
            QTest::qWait(200);
            const QImage before = look();
            QTest::mouseMove(window, area.center());
            if (QLatin1String(name) == QLatin1String("switch")) QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, area.center());
            QTest::qWait(300);
            QVERIFY2(look() != before, name);
            QVERIFY2(strayPixels() == 0, name);
            if (QLatin1String(name) == QLatin1String("switch")) continue;
            QTest::mouseMove(window, QPoint(490, 450));
            QTRY_VERIFY2(look() == before, name);
        }
        avatar->setProperty("avatarUrl", QStringLiteral("https://example.com/fixture.png"));
        const QPoint middle = avatar->mapToScene(QPointF(24, 24)).toPoint();
        QTRY_COMPARE(window->grabWindow().pixelColor(middle * window->devicePixelRatio()), QColor(Qt::magenta));
        QCOMPARE(strayPixels(), 0);
    }

    void testSettingsTargetSplitsTabAndSection() {
        Zalos::Core::Platform::UiState ui;
        ui.showSettings(QStringLiteral("data:backup"));
        QCOMPARE(ui.settingsInitialTab(), QStringLiteral("data"));
        QCOMPARE(ui.settingsInitialSection(), QStringLiteral("backup"));
        ui.showSettings(QStringLiteral("chat"));
        QCOMPARE(ui.settingsInitialTab(), QStringLiteral("chat"));
        QCOMPARE(ui.settingsInitialSection(), QString());
        ui.showSettings(QString());
        QCOMPARE(ui.settingsInitialTab(), QStringLiteral("appearance"));
        QCOMPARE(ui.settingsInitialSection(), QString());
    }

    void testLabelFolderLooksTheSameAtEverySize() {
        ThemeManager themeMgr;
        themeMgr.setInterfaceScalePercent(90);
        const auto restoreScale = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        const int savedMode = themeMgr.themeMode();
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent component(&engine);
        component.setData(R"(import QtQuick
import Zalos
Window {
    width: 200; height: 120; visible: true; color: "white"
    property int menus: 0
    property int clicks: 0
    id: host
    LabelFolderItem { objectName: "rail"; x: 20; y: 20; dotColor: Qt.rgba(0.9, 0.28, 0.3, 1); initials: "FX"; count: 120; onClicked: ++host.clicks; onMenuRequested: ++host.menus }
    LabelFolderItem { objectName: "preview"; x: 100; y: 20; size: 22; enabled: false; dotColor: Qt.rgba(0.9, 0.28, 0.3, 1); initials: "FX"; count: 3 }
})", QUrl());
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(root, qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* rail = window->findChild<Paint::LabelFolderItem*>(QStringLiteral("rail"));
        auto* preview = window->findChild<Paint::LabelFolderItem*>(QStringLiteral("preview"));
        QVERIFY(rail != nullptr && preview != nullptr);
        QCOMPARE(rail->width(), 44.0);
        QCOMPARE(preview->width(), 22.0);
        QVERIFY(rail->childItems().isEmpty());

        for (const int mode : {0, 1}) {
            themeMgr.setThemeMode(mode);
            for (const char* style : {"classic", "squircle", "outline", "glass"}) {
                for (const bool active : {false, true}) {
                    for (auto* item : {rail, preview}) {
                        item->setStyle(QString::fromLatin1(style));
                        item->setActive(active);
                    }
                    QCOMPARE(preview->discColor(), rail->discColor());
                    QCOMPARE(preview->ringColor(), rail->ringColor());
                    QCOMPARE(preview->inkColor(), rail->inkColor());
                }
            }
            rail->setStyle(QStringLiteral("classic"));
            rail->setActive(false);
            QCOMPARE(rail->discColor().alpha(), themeMgr.isDarkMode() ? 0 : 255);
        }

        const QPoint middle = rail->mapToScene(QPointF(22, 22)).toPoint();
        QTest::mouseMove(window, middle);
        QTRY_VERIFY(rail->hovered());
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, middle);
        QCOMPARE(root->property("menus").toInt(), 1);
        QCOMPARE(root->property("clicks").toInt(), 0);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, middle);
        QCOMPARE(root->property("menus").toInt(), 1);
        QCOMPARE(root->property("clicks").toInt(), 1);
        themeMgr.setThemeMode(savedMode);
    }

    void testCenteredFlowWrapsRows() {
        QQmlEngine engine;
        engine.addImportPath(QStringLiteral("qrc:/"));
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        QQmlComponent component(&engine);
        component.setData("import QtQuick\nimport Zalos\nWindow { width: 400; height: 300; visible: true\n"
                          "CenteredFlowItem { objectName: \"flow\"; width: 330; spacing: 10\n"
                          "Item { width: 100; height: 20 } Item { width: 80; height: 30 } Item { width: 60; height: 20 } } }", QUrl());
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(root, qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* flow = window->findChild<QQuickItem*>(QStringLiteral("flow"));
        QVERIFY(flow != nullptr);
        const QList<QQuickItem*> parts = flow->childItems();
        QCOMPARE(parts.size(), qsizetype(3));
        QTRY_COMPARE(parts.at(2)->position(), QPointF(235, 0));
        QCOMPARE(parts.at(0)->position(), QPointF(35, 0));
        QCOMPARE(parts.at(1)->position(), QPointF(145, 0));
        QCOMPARE(flow->implicitWidth(), 260.0);
        QCOMPARE(flow->implicitHeight(), 30.0);

        flow->setWidth(200);
        QTRY_COMPARE(parts.at(2)->position(), QPointF(70, 40));
        QCOMPARE(parts.at(0)->position(), QPointF(5, 0));
        QCOMPARE(flow->implicitWidth(), 260.0);
        QCOMPARE(flow->implicitHeight(), 60.0);

        flow->setWidth(100);
        QTRY_COMPARE(parts.at(2)->position(), QPointF(20, 70));
        QCOMPARE(parts.at(1)->position(), QPointF(10, 30));

        parts.at(1)->setVisible(false);
        QTRY_COMPARE(parts.at(2)->position(), QPointF(20, 30));
        QCOMPARE(flow->implicitHeight(), 50.0);
        flow->setVisible(false);
        flow->setVisible(true);
        parts.at(1)->setVisible(true);
        QTRY_COMPARE(flow->implicitHeight(), 90.0);
    }

    void testFriendRequestToastIsBuiltOnDemand() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine);
        QVERIFY(window != nullptr);
        const auto toast = [window] { return window->findChild<QQuickItem*>(QStringLiteral("friendRequestToast")); };
        QVERIFY(toast() == nullptr);

        emit client.friendRequestArrived(QStringLiteral("u-fr-a"), QStringLiteral("Fixture A"), QString(), QStringLiteral("fixture hello"));
        QVERIFY(toast() != nullptr && toast()->isVisible());
        QCOMPARE(toast()->property("senderName").toString(), QStringLiteral("Fixture A"));
        QCOMPARE(toast()->property("requestMessage").toString(), QStringLiteral("fixture hello"));
        QTest::qWait(50);
        const QRectF frame = toast()->mapRectToScene(toast()->boundingRect());
        QVERIFY(frame.width() > 0 && frame.height() > 0 && frame.right() < window->width());

        emit client.friendRequestArrived(QStringLiteral("u-fr-b"), QStringLiteral("Fixture B"), QString(), QString());
        QCOMPARE(window->findChildren<QQuickItem*>(QStringLiteral("friendRequestToast")).size(), qsizetype(1));
        QCOMPARE(toast()->property("senderName").toString(), QStringLiteral("Fixture B"));

        auto* view = window->findChild<QQuickItem*>(QStringLiteral("friendToastViewButton"));
        QVERIFY(view != nullptr);
        QMetaObject::invokeMethod(view, "click");
        QCOMPARE(client.currentNavigationTab(), QStringLiteral("contacts"));
        QTRY_VERIFY(toast() == nullptr);
    }

    void testOpenChatObjectCount() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(90);
        const auto restoreScale = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        TestSupport::waitForUiSettled(window, 500);
        const auto total = [window] { return int(window->findChildren<QObject*>().size()); };
        int before = total();
        client.selectConversation(QStringLiteral("u-gallery"), QStringLiteral("Fixture Gallery"), QString());
        TestSupport::waitForUiSettled(window, 800);
        const int chat = total() - before;
        before = total();
        client.ui()->setShowConversationInfo(true);
        TestSupport::waitForUiSettled(window, 800);
        const int info = total() - before;
        qInfo("[objects] open chat +%d, open info panel +%d", chat, info);
        QVERIFY2(chat > 150 && info > 150, qPrintable(QStringLiteral("chat or info panel was not built: %1, %2").arg(chat).arg(info)));
        QVERIFY2(chat < 1000, qPrintable(QStringLiteral("opening a chat builds too many objects: %1").arg(chat)));
        QVERIFY2(info < 500, qPrintable(QStringLiteral("the info panel builds too many objects: %1").arg(info)));
        client.ui()->setShowConversationInfo(false);
    }

    void testKdeGlobalsThemeParsing() {
        using Zalos::Core::Platform::ThemeManager;
        bool known = true;
        const QByteArray dark =
            "[ColorEffects:Disabled]\nColor=56,56,56\n\n[Colors:Window]\nBackgroundAlternate=49,54,59\n"
            "BackgroundNormal=32,35,38\nForegroundNormal=252,252,252\n\n[General]\nAccentColor=61,174,233\n"
            "ColorScheme=BreezeDark\nfont=Noto Sans,10,-1,5,400,0,0,0,0,0\n";
        QVERIFY(ThemeManager::kdeDarkFromGlobals(dark, &known));
        QVERIFY(known);
        QCOMPARE(ThemeManager::kdeAccentFromGlobals(dark), QColor(61, 174, 233));

        const QByteArray light = "[Colors:Window]\nBackgroundNormal=239,240,241\n[General]\nColorScheme=BreezeDark\n";
        QVERIFY(!ThemeManager::kdeDarkFromGlobals(light, &known));
        QVERIFY(known);

        QVERIFY(ThemeManager::kdeDarkFromGlobals("[General]\nColorScheme=BreezeDark\n", &known));
        QVERIFY(known);
        QVERIFY(ThemeManager::kdeDarkFromGlobals("[KDE]\nLookAndFeelPackage=org.kde.breezedark.desktop\n", &known));
        QVERIFY(known);
        QVERIFY(!ThemeManager::kdeDarkFromGlobals("[General]\nColorScheme=BreezeLight\n", &known));
        QVERIFY(known);

        QVERIFY(!ThemeManager::kdeDarkFromGlobals("[Colors:View]\nBackgroundNormal=0,0,0\n", &known));
        QVERIFY(!known);
        QVERIFY(!ThemeManager::kdeAccentFromGlobals("[General]\nAccentColor=bad\n").isValid());
        QVERIFY(!ThemeManager::kdeAccentFromGlobals("").isValid());
        QCOMPARE(ThemeManager::kdeAccentFromGlobals("[Colors:Selection]\nBackgroundNormal=61,174,233\n"), QColor(61, 174, 233));
        QCOMPARE(ThemeManager::kdeAccentFromGlobals("[General]\nAccentColor=10,20,30\n[Colors:Selection]\nBackgroundNormal=61,174,233\n"),
                 QColor(10, 20, 30));
        QCOMPARE(ThemeManager::kdeAccentFromGlobals("[General]\nAccentColor=bad\n[Colors:Selection]\nBackgroundNormal=61,174,233\n"),
                 QColor(61, 174, 233));
    }

    void testPortalAndGtkThemeParsing() {
        using Zalos::Core::Platform::ThemeManager;
        bool known = false;

        QVERIFY(ThemeManager::portalColorSchemeFromVariant(QVariant(uint(1)), &known));
        QVERIFY(known);
        QVERIFY(!ThemeManager::portalColorSchemeFromVariant(QVariant(uint(2)), &known));
        QVERIFY(known);
        QVERIFY(!ThemeManager::portalColorSchemeFromVariant(QVariant(uint(0)), &known));
        QVERIFY(!known);

        const QVariant nestedDark = QVariant::fromValue(QDBusVariant(QVariant::fromValue(QDBusVariant(QVariant(uint(1))))));
        QVERIFY(ThemeManager::portalColorSchemeFromVariant(nestedDark, &known));
        QVERIFY(known);

        QVERIFY(ThemeManager::portalColorSchemeFromVariant(QStringLiteral("prefer-dark"), &known));
        QVERIFY(known);
        QVERIFY(!ThemeManager::portalColorSchemeFromVariant(QStringLiteral("default"), &known));
        QVERIFY(known);
        QVERIFY(!ThemeManager::portalColorSchemeFromVariant(QStringLiteral("prefer-light"), &known));
        QVERIFY(known);
        QVERIFY(!ThemeManager::portalColorSchemeFromVariant(QVariant(), &known));
        QVERIFY(!known);

        const QColor portalAccent = ThemeManager::portalAccentFromVariant(
            QVariant::fromValue(QDBusVariant(QVariantList{0.2, 0.4, 0.8})));
        QVERIFY(portalAccent.isValid());
        QCOMPARE(portalAccent.red(), qRound(0.2 * 255.0));
        QCOMPARE(portalAccent.blue(), qRound(0.8 * 255.0));
        QVERIFY(!ThemeManager::portalAccentFromVariant(QVariantList{1.2, 0.4, 0.8}).isValid());
        QVERIFY(!ThemeManager::portalAccentFromVariant(QVariantList{-0.1, 0.4, 0.8}).isValid());
        QVERIFY(!ThemeManager::portalAccentFromVariant(QVariantList{qQNaN(), 0.4, 0.8}).isValid());

        QVERIFY(ThemeManager::gtkDarkFromSettingsIni("[Settings]\ngtk-application-prefer-dark-theme=1\n", &known));
        QVERIFY(known);
        QVERIFY(ThemeManager::gtkDarkFromSettingsIni("[Settings]\ngtk-application-prefer-dark-theme=true\n", &known));
        QVERIFY(known);
        QVERIFY(ThemeManager::gtkDarkFromSettingsIni("[Settings]\ngtk-theme-name=Adwaita-dark\n", &known));
        QVERIFY(known);
        QVERIFY(!ThemeManager::gtkDarkFromSettingsIni(
            "[Settings]\ngtk-application-prefer-dark-theme=0\ngtk-theme-name=Adwaita\n", &known));
        QVERIFY(known);
        QVERIFY(!ThemeManager::gtkDarkFromSettingsIni("", &known));
        QVERIFY(!known);

        const QPalette original = QGuiApplication::palette();
        QPalette lightDefault;
        lightDefault.setColor(QPalette::Window, QColor("#efefef"));
        lightDefault.setColor(QPalette::Base, QColor("#ffffff"));
        lightDefault.setColor(QPalette::WindowText, QColor("#111111"));
        QGuiApplication::setPalette(lightDefault);
        {
            ThemeManager theme;
            theme.setThemeMode(ThemeManager::SystemTheme);
            theme.setDarkMode(true);
            QVERIFY(theme.isDarkMode());
            QCOMPARE(theme.backgroundColor(), QColor("#22262B"));
            QCOMPARE(theme.chatBackgroundColor(), QColor("#16191D"));
            QCOMPARE(theme.textColor(), QColor("#E8ECEF"));
        }
        QGuiApplication::setPalette(original);
    }

    void testQmlEngineStartup() {
        QQmlApplicationEngine engine;
        prepareEngine(engine);

        auto themeManager = new ThemeManager(&engine);
        themeManager->setInterfaceScalePercent(90);
        const auto restoreScale = qScopeGuard([themeManager] { themeManager->setInterfaceScalePercent(100); });
        auto zaloClient = new ZaloClient(&engine);
        auto trayController = new SystemTrayController(&engine);

        engine.rootContext()->setContextProperty("themeManager", themeManager);
        engine.rootContext()->setContextProperty("zaloClient", zaloClient);
        engine.rootContext()->setContextProperty("trayController", trayController);

        loadMainWindow(engine);
        const auto rootObjects = engine.rootObjects();
        QVERIFY(!rootObjects.isEmpty());

        auto window = qobject_cast<QQuickWindow*>(rootObjects.first());
        QVERIFY(window != nullptr);

        Qt::WindowFlags flags = window->flags();
        QVERIFY(flags & Qt::Window);
        QVERIFY(!(flags & Qt::FramelessWindowHint));

        QVERIFY(window->minimumWidth() <= 480);
        QVERIFY(window->minimumHeight() <= 450);

        window->resize(480, 540);
        QTest::qWait(100);
        QCOMPARE(window->width(), 480);
        QCOMPARE(window->height(), 540);
        QImage quarterImg = window->grabWindow();
        quarterImg.save(ZALOS_BUILD_DIR "/test_quarter_screen.png");

        window->resize(360, 420);
        QTest::qWait(100);
        QCOMPARE(window->size(), QSize(360, 420));
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_login_360x420.png");
        auto* loginLogo = window->findChild<QQuickItem*>("loginLogo");
        QVERIFY(loginLogo != nullptr);
        QVERIFY(loginLogo->isVisible());
        auto* loginVersion = window->findChild<QQuickItem*>("loginVersion");
        QVERIFY(loginVersion != nullptr);
        QVERIFY(loginVersion->property("text").toString().contains(zaloClient->appVersion()));

        window->resize(800, 600);
        QCOMPARE(window->width(), 800);
        QCOMPARE(window->height(), 600);

        window->resize(1280, 800);
        QCOMPARE(window->width(), 1280);
        QCOMPARE(window->height(), 800);

        window->resize(1920, 1080);
        QCOMPARE(window->width(), 1920);
        QCOMPARE(window->height(), 1080);

        const bool prevCloseToTray = zaloClient->settings()->closeToTray();
        zaloClient->setTrayAvailableForTesting(1);
        zaloClient->settings()->setCloseToTray(true);
        QCOMPARE(window->close(), false);
        QTRY_VERIFY_WITH_TIMEOUT(!window->isVisible(), 1000);
        window->show();
        QTRY_VERIFY_WITH_TIMEOUT(window->isVisible(), 1000);
        window->setProperty("forceQuit", true);
        QCOMPARE(window->close(), true);
        zaloClient->setTrayAvailableForTesting(-1);
        zaloClient->settings()->setCloseToTray(prevCloseToTray);
        QSettings().remove(QStringLiteral("settings/closeToTray"));
    }

    void testSoundPreviewLifecycle() {
        ZaloClient client;

        QSignalSpy previewSpy(client.soundPreview(), &Zalos::Core::Platform::SoundPreview::changed);
        client.soundPreview()->play("notification", "pop");
        QCOMPARE(client.soundPreview()->playing(), true);
        QCOMPARE(client.soundPreview()->sound(), QString("pop"));
        QCOMPARE(previewSpy.count(), 1);

        client.soundPreview()->play("ringtone", "classic");
        QCOMPARE(client.soundPreview()->playing(), true);
        QCOMPARE(client.soundPreview()->sound(), QString("classic"));

        for (const QString& key : Zalos::Core::Platform::SoundEngine::notificationKeys()
                                  + Zalos::Core::Platform::SoundEngine::ringtoneKeys()) {
            const QString path = Zalos::Core::Platform::SoundEngine::renderToFile(key);
            QVERIFY2(!path.isEmpty(), qPrintable(key));
            QFile wav(path);
            QVERIFY(wav.open(QIODevice::ReadOnly));
            QVERIFY(wav.read(4) == "RIFF");
            QVERIFY(wav.size() > 1000);
        }

        client.soundPreview()->stop();
        QCOMPARE(client.soundPreview()->playing(), false);
        QCOMPARE(client.soundPreview()->sound(), QString(""));
        QVERIFY(previewSpy.count() >= 3);
    }

    void testInteractiveFeaturesAndNavigation() {
        ZaloClient client;

        QCOMPARE(client.currentNavigationTab(), QString("messages"));
        client.setCurrentNavigationTab("contacts");
        QCOMPARE(client.currentNavigationTab(), QString("contacts"));
        client.setCurrentNavigationTab("cloud");
        QCOMPARE(client.currentNavigationTab(), QString("cloud"));
        client.setCurrentNavigationTab("messages");
        QCOMPARE(client.currentNavigationTab(), QString("messages"));

        QCOMPARE(client.business()->packageActive(), false);
        QCOMPARE(client.sharedMedia()->cloudItems().isEmpty(), true);

        QCOMPARE(client.ui()->showAddFriendModal(), false);
        client.ui()->openAddFriend();
        QCOMPARE(client.ui()->showAddFriendModal(), true);
        FriendSearch* friendSearch = client.people()->addFriend();
        friendSearch->setText(QStringLiteral("0900000012"));
        friendSearch->search();
        QVERIFY(!friendSearch->error().isEmpty());
        QCOMPARE(friendSearch->busy(), false);
        QCOMPARE(friendSearch->hasResult(), false);
        client.ui()->closeAddFriend();
        QCOMPARE(client.ui()->showAddFriendModal(), false);

        QCOMPARE(client.ui()->showCreateGroupModal(), false);
        client.ui()->openCreateGroup();
        QCOMPARE(client.ui()->showCreateGroupModal(), true);
        QSignalSpy groupSpy(client.groupAdmin(), &Zalos::Core::Network::GroupAdmin::groupCreateFinished);
        client.groupAdmin()->createGroup("Nhom Test", QStringList{"111"});
        QCOMPARE(groupSpy.count(), 1);
        QCOMPARE(groupSpy.first().at(0).toBool(), false);
        client.groupAdmin()->createGroup("Nhom Test", QStringList{"111", "222"});
        QCOMPARE(groupSpy.count(), 2);
        QCOMPARE(groupSpy.last().at(0).toBool(), false);
        client.ui()->closeCreateGroup();
        QCOMPARE(client.ui()->showCreateGroupModal(), false);
        client.ui()->openAddMembers(QString());
        QCOMPARE(client.ui()->showCreateGroupModal(), false);
        client.ui()->openAddMembers(QStringLiteral("g-fixture"));
        QCOMPARE(client.ui()->showCreateGroupModal(), true);
        QCOMPARE(client.ui()->addMembersGroupId(), QStringLiteral("g-fixture"));
        client.ui()->openCreateGroup();
        QVERIFY(client.ui()->addMembersGroupId().isEmpty());
        client.ui()->openAddMembers(QStringLiteral("g-fixture"));
        client.ui()->closeCreateGroup();
        QCOMPARE(client.ui()->showCreateGroupModal(), false);
        QVERIFY(client.ui()->addMembersGroupId().isEmpty());

        QCOMPARE(client.ui()->showConversationInfo(), false);
        client.ui()->toggleConversationInfo();
        QCOMPARE(client.ui()->showConversationInfo(), true);
        client.ui()->toggleConversationInfo();
        QCOMPARE(client.ui()->showConversationInfo(), false);
    }

    void testSoundEngineIsLazy() {
        SoundEngine engine;
        QVERIFY(engine.findChild<Zalos::Core::Media::ZMediaPlayer*>() == nullptr);
        QVERIFY(!engine.isPlaying());
        engine.stop();
        engine.play("notification", "pop");
        QVERIFY(engine.findChild<Zalos::Core::Media::ZMediaPlayer*>() == nullptr);
        engine.stop();
    }

    void testVoicePlayerDropsFinishedClips() {
        using Zalos::Core::Media::VoicePlayback;
        using Zalos::Core::Media::ZMediaPlayer;
        if (!Zalos::Core::Platform::MultimediaSupport::available()) QSKIP("FFmpeg backend is not available");
        const QString first = QUrl::fromLocalFile(SoundEngine::renderToFile(QStringLiteral("classic"))).toString();
        const QString second = QUrl::fromLocalFile(SoundEngine::renderToFile(QStringLiteral("pop"))).toString();
        VoicePlayback voice;
        voice.setVoicePlaybackRate(1.5);
        voice.toggleVoice(QStringLiteral("v1"), first);
        auto* player = voice.findChild<ZMediaPlayer*>();
        QVERIFY(player != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(voice.voicePosition() > 0, 5000);

        player->pause();
        QTRY_VERIFY(voice.voicePaused());
        const qint64 pausedAt = voice.voicePosition();
        QTest::qWait(100);
        QCOMPARE(player->source(), QUrl(first));
        QCOMPARE(voice.voicePosition(), pausedAt);
        voice.toggleVoice(QStringLiteral("v1"), first);
        QTRY_COMPARE(player->playbackState(), ZMediaPlayer::PlayingState);

        voice.toggleVoice(QStringLiteral("v2"), second);
        QTest::qWait(50);
        QCOMPARE(voice.playingVoiceId(), QStringLiteral("v2"));
        QCOMPARE(player->source(), QUrl(second));
        QTRY_VERIFY_WITH_TIMEOUT(voice.playingVoiceId().isEmpty(), 5000);
        QTRY_VERIFY(player->source().isEmpty());

        voice.toggleVoice(QStringLiteral("v1"), first);
        QTRY_VERIFY_WITH_TIMEOUT(voice.voicePosition() > 0, 5000);
        QCOMPARE(player->playbackRate(), 1.5);
        voice.reset();
        QTRY_VERIFY(player->source().isEmpty());
        QVERIFY(voice.playingVoiceId().isEmpty());
    }

    void testVoicePlayerPausesSeeksAndResumes() {
        if (!Zalos::Core::Platform::MultimediaSupport::available()) QSKIP("Qt Multimedia backend is not available");
        using Zalos::Core::Media::VoicePlayback;
        const QString clip = QUrl::fromLocalFile(SoundEngine::renderToFile(QStringLiteral("classic"))).toString();
        const QString id = QStringLiteral("v1");
        VoicePlayback voice;
        voice.toggleVoice(id, clip);
        QTRY_VERIFY_WITH_TIMEOUT(voice.voicePosition() > 0, 5000);
        voice.toggleVoice(id, clip);
        QTRY_VERIFY(voice.voicePaused());
        QCOMPARE(voice.playingVoiceId(), id);
        const qint64 duration = voice.voiceDuration();
        QVERIFY(duration > 0);

        voice.seekVoiceTo(0.6);
        QTRY_VERIFY(qAbs(voice.voiceProgress() - 0.6) < 0.05);
        QTest::qWait(100);
        QVERIFY(voice.voicePaused());
        QVERIFY(qAbs(voice.voiceProgress() - 0.6) < 0.05);

        voice.toggleVoice(id, clip);
        QTRY_VERIFY(!voice.voicePaused());
        QTRY_VERIFY(voice.voicePosition() > qint64(0.6 * double(duration)));
        QCOMPARE(voice.playingVoiceId(), id);

        voice.seekVoiceTo(-1.0);
        QTRY_VERIFY(voice.voiceProgress() < 0.5);
        voice.setLocked(true);
        QTRY_VERIFY(voice.voicePaused());
        voice.toggleVoice(id, clip);
        QTest::qWait(100);
        QVERIFY(voice.voicePaused());
        voice.setLocked(false);
        QVERIFY(voice.voicePaused());
        voice.toggleVoice(id, clip);
        QTRY_VERIFY(!voice.voicePaused());
        voice.reset();
        QVERIFY(voice.playingVoiceId().isEmpty());
        voice.toggleVoice(id, clip);
        voice.toggleVoice(id, clip);
        QTest::qWait(300);
        QVERIFY(voice.playingVoiceId().isEmpty() || voice.voicePaused());
        voice.reset();
        voice.toggleVoice(id, clip);
        voice.setLocked(true);
        QTest::qWait(300);
        QVERIFY(voice.playingVoiceId().isEmpty() || voice.voicePaused());
    }

    void testSeekBarDragsWithoutScrollingTheList() {
        ThemeManager themeMgr;
        QQmlEngine engine;
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        QQmlComponent c(&engine);
        c.setData("import QtQuick\nimport Zalos\n"
                  "Flickable { width: 300; height: 200; contentHeight: 900\n"
                  "SeekBarItem { objectName: \"bar\"; x: 20; y: 40; width: 212; height: 24; position: 0.25 } }", QUrl());
        QScopedPointer<QObject> object(c.create());
        QVERIFY2(object, qPrintable(c.errorString()));
        auto* list = qobject_cast<QQuickItem*>(object.data());
        auto* bar = list->findChild<Zalos::Core::Paint::SeekBarItem*>(QStringLiteral("bar"));
        QVERIFY(bar != nullptr);
        QQuickWindow window;
        window.resize(300, 200);
        list->setParentItem(window.contentItem());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QSignalSpy seeks(bar, &Zalos::Core::Paint::SeekBarItem::seekRequested);
        const auto at = [&](qreal x, qreal y) { return bar->mapToScene(QPointF(x, y)).toPoint(); };

        QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, at(30, 12));
        QTest::mouseMove(&window, at(80, 40));
        QTest::mouseMove(&window, at(150, 90));
        QCOMPARE(seeks.count(), 0);
        QVERIFY(bar->pressed());
        QVERIFY(qAbs(bar->shownPosition() - 0.72) < 0.03);
        QCOMPARE(bar->position(), 0.25);
        QCOMPARE(list->property("contentY").toReal(), 0.0);
        bar->setPosition(0.3);
        QVERIFY(qAbs(bar->shownPosition() - 0.72) < 0.03);
        QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, at(150, 90));
        QCOMPARE(seeks.count(), 1);
        QVERIFY(qAbs(seeks.first().first().toReal() - 0.72) < 0.03);
        QCOMPARE(bar->shownPosition(), 0.3);

        QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, at(30, 12));
        QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, at(500, 12));
        QCOMPARE(seeks.count(), 2);
        QCOMPARE(seeks.last().first().toReal(), 1.0);

        bar->setEnabled(false);
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, at(90, 12));
        QCOMPARE(seeks.count(), 2);
    }

    void testPausedPlayerSleepsAndResumesInPlace() {
        if (!Zalos::Core::Platform::MultimediaSupport::available()) QSKIP("Qt Multimedia backend is not available");
        using Zalos::Core::Media::ZMediaPlayer;
        Zalos::Core::Media::Audio::setNullBackendForTesting(true);
        const auto restore = qScopeGuard([] { Zalos::Core::Media::Audio::setNullBackendForTesting(false); });
        QTemporaryDir dir;
        const QString clip = dir.filePath(QStringLiteral("long.wav"));
        {
            constexpr quint32 rate = 8000;
            constexpr quint32 bytes = rate * 12;
            QFile file(clip);
            QVERIFY(file.open(QIODevice::WriteOnly));
            QDataStream out(&file);
            out.setByteOrder(QDataStream::LittleEndian);
            out.writeRawData("RIFF", 4);
            out << quint32(36 + bytes);
            out.writeRawData("WAVEfmt ", 8);
            out << quint32(16) << quint16(1) << quint16(1) << rate << rate << quint16(1) << quint16(8);
            out.writeRawData("data", 4);
            out << bytes;
            const QByteArray silence(int(bytes), char(0x80));
            out.writeRawData(silence.constData(), int(silence.size()));
        }
        const auto tasks = [] { return QDir(QStringLiteral("/proc/self/task")).entryList(QDir::Dirs | QDir::NoDotAndDotDot); };
        const auto wakeups = [](const QStringList& ids) {
            qint64 total = 0;
            for (const QString& id : ids) {
                QFile status(QStringLiteral("/proc/self/task/%1/status").arg(id));
                if (!status.open(QIODevice::ReadOnly)) continue;
                for (const QByteArray& line : status.readAll().split('\n')) {
                    if (line.startsWith("voluntary_ctxt_switches:")) total += line.mid(24).trimmed().toLongLong();
                }
            }
            return total;
        };
        const QStringList before = tasks();
        ZMediaPlayer player;
        player.setSource(QUrl::fromLocalFile(clip));
        player.play();
        QTRY_VERIFY_WITH_TIMEOUT(player.position() > 300, 5000);
        QStringList workers = tasks();
        for (const QString& id : before) workers.removeAll(id);
        QVERIFY(workers.size() >= 2);

        player.pause();
        QTest::qWait(150);
        const qint64 pausedAt = player.position();
        const qint64 idleFrom = wakeups(workers);
        QTest::qWait(600);
        const qint64 idle = wakeups(workers) - idleFrom;
        QVERIFY2(idle <= 5, qPrintable(QStringLiteral("a paused player woke %1 times").arg(idle)));
        QCOMPARE(player.position(), pausedAt);

        QElapsedTimer since;
        since.start();
        player.play();
        QTest::qWait(400);
        const qint64 moved = player.position() - pausedAt;
        QVERIFY2(moved > 100 && moved <= since.elapsed() + 200,
                 qPrintable(QStringLiteral("moved %1 ms in %2 ms").arg(moved).arg(since.elapsed())));

        player.pause();
        player.setPosition(9000);
        QTest::qWait(150);
        QCOMPARE(player.position(), 9000);
        player.play();
        QTRY_VERIFY(player.position() > 9000);
        QVERIFY2(player.position() < 9900, qPrintable(QString::number(player.position())));
        player.pause();
        since.restart();
        player.stop();
        QVERIFY(since.elapsed() < 1000);
        QCOMPARE(player.playbackState(), ZMediaPlayer::StoppedState);
    }

    void testVoicePlayerKeepsAutoplayAndFallback() {
        if (!Zalos::Core::Platform::MultimediaSupport::available()) QSKIP("Qt Multimedia backend is not available");
        using Zalos::Core::Media::VoicePlayback;
        const QString clip = QUrl::fromLocalFile(SoundEngine::renderToFile(QStringLiteral("pop"))).toString();
        const QString missing = QUrl::fromLocalFile(QStringLiteral("/nonexistent/voice.aac")).toString();
        VoicePlayback voice;
        voice.setNextLookup([&](const QString& id) {
            return id == QLatin1String("v1") ? QVariantMap{{"id", "v2"}, {"url", clip}} : QVariantMap{};
        });
        voice.toggleVoice(QStringLiteral("v1"), clip);
        auto* player = voice.findChild<Zalos::Core::Media::ZMediaPlayer*>();
        QVERIFY(player != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(voice.playingVoiceId(), QStringLiteral("v2"), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(voice.playingVoiceId().isEmpty(), 5000);
        QTRY_VERIFY(player->source().isEmpty());

        QSignalSpy fallback(&voice, &VoicePlayback::fallbackOpenRequested);
        voice.toggleVoice(QStringLiteral("v3"), missing);
        QTRY_COMPARE_WITH_TIMEOUT(fallback.count(), 1, 5000);
        QCOMPARE(fallback.first().first().toString(), missing);
        QTRY_VERIFY(player->source().isEmpty());
    }

    void testTypedQmlSingletons() {
        ThemeManager themeMgr;
        QQmlEngine engine;
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        QQmlComponent c(&engine);
        c.setData("import QtQuick\nimport Zalos\nQtObject {\n"
                  "  property string label: I18n.t('Tin nhắn', 'Messages')\n"
                  "  property color blue: Theme.zaloBlue\n"
                  "  property bool sameTheme: ThemeManager === ThemeManager\n}", QUrl());
        std::unique_ptr<QObject> o(c.create());
        QVERIFY2(o, qPrintable(c.errorString()));
        QCOMPARE(o->property("label").toString(), QStringLiteral("Messages"));
        QCOMPARE(o->property("blue").value<QColor>(), themeMgr.accentColor());
    }

    void testFontChoiceSwitchesBackAndForth() {
        QSettings settings;
        const QVariant saved = settings.value("appearance/fontFamily");
        auto restore = qScopeGuard([&settings, saved]() {
            if (saved.isValid()) settings.setValue("appearance/fontFamily", saved);
            else settings.remove("appearance/fontFamily");
        });
        settings.remove("appearance/fontFamily");
        ThemeManager themeMgr;
        QQmlEngine engine;
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        QQmlComponent c(&engine);
        c.setData("import QtQuick\nimport Zalos\nText {\n"
                  "  text: 'Phông chữ tiếng Việt'\n"
                  "  font.family: Theme.fontFamily\n"
                  "  property string themeFamily: Theme.fontFamily\n}", QUrl());
        std::unique_ptr<QObject> o(c.create());
        QVERIFY2(o, qPrintable(c.errorString()));
        const QString fallback = themeMgr.defaultFontFamily();
        const QStringList families = themeMgr.availableFontFamilies();
        QVERIFY(families.size() >= 2);
        auto rendered = [&o]() { return QFontInfo(o->property("font").value<QFont>()).family(); };
        QCOMPARE(o->property("themeFamily").toString(), fallback);
        for (const QString& choice : {families.at(0), QString(), families.at(1), families.at(0),
                                      families.at(1), QString()}) {
            themeMgr.setFontChoice(choice);
            const QString expected = choice.isEmpty() ? fallback : choice;
            QCOMPARE(themeMgr.systemFontFamily(), expected);
            QCOMPARE(o->property("themeFamily").toString(), expected);
            QCOMPARE(o->property("font").value<QFont>().family(), expected);
            QCOMPARE(rendered(), expected);
        }
    }

    void testDesktopFontStyleNeverReachesTheApp() {
        QSettings settings;
        const QVariant saved = settings.value("appearance/fontFamily");
        const QFont before = QGuiApplication::font();
        auto restore = qScopeGuard([&settings, saved, before]() {
            if (saved.isValid()) settings.setValue("appearance/fontFamily", saved);
            else settings.remove("appearance/fontFamily");
            QGuiApplication::setFont(before);
        });
        QFont desktop;
        QVERIFY(desktop.fromString(QStringLiteral("Fixture Desktop,22,-1,5,500,1,1,1,0,0,0,0,0,0,0,1,Medium Italic")));
        QCOMPARE(desktop.styleName(), QStringLiteral("Medium Italic"));
        for (const QString& choice : {QString(), QStringLiteral(":desktop")}) {
            if (choice.isEmpty()) settings.remove("appearance/fontFamily");
            else settings.setValue("appearance/fontFamily", choice);
            QGuiApplication::setFont(desktop);
            ThemeManager themeMgr;
            const QFont app = QGuiApplication::font();
            QCOMPARE(app.family(), themeMgr.defaultFontFamily());
            QCOMPARE(app.styleName(), QString());
            QCOMPARE(app.weight(), QFont::Normal);
            QVERIFY(!app.italic() && !app.underline() && !app.strikeOut());
            QCOMPARE(app.pixelSize(), Zalos::Core::Platform::textSize(Zalos::Core::Platform::TextRole::Body).px);
            QCOMPARE(app.hintingPreference(), QFont::PreferDefaultHinting);
            QVERIFY(!(app.styleStrategy() & QFont::NoSubpixelAntialias));

            const QString sample = QStringLiteral("Tối nay mình họp lúc 8 giờ nhé");
            auto drawnWidth = [&sample](QFont::Weight weight) {
                return QFontMetricsF(Zalos::Core::Paint::ScenePaint::uiFont(40, weight)).horizontalAdvance(sample);
            };
            QVERIFY(drawnWidth(QFont::DemiBold) > drawnWidth(QFont::Normal));
            QVERIFY(drawnWidth(QFont::Bold) > drawnWidth(QFont::DemiBold));

            QQmlEngine engine;
            engine.addImportPath("qrc:/");
            engine.addImportPath("qrc:/qt/qml");
            QQmlComponent c(&engine);
            c.setData("import QtQuick\nimport Zalos\nText { text: 'Fixture'; font.family: Theme.fontFamily; font.weight: Font.Bold }", QUrl());
            std::unique_ptr<QObject> o(c.create());
            QVERIFY2(o, qPrintable(c.errorString()));
            const QFont drawn = o->property("font").value<QFont>();
            QCOMPARE(drawn.weight(), QFont::Bold);
            QCOMPARE(drawn.styleName(), QString());
            QVERIFY(!drawn.italic());
        }
    }

    void testFontChoiceBoxSwitchesUiFont() {
        QSettings settings;
        const QVariant saved = settings.value("appearance/fontFamily");
        auto restore = qScopeGuard([&settings, saved]() {
            if (saved.isValid()) settings.setValue("appearance/fontFamily", saved);
            else settings.remove("appearance/fontFamily");
        });
        settings.remove("appearance/fontFamily");
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting("u-me");
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine);
        QVERIFY(window != nullptr);
        client.openSettings(QStringLiteral("appearance"));
        QQuickItem* box = nullptr;
        QTRY_VERIFY((box = window->findChild<QQuickItem*>(QStringLiteral("fontChoiceBox"))) != nullptr);
        auto* fontModel = qobject_cast<QAbstractItemModel*>(box->property("model").value<QObject*>());
        QVERIFY(fontModel != nullptr);
        QVERIFY(fontModel->rowCount() >= 3);
        const int valueRole = fontModel->roleNames().key("value");
        const int familyRole = fontModel->roleNames().key("family");
        auto uiFamily = [window]() {
            const auto* label = window->findChild<QQuickItem*>(QStringLiteral("interfaceScaleTitle"));
            return label ? label->property("font").value<QFont>().family() : QString();
        };
        QCOMPARE(fontModel->index(0, 0).data(valueRole).toString(), QString());
        for (int i = 1; i < fontModel->rowCount(); ++i)
            QVERIFY(ThemeManager::isUsableUiFamily(fontModel->index(i, 0).data(valueRole).toString()));
        QCOMPARE(uiFamily(), themeMgr.defaultFontFamily());
        for (const int index : {2, 0, 1, 2, 1, 0}) {
            const QModelIndex entryIndex = fontModel->index(index, 0);
            const QString entryValue = entryIndex.data(valueRole).toString();
            const QString entryFamily = entryIndex.data(familyRole).toString();
            QVERIFY(QMetaObject::invokeMethod(box, "activated", Q_ARG(int, index)));
            QTRY_COMPARE(themeMgr.fontChoice(), entryValue);
            const QString expected = index == 0 ? themeMgr.defaultFontFamily() : entryFamily;
            QTRY_COMPARE(uiFamily(), expected);
            QTRY_COMPARE(box->property("currentIndex").toInt(), index);
            const QString entryLabel = entryIndex.data(fontModel->roleNames().key("label")).toString();
            QVERIFY(!entryLabel.isEmpty());
            QTRY_COMPARE(box->property("displayText").toString(), entryLabel);
        }
        auto* popup = box->property("popup").value<QObject*>();
        QVERIFY(popup != nullptr);
        for (const int index : {1, 0, 2}) {
            QVERIFY(QMetaObject::invokeMethod(popup, "open"));
            QTRY_VERIFY(popup->property("opened").toBool());
            QQuickItem* row = nullptr;
            auto* list = popup->property("contentItem").value<QQuickItem*>();
            QVERIFY(list != nullptr);
            std::function<QQuickItem*(QQuickItem*)> findRow = [&](QQuickItem* item) -> QQuickItem* {
                if ((item->inherits("QQuickItemDelegate") || item->objectName() == QLatin1String("comboBoxItem")) && item->isVisible() && item->width() > 0
                    && item->property("index").toInt() == index)
                    return item;
                for (QQuickItem* child : item->childItems())
                    if (QQuickItem* hit = findRow(child)) return hit;
                return nullptr;
            };
            QTRY_VERIFY((row = findRow(list)) != nullptr);
            std::function<void(QQuickItem*)> checkPreview = [&](QQuickItem* item) {
                if ((item->inherits("QQuickItemDelegate") || item->objectName() == QLatin1String("comboBoxItem")) && item->isVisible()) {
                    const int rowIndex = item->property("index").toInt();
                    const bool preview = item->property("highlighted").toBool()
                                         || rowIndex == box->property("currentIndex").toInt();
                    const auto* label = qobject_cast<Zalos::Core::Paint::TileItem*>(item);
                    QVERIFY(label != nullptr);
                    QCOMPARE(label->text(),
                             fontModel->index(rowIndex, 0).data(fontModel->roleNames().key("label")).toString());
                    const QString family = label->fontFamily();
                    if (!preview)
                        QCOMPARE(family, themeMgr.systemFontFamily());
                }
                for (QQuickItem* child : item->childItems()) checkPreview(child);
            };
            checkPreview(list);
            const QPointF center = row->mapToScene(QPointF(row->width() / 2, row->height() / 2));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, center.toPoint());
            const QModelIndex entryIndex = fontModel->index(index, 0);
            QTRY_COMPARE(themeMgr.fontChoice(), entryIndex.data(valueRole).toString());
            const QString expected = index == 0 ? themeMgr.defaultFontFamily() : entryIndex.data(familyRole).toString();
            QTRY_COMPARE(uiFamily(), expected);
            QTRY_VERIFY(!popup->property("visible").toBool());
        }
        client.ui()->setShowSettingsModal(false);
    }

    void testThemeVariantPickerFollowsThemeMode() {
        QSettings settings;
        const QVariant savedMode = settings.value("appearance/themeMode");
        const QVariant savedLight = settings.value("appearance/lightVariant");
        const QVariant savedDark = settings.value("appearance/darkVariant");
        const QVariant savedCustom = settings.value("appearance/customAccent");
        const QVariant savedPreset = settings.value("appearance/accentPreset");
        const QVariant savedSystemAccent = settings.value("appearance/cachedAccentColor");
        auto restore = qScopeGuard([&settings, savedMode, savedLight, savedDark, savedCustom, savedPreset, savedSystemAccent]() {
            const auto put = [&settings](const char* key, const QVariant& v) {
                if (v.isValid()) settings.setValue(key, v);
                else settings.remove(key);
            };
            put("appearance/themeMode", savedMode);
            put("appearance/lightVariant", savedLight);
            put("appearance/darkVariant", savedDark);
            put("appearance/customAccent", savedCustom);
            put("appearance/accentPreset", savedPreset);
            put("appearance/cachedAccentColor", savedSystemAccent);
        });
        settings.remove("appearance/lightVariant");
        settings.remove("appearance/darkVariant");
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting("u-me");
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 760));
        QVERIFY(window != nullptr);
        themeMgr.setThemeMode(ThemeManager::SystemTheme);
        client.openSettings(QStringLiteral("appearance"));
        QQuickItem* section = nullptr;
        QTRY_VERIFY((section = window->findChild<QQuickItem*>(QStringLiteral("themeVariantSection"))) != nullptr);
        QVERIFY(!section->isVisible());

        const auto click = [window](const char* name) {
            QQuickItem* item = findItem(window->contentItem(), QLatin1String(name));
            QVERIFY2(item && item->isVisible(), name);
            QTRY_VERIFY(item->width() > 0 && item->height() > 0);
            TestSupport::waitForUiSettled(window, 50);
            const QPointF center = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, center.toPoint());
        };
        const auto frameColor = [window](const char* option) {
            auto* card = window->findChild<QQuickItem*>(QLatin1String(option));
            auto* frame = card ? card->findChild<QQuickItem*>(QStringLiteral("themePreviewFrame")) : nullptr;
            return frame ? frame->property("color").value<QColor>() : QColor();
        };

        themeMgr.setThemeMode(ThemeManager::ZaloDark);
        QTRY_VERIFY(section->isVisible());
        QCOMPARE(themeMgr.darkVariant(), int(ThemeManager::DarkStandard));
        QCOMPARE(frameColor("darkThemeOption"), QColor(QStringLiteral("#1F252C")));
        click("themeVariantAlternate");
        QTRY_COMPARE(themeMgr.darkVariant(), int(ThemeManager::DarkBlack));
        QCOMPARE(themeMgr.chatBackgroundColor(), QColor(QStringLiteral("#000000")));
        QTRY_COMPARE(frameColor("darkThemeOption"), QColor(QStringLiteral("#101114")));
        QCOMPARE(settings.value("appearance/darkVariant").toInt(), int(ThemeManager::DarkBlack));
        QTest::qWait(150);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_theme_variant_dark.png"));

        themeMgr.setThemeMode(ThemeManager::ZaloLight);
        QTRY_VERIFY(section->isVisible());
        QCOMPARE(themeMgr.lightVariant(), int(ThemeManager::LightStandard));
        click("themeVariantHighContrast");
        QTRY_COMPARE(themeMgr.lightVariant(), int(ThemeManager::LightHighContrast));
        QCOMPARE(themeMgr.darkVariant(), int(ThemeManager::DarkBlack));
        click("themeVariantAlternate");
        QTRY_COMPARE(themeMgr.lightVariant(), int(ThemeManager::LightSoft));
        QTRY_COMPARE(frameColor("lightThemeOption"), QColor(QStringLiteral("#FFFDF9")));
        QTest::qWait(150);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_theme_variant_light.png"));

        click("accentCustomSwatch");
        QQuickItem* customInput = nullptr;
        QTRY_VERIFY((customInput = window->findChild<QQuickItem*>(QStringLiteral("accentCustomInput"))) != nullptr
                    && customInput->isVisible());
        QQuickItem* customApply = window->findChild<QQuickItem*>(QStringLiteral("accentCustomApply"));
        QVERIFY(customApply != nullptr);
        QTest::qWait(250);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_accent_custom_popup.png"));
        for (QQuickItem* item : {customInput, customApply}) {
            const QRectF r = item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
            QVERIFY2(r.left() >= 0 && r.top() >= 0 && r.right() <= window->width() && r.bottom() <= window->height(),
                     qPrintable(QStringLiteral("%1,%2 %3x%4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height())));
        }
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(window->findChild<QQuickItem*>(QStringLiteral("accentCustomInput")) == nullptr);

        auto* swatches = window->findChild<QQuickItem*>(QStringLiteral("accentSwatchGrid"));
        auto* lastSwatch = window->findChild<QQuickItem*>(QStringLiteral("accentCustomSwatch"));
        QVERIFY(swatches != nullptr && lastSwatch != nullptr);
        for (const int width : {1040, 620, 1040}) {
            window->resize(width, 760);
            TestSupport::waitForUiSettled(window, 200);
            qreal rightEdge = 0;
            for (const QQuickItem* item : swatches->childItems()) rightEdge = qMax(rightEdge, item->x() + item->width());
            QVERIFY2(qAbs(rightEdge - swatches->width()) < 1.0,
                     qPrintable(QStringLiteral("window %1: swatches end at %2 of %3").arg(width).arg(rightEdge).arg(swatches->width())));
            window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_accent_swatches_%1.png").arg(width));
        }
        QCOMPARE(lastSwatch->y(), 0.0);

        const auto systemAccentBecomes = [&themeMgr](double r, double g, double b) {
            themeMgr.onPortalSettingChanged(QStringLiteral("org.freedesktop.appearance"), QStringLiteral("accent-color"),
                                            QDBusVariant(QVariantList{r, g, b}));
        };
        systemAccentBecomes(0.2, 0.4, 0.6);
        QCOMPARE(themeMgr.systemAccentHex(), QStringLiteral("#336699"));
        QVERIFY(themeMgr.accentPreset() != QLatin1String("custom"));
        click("accentFromSystemButton");
        QTRY_COMPARE(themeMgr.accentPreset(), QStringLiteral("custom"));
        QCOMPARE(themeMgr.customAccentHex(), QStringLiteral("#336699"));
        QCOMPARE(settings.value("appearance/customAccent").toString(), QStringLiteral("#336699"));
        QTest::qWait(150);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_accent_from_system.png"));
        systemAccentBecomes(0.6, 0.2, 0.4);
        QCOMPARE(themeMgr.customAccentHex(), QStringLiteral("#336699"));
        click("accentFromSystemButton");
        QTRY_COMPARE(themeMgr.customAccentHex(), QStringLiteral("#993366"));
        QCOMPARE(themeMgr.accentPreset(), QStringLiteral("custom"));
        themeMgr.setAccentPreset(QStringLiteral("blue"));

        themeMgr.setThemeMode(ThemeManager::SystemTheme);
        QTRY_VERIFY(!section->isVisible());
        client.ui()->setShowSettingsModal(false);
    }

    void testUiGalleryScreenshots() {
        Zalos::Core::Platform::ThemeManager::registerEmojiFallbackFont();
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        QImage pic(640, 420, QImage::Format_RGB32);
        for (int y = 0; y < pic.height(); ++y)
            for (int x = 0; x < pic.width(); ++x) pic.setPixel(x, y, qRgb(40 + x / 4, 90 + y / 5, 160));
        const QString picPath = QDir::temp().filePath("zalos-gallery-photo.png");
        pic.save(picPath);
        QFile picFile(picPath);
        QVERIFY(picFile.open(QIODevice::ReadOnly));
        const QByteArray picBytes = picFile.readAll();
        TestSupport::LoopbackApi photoServer([picBytes](const TestSupport::LoopbackApi::Request&) { return picBytes; });
        const QString peerPicUrl = photoServer.baseUrl() + QStringLiteral("/gallery-photo.png");
        auto* session = client.apiClient()->session();
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        auto msg = [&](const QString& id, bool mine, const QString& type, const QJsonValue& content, qint64 ts) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", mine ? "0" : "u-gallery"},
                               {"idTo", mine ? "u-gallery" : "u-me"}, {"msgType", type}, {"content", content},
                               {"ts", QString::number(ts)}};
        };
        QJsonArray msgs{
            msg("9101", false, "webchat", QString::fromUtf8("Chào bạn, gửi mình tài liệu nhé https://example.com/docs"), now - 3 * 86400000LL),
            msg("9102", true, "webchat", QString::fromUtf8("Ok, đây nhé"), now - 3600000),
            msg("9103", true, "chat.photo", QJsonObject{{"thumb", QUrl::fromLocalFile(picPath).toString()},
                                                        {"href", QUrl::fromLocalFile(picPath).toString()}, {"title", ""}}, now - 3500000),
            msg("9104", false, "share.file", QJsonObject{{"title", "bao-cao-quy-3.pdf"}, {"href", "https://example.com/f.pdf"},
                                                         {"params", "{\"fileSize\":\"482133\",\"fileExt\":\"pdf\"}"}}, now - 3400000),
            msg("9106", false, "chat.recommended", QJsonObject{{"action", "recommened.user"}, {"title", "Fixture Card"},
                                                               {"params", "u-cardfix"}, {"thumb", ""},
                                                               {"description", "{\"phone\":\"0900000000\"}"}}, now - 120000),
            msg("9105", false, "chat.photo", QJsonObject{{"thumb", peerPicUrl},
                                                         {"href", peerPicUrl},
                                                         {"title", QString::fromUtf8("Ảnh chụp buổi họp")}}, now - 60000),
        };
        client.setUserForTesting("u-gallery", "Fixture Gallery", "");
        emit session->messagesReceived(msgs, false, true);
        client.selectConversation("u-gallery", "Fixture Gallery", "");
        client.setMyUidForTesting("u-me");
        client.presence()->setOnlineIds({"u-gallery"});
        client.labels()->applyServer(QJsonObject{{"version", 1}, {"labelData", QJsonArray{
            QJsonObject{{"id", 1}, {"text", "Fixture A"}, {"color", "#D91B1B"}, {"offset", 0}, {"conversations", QJsonArray{"u-gallery"}}},
            QJsonObject{{"id", 2}, {"text", "Fixture B"}, {"color", "#4BC377"}, {"offset", 1}, {"conversations", QJsonArray{}}}}}});
        const QJsonObject initialPins{{"version", 1}, {"data", QJsonArray{
            QString::fromUtf8(QJsonDocument(QJsonObject{{"id", 1}, {"type", 2}, {"params", QString::fromUtf8(QJsonDocument(QJsonObject{
                {"global_msg_id", "9101"}, {"senderName", "Fixture Gallery"}, {"title", "Fixture pinned note"}}).toJson(QJsonDocument::Compact))}}).toJson(QJsonDocument::Compact)),
            QString::fromUtf8(QJsonDocument(QJsonObject{{"id", 2}, {"type", 2}, {"params", QString::fromUtf8(QJsonDocument(QJsonObject{
                {"global_msg_id", "9102"}, {"senderName", "Me"}, {"title", "Second pin"}}).toJson(QJsonDocument::Compact))}}).toJson(QJsonDocument::Compact))}}};
        client.pins()->applyListForTesting("u-gallery", initialPins, false);
        client.reactionBoard()->receive(QJsonArray{
            QJsonObject{{"uidFrom", "u-gallery"}, {"idTo", "u-me"}, {"content", QJsonObject{{"rIcon", "/-heart"}, {"rType", 5},
                {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "9104"}}}}}}},
            QJsonObject{{"uidFrom", "0"}, {"idTo", "u-gallery"}, {"content", QJsonObject{{"rIcon", "/-strong"}, {"rType", 3},
                {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "9104"}}}}}}}}, false);
        client.applyGroupInfoForTesting(QJsonObject{{"g-gallery", QJsonObject{
            {"name", "Fixture Team"}, {"totalMember", 7},
            {"memVerList", QJsonArray{"u-me_0", "u-gallery_0", "u-f1_0", "u-f2_0", "u-f3_0"}}, {"creatorId", "u-me"},
            {"setting", QJsonObject{{"joinAppr", 1}, {"lockCreatePoll", 1}, {"signAdminMsg", 1}}}}}});

        QQmlApplicationEngine engine;
        prepareEngine(engine);
        engine.addImageProvider("screenshot", new Zalos::Core::Platform::ScreenshotPreviewProvider);
        loadMainWindow(engine);
        auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1280, 800);
        auto shot = [&](const QString& name) {
            TestSupport::waitForUiSettled(window, 300);
            window->grabWindow().save(QString(ZALOS_BUILD_DIR "/ui_%1.png").arg(name));
        };
        client.settings()->setNotifySound(true);
        for (int mode : {0, 1}) {
            themeMgr.setThemeMode(mode);
            const QString suffix = mode ? "dark" : "light";
            client.pins()->applyListForTesting("u-gallery", initialPins, false);
            client.setCurrentNavigationTab("messages");
            shot("chat_" + suffix);
            if (auto* search = window->findChild<QQuickItem*>("sidebarSearchInput")) {
                QCOMPARE(search->property("fillColor").value<QColor>(), themeMgr.pinnedColor());
            } else {
                QFAIL("sidebarSearchInput missing");
            }
            if (auto* ml = window->findChild<QQuickItem*>("messageList")) {
                QVERIFY2(ml->property("atYEnd").toBool(), "the chat must open at its end, bottom margin included");
                QCOMPARE(ml->property("bottomMargin").toDouble(), 5.0);
                auto* pill = window->findChild<QQuickItem*>("typingPill");
                QVERIFY(pill != nullptr);
                const double pillTop = pill->height() + pill->property("anchors").value<QObject*>()->property("bottomMargin").toDouble();
                QVERIFY2(pillTop <= (19.0 + 10.0 - 3.0) * themeMgr.uiScale(), "the typing pill must fit in the gap under the last row");
            }
            if (mode == 0) {
                auto* ml = window->findChild<QQuickItem*>("messageList");
                auto* convList = window->findChild<QQuickItem*>("convList");
                QVERIFY(ml != nullptr && convList != nullptr);
                ml->forceActiveFocus();
                QTRY_VERIFY(ml->hasActiveFocus());
                QTest::keyClick(window, Qt::Key_Left);
                QTRY_VERIFY2(convList->hasActiveFocus(), "Left in the message list must move focus to the chat list");
                QTest::keyClick(window, Qt::Key_Right);
                QTRY_VERIFY2(!convList->hasActiveFocus(), "Right in the chat list must move focus into the chat");
                ml->forceActiveFocus();
                QTest::keyClick(window, Qt::Key_Escape);
                QTRY_VERIFY2(convList->hasActiveFocus(), "Escape in the message list must move focus to the chat list");
            }
            if (mode == 0) {
                QList<QQuickItem*> rows;
                std::function<void(QQuickItem*)> findRows = [&](QQuickItem* item) {
                    if (item->objectName() == QLatin1String("messageRow")) { rows.append(item); return; }
                    for (QQuickItem* c : item->childItems()) findRows(c);
                };
                findRows(window->contentItem());
                std::function<int(QQuickItem*)> weight = [&](QQuickItem* item) {
                    int n = 1 + int(item->findChildren<QObject*>(Qt::FindDirectChildrenOnly).size());
                    for (QQuickItem* c : item->childItems()) n += weight(c);
                    return n;
                };
                int objects = 0;
                for (QQuickItem* row : rows) objects += weight(row);
                const int perRow = rows.isEmpty() ? 0 : objects / int(rows.size());
                qInfo("message rows: %d, QML objects: %d (%d per row)", int(rows.size()), objects, perRow);
                qInfo("window QML objects: %d visual, %d in the QObject tree", weight(window->contentItem()),
                      int(window->findChildren<QObject*>().size()));
                QVERIFY2(perRow < 260, "message rows must create only the parts of their type (Loaders)");
                QVERIFY(!rows.isEmpty());
            }
            client.settings()->setAntiPeeking(true);
            shot("chat_antipeek_" + suffix);
            client.settings()->setAntiPeeking(false);
            {
                const QString conv = client.currentConversationId();
                auto topic = [](const QString& id, int type, const QString& title, int msgType) {
                    return QJsonObject{{"id", id}, {"type", type}, {"params", QJsonObject{
                        {"title", title}, {"senderUid", "u-gallery"}, {"senderName", "Fixture Gallery"},
                        {"global_msg_id", "m-" + id}, {"client_msg_id", "c-" + id}, {"msg_type", msgType}}}};
                };
                QJsonObject photoPin = topic("t2", 2, "", 32);
                QJsonObject photoParams = photoPin.value("params").toObject();
                photoParams.insert("thumb", "http://127.0.0.1:9/fixture-expired-thumb.jpg");
                photoPin.insert("params", photoParams);
                client.pins()->applyListForTesting(conv, QJsonObject{{"version", 3}, {"data", QJsonArray{
                    topic("t1", 2, "Fixture pinned text message\n" + QString("Fixture detail line with enough words to wrap. ").repeated(12), 1), photoPin,
                    topic("t3", 1, "Fixture note", 1), topic("t4", 3, "Fixture poll", 1)}}}, false);
                shot("pins_" + suffix);
                {
                    QJsonObject httpPin = topic("t0", 2, "", 32);
                    QJsonObject httpParams = httpPin.value("params").toObject();
                    httpParams.insert("thumb", "http://127.0.0.1:9/fixture-unreachable-thumb.jpg");
                    httpPin.insert("params", httpParams);
                    client.pins()->applyListForTesting(conv, QJsonObject{{"version", 2}, {"data", QJsonArray{httpPin}}}, false);
                    QObject* topBar = window->findChild<QObject*>("pinBar");
                    QVERIFY(topBar != nullptr);
                    QTRY_VERIFY(client.isMediaBroken("http://127.0.0.1:9/fixture-unreachable-thumb.jpg"));
                    auto* glyph = qobject_cast<QQuickItem*>(topBar->findChild<QObject*>("pinTopicThumbGlyph"));
                    QVERIFY(glyph != nullptr);
                    QTRY_VERIFY(glyph->isVisible());
                    shot("pins_photo_top_" + suffix);
                    client.pins()->applyListForTesting(conv, QJsonObject{{"version", 3}, {"data", QJsonArray{
                        topic("t1", 2, "Fixture pinned text message\n" + QString("Fixture detail line with enough words to wrap. ").repeated(12), 1), photoPin,
                        topic("t3", 1, "Fixture note", 1), topic("t4", 3, "Fixture poll", 1)}}}, false);
                }
                QObject* bar = window->findChild<QObject*>("pinBar");
                QVERIFY(bar != nullptr);
                QVERIFY(bar->property("visible").toBool());
                bar->setProperty("expanded", true);
                shot("pins_expanded_" + suffix);
                bar->setProperty("expanded", false);
                QObject* chatArea = window->findChild<QObject*>("chatArea");
                QVERIFY(chatArea != nullptr);
                QVERIFY(QMetaObject::invokeMethod(chatArea, "openPinDetail", Q_ARG(QString, "t1")));
                QObject* detail = window->findChild<QObject*>("pinDetailPopup");
                QVERIFY(detail != nullptr && detail->property("opened").toBool());
                QVERIFY(detail->property("fullText").toString().contains("Fixture detail line"));
                shot("pins_detail_" + suffix);
                QVERIFY(QMetaObject::invokeMethod(detail, "close"));
                QTRY_VERIFY(client.isMediaBroken("http://127.0.0.1:9/fixture-expired-thumb.jpg"));
                QVERIFY(QMetaObject::invokeMethod(chatArea, "openPinDetail", Q_ARG(QString, "t2")));
                shot("pins_detail_expired_" + suffix);
                detail = window->findChild<QObject*>("pinDetailPopup");
                QVERIFY(detail != nullptr && QMetaObject::invokeMethod(detail, "close"));
                client.pins()->applyListForTesting(conv, QJsonObject{{"version", 4}, {"data", QJsonArray{}}}, false);
                QVERIFY(!bar->property("visible").toBool());
            }
            client.devices()->setItemsForTesting(QVariantList{
                QVariantMap{
                    {"id", "master-phone-1"},
                    {"isCompanion", false},
                    {"platformKind", "mobile"},
                    {"statusKind", "active"},
                    {"deviceName", "Fixture Phone"},
                    {"isCurrent", false},
                    {"timeText", "08/12/2026 09:00"},
                },
                QVariantMap{
                    {"id", "101"},
                    {"isCompanion", true},
                    {"platformKind", "pc"},
                    {"statusKind", "active"},
                    {"deviceName", ""},
                    {"isCurrent", false},
                    {"timeText", "08/12/2026 09:05"},
                    {"expireText", "08/03/2027"},
                },
                QVariantMap{
                    {"id", "102"},
                    {"isCompanion", true},
                    {"platformKind", "web"},
                    {"statusKind", "stale"},
                    {"deviceName", ""},
                    {"isCurrent", false},
                    {"timeText", ""},
                    {"expireText", "01/02/2027"},
                },
            });
            const QVariantList otherRows = client.devices()->otherRows();
            QCOMPARE(otherRows.size(), 3);
            QCOMPARE(otherRows.at(0).toMap().value("platformKind").toString(), QStringLiteral("mobile"));
            QCOMPARE(otherRows.at(1).toMap().value("expireText").toString(), QStringLiteral("08/03/2027"));
            QCOMPARE(otherRows.at(2).toMap().value("statusKind").toString(), QStringLiteral("stale"));
            QCOMPARE(client.devices()->currentTimeText(), QString());
            for (const char* tab : {"general", "appearance", "navigation", "chat", "notifications", "privacy", "security", "data", "cache"}) {
                const bool restoreLabelFolders = QLatin1String(tab) == QLatin1String("navigation");
                if (restoreLabelFolders) client.settings()->setShowLabelFolders(true);
                client.openSettings(tab);
                shot(QString("settings_%1_%2").arg(tab, suffix));
                client.ui()->setShowSettingsModal(false);
                if (restoreLabelFolders) client.settings()->setShowLabelFolders(false);
            }
            client.ui()->openAddFriend();
            shot("add_friend_" + suffix);
            client.ui()->closeAddFriend();
            client.ui()->openCreateGroup();
            shot("create_group_" + suffix);
            client.ui()->closeCreateGroup();
            client.ui()->openCreatePollModal();
            shot("create_poll_" + suffix);
            client.ui()->closeCreatePollModal();
            client.ui()->openGroupCallPicker("g-gallery");
            shot("call_picker_" + suffix);
            client.ui()->closeGroupCallPicker();
            client.setCurrentNavigationTab("contacts");
            shot("contacts_" + suffix);
            client.setCurrentNavigationTab("messages");
            client.viewProfile("u-gallery");
            shot("profile_" + suffix);
            client.ui()->setShowUserProfileModal(false);
            client.selectConversation("g-gallery", "Fixture Team", "");
            client.ui()->setShowConversationInfo(true);
            shot("group_composite_" + suffix);
            client.ui()->setShowConversationInfo(false);
            client.selectConversation("u-gallery", "Fixture Gallery", "");
            client.groupAdmin()->openManage("g-gallery");
            QTest::qWait(100);
            client.groupAdmin()->applyLinkDetailForTesting(QJsonObject{{"link", "https://zalo.me/g/fixture01"}, {"enabled", 1}});
            client.groupAdmin()->applyPendingForTesting(QJsonObject{{"users", QJsonArray{
                QJsonObject{{"uid", "u-req1"}, {"dpn", "Fixture Request"}}}}});
            client.groupAdmin()->applyBlockedForTesting(QJsonObject{{"blocked_members", QJsonArray{}}});
            shot("group_manage_" + suffix);
            client.groupAdmin()->closeManage();
            client.groupAdmin()->openJoin("");
            client.groupAdmin()->applyPreviewForTesting("https://zalo.me/g/fixture02", QJsonObject{
                {"groupId", "g-preview"}, {"name", "Fixture Club"}, {"desc", "Neutral fixture group"}, {"totalMember", 12},
                {"currentMems", QJsonArray{QJsonObject{{"id", "u-a"}, {"dName", "A"}}, QJsonObject{{"id", "u-b"}, {"dName", "B"}}}}});
            shot("group_join_" + suffix);
            client.groupAdmin()->closeJoin();
            client.labels()->applyServer(QJsonObject{{"version", 1}, {"labelData", QJsonArray{
                QJsonObject{{"id", 1}, {"text", "Fixture A"}, {"color", "#D91B1B"}, {"offset", 0}, {"conversations", QJsonArray{"u-gallery"}}},
                QJsonObject{{"id", 2}, {"text", "Fixture B"}, {"color", "#4BC377"}, {"offset", 1}, {"conversations", QJsonArray{}}}}}});
            client.labels()->setManageOpen(true);
            shot("labels_" + suffix);
            client.labels()->setManageOpen(false);
            client.ui()->setShowShortcutsHelp(true);
            QTRY_VERIFY(window->findChild<QQuickItem*>("shortcutsDialogCard") != nullptr);
            shot("shortcuts_" + suffix);
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(!client.ui()->showShortcutsHelp());
            client.openWelcomeScreen();
            QQuickItem* welcome = nullptr;
            QTRY_VERIFY((welcome = window->findChild<QQuickItem*>("welcomeArea")) != nullptr);
            QCOMPARE(welcome->property("totalSlides").toInt(), 14);
            welcome->setProperty("currentSlide", 5);
            shot("welcome_keys_" + suffix);
            QQuickItem* welcomeShortcuts = nullptr;
            QTRY_VERIFY((welcomeShortcuts = welcomeSlideButton(window, 0)) != nullptr);
            QVERIFY(QMetaObject::invokeMethod(welcomeShortcuts, "clicked"));
            QTRY_VERIFY(client.ui()->showShortcutsHelp());
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(!client.ui()->showShortcutsHelp());
            client.selectConversation("u-gallery", "Fixture Gallery", "");
            client.openShareCard("u-gallery", "Fixture Gallery");
            shot("share_card_" + suffix);
            client.ui()->closeForwardModal();
            client.appLock()->setPasscode("", "9753");
            client.appLock()->lock();
            shot("lock_" + suffix);
            QVERIFY(client.appLock()->unlock("9753"));
            QVERIFY(client.appLock()->removePasscode("9753"));
            auto* chat = window->findChild<QQuickItem*>("chatArea");
            QVERIFY(chat != nullptr);
            QVERIFY(QMetaObject::invokeMethod(chat, "openReactionDetails", Q_ARG(QString, QStringLiteral("9104")),
                                              Q_ARG(QQuickItem*, chat)));
            shot("reactions_" + suffix);
            if (auto* menu = chat->findChild<QObject*>(QStringLiteral("reactionDetailsPopup"))) QMetaObject::invokeMethod(menu, "close");
            QVERIFY(QMetaObject::invokeMethod(chat, "openViewer", Q_ARG(QString, QStringLiteral("9105"))));
            shot("viewer_" + suffix);
            QTest::keyClick(window, Qt::Key_Escape);
            QTest::qWait(100);
            client.setCurrentNavigationTab("kiki");
            QTRY_VERIFY(window->findChild<QQuickItem*>("kikiView") != nullptr);
            shot("kiki_" + suffix);
            client.setCurrentNavigationTab("messages");
            for (const char* tab : {"profile", "catalog", "autoreply", "package"}) {
                client.business()->setTab(QString::fromLatin1(tab));
                client.ui()->setShowBusinessToolsModal(true);
                shot(QStringLiteral("business_%1_").arg(QLatin1String(tab)) + suffix);
            }
            client.ui()->closeBusinessTools();
            client.business()->setTab(QStringLiteral("profile"));
            if (auto* notice = window->findChild<QQuickItem*>("noticeBox")) notice->setVisible(false);
        }
        themeMgr.setThemeMode(1);
        client.setCurrentNavigationTab("messages");
        client.selectConversation("u-gallery", "Fixture Gallery", "");
        client.ui()->setShowConversationInfo(false);
        for (const QSize& s : {QSize(1920, 1080), QSize(1280, 800), QSize(960, 1080), QSize(683, 768),
                               QSize(520, 480), QSize(380, 420)}) {
            window->resize(s);
            shot(QString("responsive_%1x%2").arg(s.width()).arg(s.height()));
        }
        client.ui()->setShowConversationInfo(true);
        for (const QSize& s : {QSize(1280, 800), QSize(760, 700), QSize(560, 600)}) {
            window->resize(s);
            shot(QString("responsive_info_%1x%2").arg(s.width()).arg(s.height()));
        }
        client.ui()->setShowConversationInfo(false);
        window->resize(1280, 800);

        if (window->findChild<QObject*>("sidebar")) {
            themeMgr.setThemeMode(1);
            window->resize(1100, 760);
            shot("sidebar_tabs_dark");
            client.openWelcomeScreen();
            window->resize(380, 600);
            shot("sidebar_tabs_compact_dark");
            window->resize(1100, 760);
            client.selectConversation("u-gallery", "Fixture Gallery", "");
            client.applyGroupInfoForTesting(QJsonObject{{"g-dir", QJsonObject{{"name", "Fixture Directory Group"}, {"totalMember", 4}}}});
            client.conversationModel()->setSearchFilter("fixture");
            client.peopleSearch()->setQuery("fixture");
            client.peopleSearch()->runNow();
            client.messageSearch()->setQuery("fixture");
            client.messageSearch()->runNow();
            shot("sidebar_search_dark");
            {
                QObject* sidebar = window->findChild<QObject*>("sidebar");
                auto* tabBar = window->findChild<QQuickItem*>("searchTabBar");
                auto* peopleList = window->findChild<QQuickItem*>("peopleHitList");
                auto* messageList = window->findChild<QQuickItem*>("messageHitList");
                QVERIFY(tabBar && peopleList && messageList);
                QVERIFY(tabBar->isVisible());
                QVERIFY(client.peopleSearch()->count() > 0);
                const QString firstTab = sidebar->property("searchTab").toString();
                QVERIFY(firstTab == "chats" || firstTab == "people");
                auto clickTab = [&](const char* name) {
                    auto* tab = window->findChild<QQuickItem*>(name);
                    QVERIFY(tab != nullptr && tab->isVisible());
                    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                                      tab->mapToScene(QPointF(tab->width() / 2, tab->height() / 2)).toPoint());
                    QTest::qWait(50);
                };
                clickTab("searchTab_people");
                QCOMPARE(sidebar->property("searchTab").toString(), QString("people"));
                QVERIFY(peopleList->isVisible());
                QVERIFY(!messageList->isVisible());
                clickTab("searchTab_messages");
                QCOMPARE(sidebar->property("searchTab").toString(), QString("messages"));
                QVERIFY(!peopleList->isVisible());
                auto* empty = window->findChild<QQuickItem*>("conversationsEmptyState");
                QVERIFY(empty != nullptr);
                QCOMPARE(messageList->isVisible(), client.messageSearch()->count() > 0);
                QCOMPARE(empty->isVisible(), client.messageSearch()->count() == 0);
                shot("sidebar_search_messages_dark");
                client.peopleSearch()->clear();
                QTest::qWait(50);
                QCOMPARE(sidebar->property("searchTab").toString(), QString("messages"));
            }
            client.conversationModel()->setSearchFilter("");
            client.peopleSearch()->clear();
            client.messageSearch()->clear();

            client.setHiddenPinHashForTesting(HiddenChats::pinDigest("2468"));
            client.openWelcomeScreen();
            client.setHiddenThreadsForTesting({"u-gallery"});
            client.conversationModel()->setSearchFilter("2468");
            client.hiddenSearch()->setQuery("2468");
            client.hiddenSearch()->runNow();
            shot("sidebar_hidden_search_dark");
            QCOMPARE(client.hiddenSearch()->count(), 1);
            client.conversationModel()->setSearchFilter("");
            client.hiddenSearch()->clear();
            QTest::qWait(50);
            QCOMPARE(window->findChild<QObject*>("sidebar")->property("searchTab").toString(), QString("chats"));
            QTRY_VERIFY(window->findChild<QQuickItem*>("searchTabBar") == nullptr);
            client.requestHiddenFlow("hide", "u-gallery", false);
            QObject* pinPopup = window->findChild<QObject*>("hiddenPinPopup");
            QVERIFY(pinPopup != nullptr);
            QVERIFY(pinPopup->property("opened").toBool());
            shot("hidden_pin_dark");
            QVERIFY(QMetaObject::invokeMethod(pinPopup, "close"));
            client.setHiddenThreadsForTesting({});
            client.setHiddenPinHashForTesting(QString());
            client.selectConversation("u-gallery", "Fixture Gallery", "");
        }

        client.settings()->setShowLabelFolders(true);
        client.settings()->setLabelFolderShowCount(true);
        client.setCurrentNavigationTab("messages");
        window->resize(1100, 760);
        themeMgr.setThemeMode(1);
        shot("rail_dark");
        client.settings()->setLabelFolderStyle(QStringLiteral("squircle"));
        shot("rail_squircle_dark");
        client.settings()->setLabelFolderStyle(QStringLiteral("glass"));
        shot("rail_glass_dark");
        themeMgr.setThemeMode(0);
        client.settings()->setLabelFolderStyle(QStringLiteral("classic"));
        shot("rail_light");
        client.settings()->setLabelFolderStyle(QStringLiteral("outline"));
        shot("rail_outline_light");
        client.settings()->setLabelFolderStyle(QStringLiteral("classic"));
        client.settings()->setLabelFolderShowCount(false);
        client.settings()->setShowLabelFolders(false);

        themeMgr.setThemeMode(0);
        client.settings()->setNotifySound(false);
        QFile::remove(picPath);
    }

    void testMediaImageProviderScalesLocalFile() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString file = tmp.filePath("photo.png");
        QImage src(800, 400, QImage::Format_RGB32);
        src.fill(Qt::darkCyan);
        QVERIFY(src.save(file));

        AvatarImageProvider provider(false);
        QQuickImageResponse* response = provider.requestImageResponse(QUrl::fromLocalFile(file).toString(), QSize(320, 0));
        QVERIFY(response);
        QSignalSpy finished(response, &QQuickImageResponse::finished);
        QVERIFY(finished.wait(5000));
        QQuickTextureFactory* factory = response->textureFactory();
        QVERIFY(factory);
        const QImage out = factory->image();
        QCOMPARE(out.width(), 320);
        QCOMPARE(out.height(), 160);
        delete factory;
        delete response;
    }

    void testMediaImageProviderReportsFailureReason() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        AvatarImageProvider provider(false);
        QQuickImageResponse* response = provider.requestImageResponse(
            QUrl::fromLocalFile(tmp.filePath("missing.png")).toString(), QSize(320, 0));
        QVERIFY(response);
        QSignalSpy finished(response, &QQuickImageResponse::finished);
        QVERIFY(finished.wait(5000));
        QVERIFY(response->errorString().startsWith("cannot read"));
        delete response;
    }

    void syncMsgType20IsTextNotSkipped() {
        using Zalos::Core::Sync::MobileHistorySync;
        MobileHistorySync::BackupConversation conv;
        conv.plainId = "1001";
        conv.isGroup = false;
        MobileHistorySync::BackupRow row;
        row.globalMsgId = "5001";
        row.cliMsgId = "c5001";
        row.msgType = 20;
        row.text = "xin chào";
        row.senderId = "1001";
        row.ts = 1700000000000LL;
        conv.rows.append(row);
        const QHash<QString, QString> ids{{"1001", "9001"}};
        int skipped = 0;
        QHash<QString, int> reasons;
        const QJsonArray out = MobileHistorySync::toMessages(conv, ids, "1111", "u-me-fixture", &skipped, 0, -1, &reasons);
        QCOMPARE(out.size(), 1);
        QCOMPARE(skipped, 0);
        QVERIFY(reasons.isEmpty());
    }

    void testWheelBoostScalesTouchpadOnly() {
        using Zalos::Core::Platform::WheelBoost;
        struct Recorder : QObject {
            QList<QPoint> pixel;
            QList<QPoint> angle;
            bool event(QEvent* e) override {
                if (e->type() != QEvent::Wheel) return QObject::event(e);
                auto* w = static_cast<QWheelEvent*>(e);
                pixel << w->pixelDelta();
                angle << w->angleDelta();
                w->accept();
                return true;
            }
        } target;
        WheelBoost boost;
        target.installEventFilter(&boost);
        auto send = [&target](QPoint pixel, QPoint angle, Qt::ScrollPhase phase) {
            QWheelEvent e(QPointF(10, 10), QPointF(10, 10), pixel, angle, Qt::NoButton, Qt::NoModifier, phase, false);
            e.setAccepted(false);
            QCoreApplication::sendEvent(&target, &e);
            return e.isAccepted();
        };

        QVERIFY(send({0, -30}, {0, -30}, Qt::ScrollUpdate));
        QCOMPARE(target.pixel.last(), QPoint(0, -75));
        QCOMPARE(target.angle.last(), QPoint(0, -50));

        target.pixel.clear();
        send({}, {}, Qt::ScrollBegin);
        for (int i = 0; i < 4; ++i) send({0, 1}, {0, 1}, Qt::ScrollUpdate);
        int total = 0;
        for (const QPoint& p : std::as_const(target.pixel)) total += p.y();
        QCOMPARE(total, 10);

        send({}, {0, 120}, Qt::NoScrollPhase);
        QCOMPARE(target.angle.last(), QPoint(0, 120));
        send({0, 15}, {0, 120}, Qt::NoScrollPhase);
        QCOMPARE(target.pixel.last(), QPoint(0, 15));
        QCOMPARE(target.angle.last(), QPoint(0, 120));

        QStyleHints* hints = QGuiApplication::styleHints();
        const int original = hints->wheelScrollLines();
        hints->setWheelScrollLines(3);
        WheelBoost::applyWheelScrollLines(hints);
        QCOMPARE(hints->wheelScrollLines(), WheelBoost::kMinWheelScrollLines);
        hints->setWheelScrollLines(8);
        WheelBoost::applyWheelScrollLines(hints);
        QCOMPARE(hints->wheelScrollLines(), 8);
        hints->setWheelScrollLines(original);
    }

    void testSmoothScrollCoversTheSameDistanceAtAnyPace() {
        using Zalos::Core::Platform::SmoothScroll;
        QCOMPARE(SmoothScroll::wheelDistance(-120, 5), 120.0);
        QCOMPARE(SmoothScroll::wheelDistance(15, 5), -15.0);
        QCOMPARE(SmoothScroll::stepFor(100, 0, 30), 0.0);
        QVERIFY(SmoothScroll::stepFor(100, 90, SmoothScroll::kWheelTauMs) > 94.0);
        const qreal half = SmoothScroll::stepFor(100, 8, 30);
        QVERIFY(qAbs(half + SmoothScroll::stepFor(100 - half, 8, 30) - SmoothScroll::stepFor(100, 16, 30)) < 0.001);

        QQmlEngine engine;
        QQmlComponent comp(&engine);
        comp.setData("import QtQuick\nimport Zalos\nWindow { width: 300; height: 300; visible: true\n"
                     "  ListView { id: view; objectName: \"list\"; anchors.fill: parent; topMargin: 10; bottomMargin: 5\n"
                     "    property bool scrolling: view.ZScroll.scrolling\n"
                     "    property int ended: 0\n"
                     "    ZScroll.smooth: true\n"
                     "    ZScroll.onScrollEnded: view.ended++\n"
                     "    boundsBehavior: Flickable.StopAtBounds\n"
                     "    model: 200; delegate: Item { width: 300; height: 40 } } }",
                     QUrl());
        std::unique_ptr<QObject> root(comp.create());
        QVERIFY2(root, qPrintable(comp.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.get());
        QVERIFY(window);
        auto* list = window->findChild<QQuickItem*>("list");
        QVERIFY(list);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        const auto y = [list]() { return list->property("contentY").toReal(); };
        const auto scrolling = [list]() { return list->property("scrolling").toBool(); };

        ulong stamp = 1000;
        const auto wheel = [&](int angle, int pixel = 0, Qt::ScrollPhase phase = Qt::NoScrollPhase, int gap = 8) {
            QWheelEvent e(QPointF(150, 150), window->mapToGlobal(QPointF(150, 150)), QPoint(0, pixel), QPoint(0, angle),
                          Qt::NoButton, Qt::NoModifier, phase, false,
                          phase == Qt::NoScrollPhase ? Qt::MouseEventNotSynthesized : Qt::MouseEventSynthesizedBySystem);
            e.setTimestamp(stamp += gap);
            QCoreApplication::sendEvent(window, &e);
        };
        const qreal notch = SmoothScroll::wheelDistance(-120, QGuiApplication::styleHints()->wheelScrollLines());

        list->setProperty("contentY", 1000.0);
        for (const int gap : {0, 20, 60, 150}) {
            const qreal from = y();
            const int ended = list->property("ended").toInt();
            for (int i = 0; i < 5; ++i) {
                wheel(-120);
                if (gap) QTest::qWait(gap);
            }
            QVERIFY(scrolling());
            QTRY_VERIFY(!scrolling());
            QCOMPARE(y() - from, 5 * notch);
            QVERIFY(list->property("ended").toInt() > ended);
        }

        qreal from = y();
        for (int i = 0; i < 16; ++i) wheel(15);
        QTRY_VERIFY(!scrolling());
        QCOMPARE(y() - from, -2 * notch);

        from = y();
        wheel(-120);
        wheel(-120);
        wheel(120);
        QTRY_VERIFY(!scrolling());
        QCOMPARE(y() - from, -notch);

        wheel(-120);
        list->setProperty("contentY", 500.0);
        QVERIFY(!scrolling());
        QTest::qWait(60);
        QCOMPARE(y(), 500.0);

        list->setProperty("contentY", 20.0);
        for (int i = 0; i < 3; ++i) wheel(120);
        QTRY_VERIFY(!scrolling());
        QCOMPARE(y(), -10.0);
        wheel(120);
        QVERIFY(!scrolling());

        const auto swipe = [&](int restMs) {
            wheel(0, 0, Qt::ScrollBegin);
            for (int i = 0; i < 12; ++i) wheel(-20, -20, Qt::ScrollUpdate);
            wheel(0, 0, Qt::ScrollEnd, restMs);
        };
        list->setProperty("contentY", 1000.0);
        swipe(300);
        QTRY_VERIFY(!scrolling());
        const qreal dragged = y() - 1000.0;
        QVERIFY2(dragged > 100 && dragged < 260, qPrintable(QString::number(dragged)));

        list->setProperty("contentY", 1000.0);
        swipe(8);
        QVERIFY(scrolling());
        QTRY_VERIFY_WITH_TIMEOUT(!scrolling(), 6000);
        QVERIFY2(y() - 1000.0 > dragged + 300, qPrintable(QString::number(y() - 1000.0)));

        QCOMPARE(SmoothScroll::joinedVelocity(2, 0, 0), 2.0);
        QCOMPARE(SmoothScroll::joinedVelocity(2, 1.5, 0), 3.5);
        QCOMPARE(SmoothScroll::joinedVelocity(-2, -1.5, 0), -3.5);
        QCOMPARE(SmoothScroll::joinedVelocity(-2, 1.5, 0), -2.0);
        QCOMPARE(SmoothScroll::joinedVelocity(7, 7, 0), SmoothScroll::kMaxFlingVelocity);
        QVERIFY(SmoothScroll::joinedVelocity(2, 1.5, 3000) < 2.001);
        const auto drag = [&](int step) {
            wheel(0, 0, Qt::ScrollBegin);
            for (int i = 0; i < 6; ++i) wheel(-step, -step, Qt::ScrollUpdate);
            wheel(0, 0, Qt::ScrollEnd);
        };
        list->setProperty("contentY", 1000.0);
        drag(8);
        QTRY_VERIFY_WITH_TIMEOUT(!scrolling(), 6000);
        const qreal once = y() - 1000.0;
        list->setProperty("contentY", 1000.0);
        drag(8);
        drag(8);
        QTRY_VERIFY_WITH_TIMEOUT(!scrolling(), 6000);
        const qreal twice = y() - 1000.0;
        QVERIFY2(twice > once * 1.7, qPrintable(QStringLiteral("%1 %2").arg(once).arg(twice)));
        list->setProperty("contentY", 3000.0);
        drag(8);
        drag(-8);
        QTRY_VERIFY_WITH_TIMEOUT(!scrolling(), 6000);
        QVERIFY2(y() < 3000.0, qPrintable(QString::number(y())));

        list->setProperty("contentY", 1000.0);
        swipe(8);
        QTest::qWait(60);
        QVERIFY(scrolling());
        QTest::mousePress(window, Qt::LeftButton, {}, QPoint(150, 150));
        const qreal held = y();
        QTest::qWait(80);
        QCOMPARE(y(), held);
        QTest::mouseRelease(window, Qt::LeftButton, {}, QPoint(150, 150));
        QTRY_VERIFY(!scrolling());
    }

    void testMiddleAutoScrollHoldAndToggle() {
        using Zalos::Core::Platform::MiddleAutoScroll;
        QCOMPARE(MiddleAutoScroll::stepFor(0), 0.0);
        QCOMPARE(MiddleAutoScroll::stepFor(MiddleAutoScroll::kDeadZone), 0.0);
        QVERIFY(MiddleAutoScroll::stepFor(60) > 0);
        QCOMPARE(MiddleAutoScroll::stepFor(-60), -MiddleAutoScroll::stepFor(60));
        QVERIFY(MiddleAutoScroll::stepFor(150) > MiddleAutoScroll::stepFor(60));
        QCOMPARE(MiddleAutoScroll::stepFor(5000), MiddleAutoScroll::kMaxStep);

        QQmlEngine engine;
        QQmlComponent comp(&engine);
        comp.setData("import QtQuick\nWindow { width: 300; height: 300; visible: true\n"
                     "  Flickable { objectName: \"list\"; anchors.fill: parent; contentHeight: 4000\n"
                     "    Rectangle { width: 300; height: 4000 } }\n"
                     "  Rectangle { objectName: \"cover\"; x: 0; y: 250; width: 300; height: 50 } }",
                     QUrl());
        std::unique_ptr<QObject> root(comp.create());
        QVERIFY2(root, qPrintable(comp.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.get());
        QVERIFY(window);
        auto* list = window->findChild<QQuickItem*>("list");
        QVERIFY(list);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        MiddleAutoScroll autoScroll;
        window->installEventFilter(&autoScroll);
        QCOMPARE(MiddleAutoScroll::scrollableAt(window->contentItem(), QPointF(150, 100)), list);
        QCOMPARE(MiddleAutoScroll::scrollableAt(window->contentItem(), QPointF(150, 270)), nullptr);

        QTest::mousePress(window, Qt::MiddleButton, {}, QPoint(150, 270));
        QVERIFY(!autoScroll.active());
        QTest::mouseRelease(window, Qt::MiddleButton, {}, QPoint(150, 270));

        QTest::mousePress(window, Qt::MiddleButton, {}, QPoint(150, 100));
        QVERIFY(autoScroll.active());
        QTest::mouseMove(window, QPoint(150, 200));
        QTRY_VERIFY(list->property("contentY").toReal() > 50);
        QTest::mouseRelease(window, Qt::MiddleButton, {}, QPoint(150, 200));
        QVERIFY(!autoScroll.active());
        const qreal stopped = list->property("contentY").toReal();
        QTest::qWait(80);
        QCOMPARE(list->property("contentY").toReal(), stopped);

        QTest::mousePress(window, Qt::MiddleButton, {}, QPoint(150, 150));
        QTest::mouseRelease(window, Qt::MiddleButton, {}, QPoint(150, 150));
        QVERIFY(autoScroll.active());
        QTest::mouseMove(window, QPoint(150, 20));
        QTRY_VERIFY(list->property("contentY").toReal() < stopped);
        QTRY_COMPARE(list->property("contentY").toReal(), 0.0);
        QTest::mouseClick(window, Qt::LeftButton, {}, QPoint(150, 20));
        QVERIFY(!autoScroll.active());

        QTest::mousePress(window, Qt::MiddleButton, {}, QPoint(150, 150));
        QTest::mouseRelease(window, Qt::MiddleButton, {}, QPoint(150, 150));
        QVERIFY(autoScroll.active());
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(!autoScroll.active());
    }

    void testShortcutTableAndPasscodeLock() {
        using Zalos::Core::Platform::AppLock;
        using Zalos::Core::Platform::ShortcutMap;
        QTemporaryDir config;
        QFile custom(config.path() + "/shortcuts-custom.json");
        QVERIFY(custom.open(QIODevice::WriteOnly));
        const QJsonArray overrides{
            QJsonObject{{"command", "chat.next"}, {"keys", QJsonArray{"Alt+J"}}},
            QJsonObject{{"command", "app.quit"}, {"keys", QJsonArray{}}},
            QJsonObject{{"command", "made.up"}, {"keys", QJsonArray{"Ctrl+Y"}}},
            QJsonObject{{"command", "edit.copy"}, {"keys", QJsonArray{"Ctrl+Y"}}},
            QJsonObject{{"command", "chat.previous"}, {"keys", QJsonArray{"not a key ###"}}}};
        custom.write(QJsonDocument(overrides).toJson());
        custom.close();
        ShortcutMap map;
        map.load(config.path());
        QCOMPARE(map.keys("chat.next"), QStringList({"Alt+J"}));
        QVERIFY(map.keys("app.quit").isEmpty());
        QVERIFY(map.keys("made.up").isEmpty());
        QCOMPARE(map.keys("edit.copy"), QStringList({"Ctrl+C"}));
        QCOMPARE(map.keys("composer.voice"), QStringList({"Ctrl+Shift+R"}));
        QCOMPARE(map.keys("composer.replyPrevious"), QStringList({"Ctrl+Up"}));
        QCOMPARE(map.keys("composer.replyNext"), QStringList({"Ctrl+Down"}));
        QCOMPARE(map.keys("app.shortcuts"), QStringList({"Ctrl+/"}));
        QVERIFY(QFile::exists(config.path() + "/shortcuts-default.json"));
        QCOMPARE(map.all().size(), map.commands().size());

        {
            AppLock lock;
            if (lock.hasPasscode()) QSKIP("a passcode from another run is set in this profile");
            QVERIFY(!lock.isEventFilterInstalledForTesting());
            QVERIFY(!lock.locked());
            QVERIFY(!lock.setPasscode("", "12"));
            QVERIFY(lock.setPasscode("", "2468"));
            QVERIFY(!lock.isEventFilterInstalledForTesting());
            lock.setAutoLockMinutes(5);
            QVERIFY(lock.isEventFilterInstalledForTesting());
            QVERIFY(!lock.setPasscode("0000", "1357"));
            lock.lock();
            QVERIFY(lock.locked());
            QVERIFY(!lock.isEventFilterInstalledForTesting());
            for (int i = 0; i < AppLock::kFreeAttempts; ++i) QVERIFY(!lock.unlock("0000"));
            QVERIFY(lock.retryAfterSeconds() > 0);
            QVERIFY(!lock.unlock("2468"));
        }
        {
            AppLock lock;
            QVERIFY(lock.locked());
            QVERIFY(lock.retryAfterSeconds() > 0);
            QVERIFY(!lock.unlock("2468"));
        }
        QSettings().remove("lock/blockedUntil");
        {
            AppLock lock;
            QVERIFY(lock.hasPasscode());
            QVERIFY(lock.locked());
            QVERIFY(lock.unlock("2468"));
            QVERIFY(!QSettings().contains("lock/failures"));
            QVERIFY(lock.isEventFilterInstalledForTesting());
            lock.setCallActive(true);
            QVERIFY(lock.callActive());
            lock.lockForSleep();
            QVERIFY(lock.locked());
            QVERIFY(lock.unlock("2468"));
            lock.setCallActive(false);
            lock.setAutoLockMinutes(0);
            lock.lockForSleep();
            QVERIFY(!lock.locked());
            lock.setAutoLockMinutes(5);
            QVERIFY(lock.isEventFilterInstalledForTesting());
            QVERIFY(!lock.removePasscode("0000"));
            QVERIFY(lock.removePasscode("2468"));
            QVERIFY(!lock.hasPasscode());
            QVERIFY(!lock.isEventFilterInstalledForTesting());
            QVERIFY(lock.setPasscode("", "1357"));
            lock.lock();
            QVERIFY(!lock.unlock("0000"));
            QVERIFY(QSettings().contains("lock/failures"));
            lock.forgetPasscode();
            QVERIFY(!lock.hasPasscode());
            QVERIFY(!lock.locked());
            QVERIFY(!QSettings().contains("lock/failures"));
            lock.setAutoLockMinutes(0);
        }
        QSettings settings;
        QVERIFY(!settings.contains("lock/hash"));
    }

    void testSystemSoundsAutostartAndTray() {
        using Zalos::Core::Platform::SoundEngine;
        QTemporaryDir data;
        QDir root(data.path());
        QVERIFY(root.mkpath("sounds/fixture/stereo"));
        QVERIFY(root.mkpath("sounds/alsa"));
        auto touch = [&](const QString& rel, const QByteArray& body = "x") {
            QFile f(root.filePath(rel));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(body);
        };
        touch("sounds/fixture/index.theme", "[Sound Theme]\nName=Fixture Theme\n");
        touch("sounds/fixture/stereo/message-new-instant.oga");
        touch("sounds/fixture/stereo/phone-incoming-call.oga");
        touch("sounds/fixture/stereo/audio-channel-front-left.oga");
        touch("sounds/fixture/stereo/message-new-instant.oga.license");
        touch("sounds/alsa/Front_Center.wav");
        const QByteArray oldDirs = qgetenv("XDG_DATA_DIRS");
        const QByteArray oldHome = qgetenv("XDG_DATA_HOME");
        qputenv("XDG_DATA_DIRS", data.path().toUtf8());
        qputenv("XDG_DATA_HOME", (data.path() + "/none").toUtf8());
        const QVariantList sounds = SoundEngine::systemSounds();
        qputenv("XDG_DATA_DIRS", oldDirs);
        if (oldHome.isEmpty()) qunsetenv("XDG_DATA_HOME"); else qputenv("XDG_DATA_HOME", oldHome);
        QCOMPARE(sounds.size(), 2);
        const QVariantMap first = sounds.first().toMap();
        QVERIFY(first.value("key").toString().startsWith("system:"));
        QVERIFY(first.value("label").toString().startsWith("Fixture Theme · "));
        const QString key = first.value("key").toString();
        QVERIFY(SoundEngine::isValidKey("notification", key));
        QVERIFY(!SoundEngine::isValidKey("notification", "system:/no/such/file.oga"));
        QVERIFY(SoundEngine::isValidKey("ringtone", "classic"));
        QVERIFY(!SoundEngine::isValidKey("ringtone", "pop"));

        QTemporaryDir config;
        {
            const QByteArray oldConfig = qgetenv("XDG_CONFIG_HOME");
            auto restoreConfig = qScopeGuard([&] { if (oldConfig.isEmpty()) qunsetenv("XDG_CONFIG_HOME"); else qputenv("XDG_CONFIG_HOME", oldConfig); });
            qputenv("XDG_CONFIG_HOME", config.path().toUtf8());
            ZaloClient client;
            QCOMPARE(Zalos::Core::Platform::Autostart::filePath(), config.path() + "/autostart/zalos.desktop");
            QVERIFY(!client.autostart()->enabled());
            client.autostart()->setEnabled(true);
            QVERIFY(client.autostart()->enabled());
            QFile entry(Zalos::Core::Platform::Autostart::filePath());
            QVERIFY(entry.open(QIODevice::ReadOnly));
            const QByteArray text = entry.readAll();
            QVERIFY(text.contains("Exec=\""));
            QVERIFY(text.contains("--autostart"));
            client.autostart()->setEnabled(false);
            QVERIFY(!QFile::exists(Zalos::Core::Platform::Autostart::filePath()));
            QVERIFY(client.settings()->closeToTray());
        }

        QTemporaryDir snapData;
        qputenv("SNAP", "/snap/zalos/1");
        qputenv("SNAP_NAME", "zalos");
        qputenv("SNAP_USER_DATA", snapData.path().toUtf8());
        {
            ZaloClient client;
            QCOMPARE(Zalos::Core::Platform::Autostart::filePath(), snapData.path() + "/.config/autostart/zalos.desktop");
            client.autostart()->setEnabled(true);
            QFile entry(Zalos::Core::Platform::Autostart::filePath());
            QVERIFY(entry.open(QIODevice::ReadOnly));
            const QByteArray text = entry.readAll();
            QVERIFY(text.contains("Exec=\"zalos\" --autostart"));
            QVERIFY(!text.contains("/snap/zalos/1"));
            client.autostart()->setEnabled(false);
            QVERIFY(!QFile::exists(Zalos::Core::Platform::Autostart::filePath()));
        }
        qunsetenv("SNAP");
        qunsetenv("SNAP_NAME");
        qunsetenv("SNAP_USER_DATA");
    }

    void testBusinessToolsNavigation() {
        ZaloClient client;
        QCOMPARE(client.ui()->showBusinessToolsModal(), false);

        client.business()->open();
        QCOMPARE(client.ui()->showBusinessToolsModal(), true);
        QCOMPARE(client.business()->tab(), QStringLiteral("profile"));

        client.business()->openCatalog();
        QCOMPARE(client.ui()->showBusinessToolsModal(), true);
        QCOMPARE(client.business()->tab(), QStringLiteral("catalog"));

        client.business()->openAutoReply();
        QCOMPARE(client.ui()->showBusinessToolsModal(), true);
        QCOMPARE(client.business()->tab(), QStringLiteral("autoreply"));

        client.business()->openPackage();
        QCOMPARE(client.ui()->showBusinessToolsModal(), true);
        QCOMPARE(client.business()->tab(), QStringLiteral("package"));

        client.ui()->closeBusinessTools();
        QCOMPARE(client.ui()->showBusinessToolsModal(), false);
    }

    void testBusinessViewText() {
        using namespace Zalos::Core::Views;
        QCOMPARE(businessCategoryText(1, true), QStringLiteral("Real Estate"));
        QCOMPARE(businessCategoryText(99, false), QStringLiteral("Dịch vụ khác"));
        QCOMPARE(businessAutoReplyScopeText(0, true), QStringLiteral("Everyone"));
        QCOMPARE(businessAutoReplyScopeText(3, false), QStringLiteral("Bạn bè (trừ một số người)"));

        BusinessProfileView profile;
        profile.apply(QVariantMap{{"pkgId", 0}, {"cate", 5}, {"ctaCatalog", "shop"}}, true);
        QCOMPARE(profile.categoryLabel(), QStringLiteral("Shopping & Retail"));
        QCOMPARE(profile.publicCatalogUrl(), QStringLiteral("https://catalog.zalo.me/shop"));

        BusinessProductView product;
        product.apply(QVariantMap{{"productId", "p1"}, {"price", "1000"}, {"currency", ""}}, QStringLiteral("c1"));
        QCOMPARE(product.catalogId(), QStringLiteral("c1"));
        QCOMPARE(product.priceLabel(), QStringLiteral("1000 ₫"));
        QCOMPARE(product.image(), QString());

        BusinessAutoReplyView rule;
        rule.apply(QVariantMap{{"id", 7}, {"scope", 9}}, false);
        QCOMPARE(rule.ruleId(), qint64(7));
        QCOMPARE(rule.scopeIndex(), 0);
        QCOMPARE(rule.scopeLabel(), QStringLiteral("Mọi người"));
    }

    void testUiFeatureSettingsAndKikiFallback() {
        QSettings settings;
        settings.remove("settings/showBusinessButton");
        settings.remove("settings/showKikiButton");
        settings.remove("render/hardwareAcceleration");

        Zalos::Core::Network::ZaloClient client;
        QCOMPARE(client.settings()->showBusinessButton(), true);
        QCOMPARE(client.settings()->showKikiButton(), true);
        QCOMPARE(client.render()->hardwareAcceleration(), false);

        client.setCurrentNavigationTab(QStringLiteral("kiki"));
        QCOMPARE(client.currentNavigationTab(), QStringLiteral("kiki"));
        client.settings()->setShowKikiButton(false);
        QCOMPARE(client.settings()->showKikiButton(), false);
        QCOMPARE(client.currentNavigationTab(), QStringLiteral("messages"));

        client.ui()->setShowBusinessToolsModal(true);
        QVERIFY(client.ui()->showBusinessToolsModal());
        client.settings()->setShowBusinessButton(false);
        QCOMPARE(client.settings()->showBusinessButton(), false);
        QCOMPARE(client.ui()->showBusinessToolsModal(), false);

        client.render()->setHardwareAcceleration(true);
        QCOMPARE(client.render()->hardwareAcceleration(), true);
        settings.sync();
        QCOMPARE(settings.value("render/hardwareAcceleration").toBool(), true);
        QCOMPARE(Zalos::Core::Platform::RenderProfile::probeSystem().hardwareAcceleration, true);
        client.render()->setHardwareAcceleration(false);
        QCOMPARE(client.render()->hardwareAcceleration(), false);
        settings.sync();
        QCOMPARE(settings.value("render/hardwareAcceleration").toBool(), false);
        QCOMPARE(Zalos::Core::Platform::RenderProfile::probeSystem().hardwareAcceleration, false);

        client.settings()->setShowBusinessButton(true);
        client.settings()->setShowKikiButton(true);
    }

    void testKikiAvailabilityAndInAppLink() {
        const QJsonObject kikiOn{{"features", QJsonObject{
            {"kiki_assistant", QJsonObject{{"enable", 1}, {"h5_url", QStringLiteral("https://example.invalid/kiki")}}},
            {"inapp_payment", QJsonObject{{"action_timeout", 5000}}}}}};

        ZaloClient client;
        ZaloSession* sess = client.apiClient()->session();
        QCOMPARE(client.kikiAvailable(), false);
        QCOMPARE(client.kikiState(), QStringLiteral("idle"));
        client.openKiki();
        QCOMPARE(client.kikiState(), QStringLiteral("error"));

        sess->setServerSettingsForTesting(kikiOn);
        QCOMPARE(client.kikiAvailable(), true);
        QCOMPARE(client.kikiUrl(), QStringLiteral("https://example.invalid/kiki"));
        QCOMPARE(sess->inAppLinkTimeoutMs(), 5000);
        client.openKiki();
        QCOMPARE(client.kikiState(), QStringLiteral("offline"));
        QCOMPARE(sess->inAppLinkWaiterCountForTesting(), 0);
        QVERIFY(!sess->requestInAppLink(QStringLiteral("https://example.invalid/kiki"), nullptr));

        client.setCurrentNavigationTab(QStringLiteral("kiki"));
        sess->setServerSettingsForTesting(QJsonObject{{"features", QJsonObject{
            {"kiki_assistant", QJsonObject{{"enable", 0}, {"h5_url", QStringLiteral("https://example.invalid/kiki")}}}}}});
        QCOMPARE(client.kikiAvailable(), false);
        QCOMPARE(sess->inAppLinkTimeoutMs(), 2000);
        emit client.kikiStateChanged();
        QCOMPARE(client.currentNavigationTab(), QStringLiteral("kiki"));

        sess->setServerSettingsForTesting(QJsonObject{{"features", QJsonObject{
            {"inapp_payment", QJsonObject{{"action_timeout", 500}}}}}});
        QCOMPARE(sess->inAppLinkTimeoutMs(), 2000);

        const QJsonObject payload = ZaloSession::inAppLinkPayload(QStringLiteral("https://example.invalid/kiki"));
        QCOMPARE(payload.value("data").toObject().value("domain").toString(), QStringLiteral("https://example.invalid/kiki"));
        QCOMPARE(payload.keys(), QStringList{QStringLiteral("data")});
        QCOMPARE(ZaloSession::kInAppLinkCmd, 701);

        QString reqId;
        QString url;
        int err = -1;
        QVERIFY(ZaloSession::inAppLinkReplyOf(QJsonObject{{"data", QJsonObject{{"reqId", "req_7"},
            {"data", QJsonObject{{"err", 0}, {"domain", QStringLiteral("https://example.invalid/signed")}}}}}}, &reqId, &err, &url));
        QCOMPARE(reqId, QStringLiteral("req_7"));
        QCOMPARE(err, 0);
        QCOMPARE(url, QStringLiteral("https://example.invalid/signed"));
        QVERIFY(ZaloSession::inAppLinkReplyOf(QJsonObject{{"data", QJsonObject{{"reqId", "req_8"},
            {"data", QJsonObject{{"err", -12}, {"domain", QStringLiteral("https://example.invalid/signed")}}}}}}, &reqId, &err, &url));
        QCOMPARE(err, -12);
        QVERIFY(url.isEmpty());
        QVERIFY(ZaloSession::inAppLinkReplyOf(QJsonObject{{"error_code", 114}, {"data", QJsonObject{{"reqId", "req_9"}}}},
                                              &reqId, &err, &url));
        QCOMPARE(err, 114);
        QVERIFY(!ZaloSession::inAppLinkReplyOf(QJsonObject{{"data", QJsonObject{{"err", 0}}}}, &reqId, &err, &url));

        auto makeFrame = [](int cmd, const QJsonObject& body) {
            QByteArray hdr(4, '\0');
            hdr[0] = 1;
            hdr[1] = static_cast<char>(cmd & 0xFF);
            hdr[2] = static_cast<char>((cmd >> 8) & 0xFF);
            hdr[3] = 0;
            const QByteArray inner = QJsonDocument(body).toJson(QJsonDocument::Compact);
            return hdr + QJsonDocument(QJsonObject{{"encrypt", 0}, {"data", QString::fromUtf8(inner)}}).toJson(QJsonDocument::Compact);
        };
        struct Outcome {
            int calls{0};
            ZaloSession::InAppLinkResult result{ZaloSession::InAppLinkResult::Failed};
            int err{0};
            QString url;
        };
        auto waiter = [](Outcome* out) {
            return [out](ZaloSession::InAppLinkResult result, int code, const QString& link) {
                ++out->calls;
                out->result = result;
                out->err = code;
                out->url = link;
            };
        };

        Outcome okOut;
        const QString okId = sess->addInAppLinkWaiterForTesting(waiter(&okOut), 60000);
        sess->injectWsBinaryForTesting(makeFrame(701, QJsonObject{{"data", QJsonObject{{"reqId", QStringLiteral("req_unknown")},
            {"data", QJsonObject{{"err", 0}, {"domain", QStringLiteral("https://example.invalid/other")}}}}}}));
        QCOMPARE(okOut.calls, 0);
        sess->injectWsBinaryForTesting(makeFrame(701, QJsonObject{{"data", QJsonObject{{"reqId", okId},
            {"data", QJsonObject{{"err", 0}, {"domain", QStringLiteral("https://example.invalid/signed")}}}}}}));
        QCOMPARE(okOut.calls, 1);
        QVERIFY(okOut.result == ZaloSession::InAppLinkResult::Ok);
        QCOMPARE(okOut.url, QStringLiteral("https://example.invalid/signed"));
        QCOMPARE(sess->inAppLinkWaiterCountForTesting(), 0);
        sess->injectWsBinaryForTesting(makeFrame(701, QJsonObject{{"data", QJsonObject{{"reqId", okId},
            {"data", QJsonObject{{"err", 0}, {"domain", QStringLiteral("https://example.invalid/signed")}}}}}}));
        QCOMPARE(okOut.calls, 1);

        Outcome errOut;
        const QString errId = sess->addInAppLinkWaiterForTesting(waiter(&errOut), 60000);
        QVERIFY(errId != okId);
        sess->injectWsBinaryForTesting(makeFrame(701, QJsonObject{{"data", QJsonObject{{"reqId", errId},
            {"data", QJsonObject{{"err", -3}}}}}}));
        QCOMPARE(errOut.calls, 1);
        QVERIFY(errOut.result == ZaloSession::InAppLinkResult::Failed);
        QCOMPARE(errOut.err, -3);
        QVERIFY(errOut.url.isEmpty());

        Outcome emptyOut;
        const QString emptyId = sess->addInAppLinkWaiterForTesting(waiter(&emptyOut), 60000);
        sess->injectWsBinaryForTesting(makeFrame(9001, QJsonObject{{"data", QJsonObject{{"reqId", emptyId},
            {"data", QJsonObject{{"err", 0}}}}}}));
        QCOMPARE(emptyOut.calls, 1);
        QVERIFY(emptyOut.result == ZaloSession::InAppLinkResult::Failed);

        Outcome lateOut;
        sess->addInAppLinkWaiterForTesting(waiter(&lateOut), 10);
        QTRY_COMPARE(lateOut.calls, 1);
        QVERIFY(lateOut.result == ZaloSession::InAppLinkResult::TimedOut);
        QCOMPARE(sess->inAppLinkWaiterCountForTesting(), 0);

        Outcome droppedOut;
        sess->addInAppLinkWaiterForTesting(waiter(&droppedOut), 10);
        client.logout();
        QCOMPARE(sess->inAppLinkWaiterCountForTesting(), 0);
        QTest::qWait(30);
        QCOMPARE(droppedOut.calls, 0);
        QCOMPARE(client.kikiState(), QStringLiteral("idle"));
        QCOMPARE(client.kikiAvailable(), false);
    }

    void testSettingsRoundTripAndUrlPolicy() {
        QSettings settings;
        settings.remove(QStringLiteral("settings/showBusinessButton"));
        settings.remove(QStringLiteral("settings/showKikiButton"));
        settings.remove(QStringLiteral("settings/showLabelFolders"));
        settings.remove(QStringLiteral("settings/labelFolderStyle"));
        settings.remove(QStringLiteral("settings/labelFolderBadge"));
        settings.remove(QStringLiteral("settings/labelFolderShowCount"));
        settings.remove(QStringLiteral("render/hardwareAcceleration"));

        {
            Zalos::Core::Network::ZaloClient writer;
            writer.settings()->setShowBusinessButton(false);
            writer.settings()->setShowKikiButton(false);
            writer.settings()->setShowLabelFolders(true);
            writer.settings()->setLabelFolderStyle(QStringLiteral("squircle"));
            writer.settings()->setLabelFolderStyle(QStringLiteral("invalid-style"));
            writer.settings()->setLabelFolderBadge(QStringLiteral("folder"));
            writer.settings()->setLabelFolderBadge(QStringLiteral("invalid-badge"));
            writer.settings()->setLabelFolderShowCount(true);
            writer.render()->setHardwareAcceleration(true);
        }

        {
            Zalos::Core::Network::ZaloClient reader;
            QCOMPARE(reader.settings()->showBusinessButton(), false);
            QCOMPARE(reader.settings()->showKikiButton(), false);
            QCOMPARE(reader.settings()->showLabelFolders(), true);
            QCOMPARE(reader.settings()->labelFolderStyle(), QStringLiteral("squircle"));
            QCOMPARE(reader.settings()->labelFolderBadge(), QStringLiteral("folder"));
            QCOMPARE(reader.settings()->labelFolderShowCount(), true);
            QVERIFY(!reader.currentDeviceSummary().isEmpty());
            QCOMPARE(reader.render()->hardwareAcceleration(), true);
            reader.settings()->setShowBusinessButton(true);
            reader.settings()->setShowKikiButton(true);
            reader.settings()->setShowLabelFolders(false);
            reader.settings()->setLabelFolderStyle(QStringLiteral("classic"));
            reader.settings()->setLabelFolderBadge(QStringLiteral("initials"));
            reader.settings()->setLabelFolderShowCount(false);
            reader.render()->setHardwareAcceleration(false);

            QTemporaryDir noLaunchers;
            QVERIFY(noLaunchers.isValid());
            const QByteArray oldPath = qgetenv("PATH");
            qputenv("PATH", QFile::encodeName(noLaunchers.path()));
            QSignalSpy noticeSpy(&reader, &Zalos::Core::Network::ZaloClient::notice);
            reader.links()->openExternalUrl(QStringLiteral("javascript:alert(1)"));
            reader.links()->openExternalUrl(QStringLiteral("file:///etc/passwd"));
            qputenv("PATH", oldPath);
            QCOMPARE(noticeSpy.count(), 2);
        }
    }

    void testImageClickOpensPreview() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString p1 = dir.filePath(QStringLiteral("p1.png"));
        const QString p2 = dir.filePath(QStringLiteral("p2.png"));
        QImage img1(16, 16, QImage::Format_RGBA8888);
        img1.fill(Qt::red);
        QVERIFY(img1.save(p1, "PNG"));
        QImage img2(16, 16, QImage::Format_RGBA8888);
        img2.fill(Qt::blue);
        QVERIFY(img2.save(p2, "PNG"));

        ZaloClient client;
        ThemeManager themeMgr;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        ConversationItem conv;
        conv.id = QStringLiteral("u-img-chat");
        conv.name = QStringLiteral("Photo Friend");
        client.conversationModel()->setConversations({conv});
        client.selectConversation(conv.id, conv.name, QString());

        const QString u1 = QUrl::fromLocalFile(p1).toString();
        const QString u2 = QUrl::fromLocalFile(p2).toString();
        MessageItem m1;
        m1.id = QStringLiteral("m-img-1");
        m1.setMessageType(MessageType::Image);
        m1.senderId = conv.id;
        m1.senderName = conv.name;
        m1.setMediaUrl(u1);
        m1.setHref(u1);
        m1.ts = 1700000000000LL;
        MessageItem m2;
        m2.id = QStringLiteral("m-img-2");
        m2.setMessageType(MessageType::Image);
        m2.senderId = conv.id;
        m2.senderName = conv.name;
        m2.setMediaUrl(u2);
        m2.setHref(u2);
        m2.ts = 1700001000000LL;
        client.messageModel()->mergeMessages(conv.id, {m1, m2});

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto findItems = [&](const QString& name) {
            QList<QQuickItem*> out;
            std::function<void(QQuickItem*)> walk = [&](QQuickItem* item) {
                if (!item) return;
                if (item->objectName() == name) out.append(item);
                for (QQuickItem* c : item->childItems()) walk(c);
            };
            walk(window->contentItem());
            return out;
        };
        QTRY_VERIFY_WITH_TIMEOUT(findItems(QStringLiteral("mediaClickArea")).size() >= 2, 2000);
        const auto areas = findItems(QStringLiteral("mediaClickArea"));
        QQuickItem* target = areas.last();
        QTRY_VERIFY_WITH_TIMEOUT(target->isVisible() && target->width() > 0 && target->height() > 0, 1000);
        const QPoint center = target->mapToScene(QPointF(target->width() / 2.0, target->height() / 2.0)).toPoint();
        const auto openMenus = [&]() {
            int open = 0;
            const auto objects = window->findChildren<QObject*>();
            for (QObject* object : objects) {
                if ((object->inherits("Zalos::Core::Platform::ZPopupBase") || object->inherits("QQuickPopup"))
                    && object->property("visible").toBool()
                    && QByteArray(object->metaObject()->className()).contains("Menu"))
                    ++open;
            }
            return open;
        };
        const auto rightClicksOpenNothing = [&]() {
            for (int x = 20; x < window->width(); x += 90) {
                for (int y = 20; y < window->height(); y += 60) {
                    QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, QPoint(x, y));
                    if (openMenus() > 0) {
                        qWarning() << "menu opened behind the viewer at" << x << y;
                        return false;
                    }
                }
            }
            QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, center);
            QTest::qWait(50);
            return openMenus() == 0 && !findItems(QStringLiteral("imageViewerRoot")).isEmpty();
        };
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, center);

        QTRY_VERIFY_WITH_TIMEOUT(!findItems(QStringLiteral("imageViewerRoot")).isEmpty(), 2000);
        QVERIFY(rightClicksOpenNothing());
        QQuickItem* viewer = findItems(QStringLiteral("imageViewerRoot")).first();
        QTRY_VERIFY_WITH_TIMEOUT(viewer->isVisible(), 1000);
        QCOMPARE(viewer->property("count").toInt(), 2);
        QCOMPARE(viewer->property("currentUrl").toString(), u2);

        const auto flicks = findItems(QStringLiteral("imageViewerToolsFlick"));
        QCOMPARE(flicks.size(), 1);
        QQuickItem* toolsFlick = flicks.first();
        QTRY_VERIFY_WITH_TIMEOUT(toolsFlick->width() >= 250 && toolsFlick->height() >= 36, 1000);

        const auto strips = findItems(QStringLiteral("imageViewerToolsStrip"));
        QCOMPARE(strips.size(), 1);
        QQuickItem* toolsStrip = strips.first();
        QTRY_VERIFY_WITH_TIMEOUT(toolsStrip->width() >= 250 && toolsStrip->height() >= 36, 1000);
        for (QQuickItem* child : toolsStrip->childItems()) {
            if (child->isVisible()) {
                QVERIFY2(child->width() >= 32 && child->height() >= 36, "Top toolbar button collapsed");
                QVERIFY2(child->height() <= toolsFlick->height() + 0.5, "Top toolbar button clipped");
            }
        }

        viewer->setProperty("zoom", 1.0);
        auto wheel = [viewer](double delta) { QVERIFY(QMetaObject::invokeMethod(viewer, "wheelZoom", Q_ARG(double, delta))); };
        wheel(40.0);
        wheel(40.0);
        QCOMPARE(viewer->property("zoom").toDouble(), 1.0);
        wheel(40.0);
        QVERIFY(qAbs(viewer->property("zoom").toDouble() - 1.25) < 1e-9);
        wheel(0.0);
        QVERIFY(qAbs(viewer->property("zoom").toDouble() - 1.25) < 1e-9);
        wheel(-120.0);
        QVERIFY(qAbs(viewer->property("zoom").toDouble() - 1.0) < 1e-9);
        viewer->setProperty("zoom", 1.0);

        const QPoint middle(window->width() / 2, window->height() / 2);
        const auto roll = [window](const QPoint& at, int angle, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
            QTest::wheelEvent(window, at, QPoint(0, angle), QPoint(), modifiers);
        };
        const auto shownUrl = [viewer] { return viewer->property("currentUrl").toString(); };
        roll(middle, -120);
        QCOMPARE(shownUrl(), u2);
        roll(middle, 120);
        QCOMPARE(shownUrl(), u1);
        roll(middle, 120);
        QCOMPARE(shownUrl(), u1);
        roll(QPoint(window->width() / 2, window->height() - 40), -120);
        QCOMPARE(shownUrl(), u2);
        QCOMPARE(viewer->property("zoom").toDouble(), 1.0);
        roll(middle, 120, Qt::ControlModifier);
        QCOMPARE(shownUrl(), u2);
        QVERIFY(qAbs(viewer->property("zoom").toDouble() - 1.25) < 1e-9);
        viewer->setProperty("zoom", 1.0);

        viewer->setProperty("annotating", true);
        roll(middle, 120);
        QCOMPARE(shownUrl(), u2);
        QVERIFY(qAbs(viewer->property("zoom").toDouble() - 1.25) < 1e-9);
        viewer->setProperty("zoom", 1.0);
        const auto annRows = findItems(QStringLiteral("imageViewerAnnotateRow"));
        QCOMPARE(annRows.size(), 1);
        QQuickItem* annRow = annRows.first();
        QTRY_VERIFY_WITH_TIMEOUT(annRow->isVisible() && annRow->width() > 200 && annRow->height() >= 32, 1000);
        int visibleButtons = 0;
        for (QQuickItem* child : annRow->childItems()) {
            if (child->isVisible() && child->width() > 1) {
                ++visibleButtons;
                QVERIFY2(child->width() >= 22 && child->height() >= 22, "Annotate toolbar item collapsed");
            }
        }
        QVERIFY(visibleButtons >= 11);
        window->grabWindow().save(QStringLiteral("test_image_viewer_annotating.png"));

        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY_WITH_TIMEOUT(findItems(QStringLiteral("imageViewerRoot")).isEmpty(), 1000);

        MessageItem video;
        video.id = QStringLiteral("m-video-without-thumb");
        video.senderId = conv.id;
        video.setMessageType(MessageType::Video);
        video.setHref(QUrl::fromLocalFile(dir.filePath(QStringLiteral("fixture.mp4"))).toString());
        video.ts = 1700003000000LL;
        client.messageModel()->mergeMessages(conv.id, {video});
        QTRY_COMPARE_WITH_TIMEOUT(findItems(QStringLiteral("mediaClickArea")).size(), 3, 3000);
        auto* videoArea = findItems(QStringLiteral("mediaClickArea")).last();
        QTRY_VERIFY_WITH_TIMEOUT(videoArea->isVisible() && videoArea->height() > 0, 1000);
        const QPoint videoCenter = videoArea->mapToScene(QPointF(videoArea->width() / 2, videoArea->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, videoCenter);
        QTRY_VERIFY_WITH_TIMEOUT(!findItems(QStringLiteral("imageViewerRoot")).isEmpty(), 2000);
        auto* videoViewer = findItems(QStringLiteral("imageViewerRoot")).first();
        QCOMPARE(videoViewer->property("currentUrl").toString(), video.href());
        QVERIFY(videoViewer->property("isVideo").toBool());
        QVERIFY(rightClicksOpenNothing());
        roll(middle, 120, Qt::ControlModifier);
        QCOMPARE(videoViewer->property("currentUrl").toString(), video.href());
        QCOMPARE(videoViewer->property("zoom").toDouble(), 1.0);
        roll(middle, 120);
        QCOMPARE(videoViewer->property("currentUrl").toString(), u2);
        QVERIFY(!videoViewer->property("isVideo").toBool());
        roll(middle, -120);
        QCOMPARE(videoViewer->property("currentUrl").toString(), video.href());

        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY_WITH_TIMEOUT(findItems(QStringLiteral("imageViewerRoot")).isEmpty(), 1000);
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, videoCenter);
        QTRY_VERIFY_WITH_TIMEOUT(openMenus() > 0, 1500);
    }

    void testFailedImagesReloadWhenTheNetworkReturns() {
        class FlakyProvider : public QQuickImageProvider {
        public:
            explicit FlakyProvider(const bool* online) : QQuickImageProvider(QQuickImageProvider::Image), m_online(online) {}
            QImage requestImage(const QString&, QSize* size, const QSize&) override {
                if (!*m_online) return {};
                QImage image(40, 40, QImage::Format_RGBA8888);
                image.fill(Qt::red);
                if (size) *size = image.size();
                return image;
            }

        private:
            const bool* m_online;
        };
        using Zalos::Core::Platform::AvatarImageProvider;
        bool online = false;
        ThemeManager themeMgr;
        ZaloClient client;
        QQmlEngine engine;
        prepareEngine(engine);
        engine.addImageProvider(QStringLiteral("avatar"), new FlakyProvider(&online));
        engine.addImageProvider(QStringLiteral("media"), new FlakyProvider(&online));
        const QString lost = QStringLiteral("https://example.invalid/lost.jpg");
        const QString gone = QStringLiteral("https://example.invalid/gone.jpg");
        ImageFailures::markTransient(lost, true);
        ImageFailures::markTransient(gone, false);
        QQmlComponent comp(&engine);
        comp.setData("import QtQuick\nimport Zalos\n"
                     "Item {\n"
                     "    width: 400; height: 200\n"
                     "    ZAvatar { objectName: 'lostAvatar'; name: 'Fixture'; avatarUrl: 'https://example.invalid/lost.jpg' }\n"
                     "    ZAvatar { objectName: 'goneAvatar'; name: 'Fixture'; avatarUrl: 'https://example.invalid/gone.jpg' }\n"
                     "    ZAvatar { objectName: 'groupAvatar'; isGroup: true; memberCount: 2\n"
                     "        memberAvatars: [{ name: 'A', avatar: 'https://example.invalid/lost.jpg' },\n"
                     "                        { name: 'B', avatar: 'https://example.invalid/lost.jpg' }] }\n"
                     "    ZRoundedImage { objectName: 'lostPhoto'; width: 80; height: 80; source: 'https://example.invalid/lost.jpg' }\n"
                     "}\n",
                     QUrl(QStringLiteral("qrc:/Zalos/TestImageRetry.qml")));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
        std::unique_ptr<QObject> root(comp.create());
        QVERIFY(root != nullptr);
        auto* avatar = root->findChild<AvatarItem*>(QStringLiteral("lostAvatar"));
        auto* permanent = root->findChild<AvatarItem*>(QStringLiteral("goneAvatar"));
        auto* group = root->findChild<AvatarItem*>(QStringLiteral("groupAvatar"));
        auto* photo = root->findChild<QQuickItem*>(QStringLiteral("lostPhoto"));
        QVERIFY(avatar && permanent && group && photo);
        QTRY_VERIFY(avatar->isRetrying());
        QTRY_VERIFY(group->isRetrying());
        QTRY_COMPARE(photo->property("failedTransient").toBool(), true);
        QTRY_VERIFY(permanent->showsFallback());
        QVERIFY(!permanent->isRetrying());

        online = true;
        client.retryFailedImages();
        QTRY_VERIFY_WITH_TIMEOUT(avatar->hasImage(), 1000);
        QTRY_COMPARE_WITH_TIMEOUT(photo->property("ready").toBool(), true, 1000);
        QTRY_COMPARE_WITH_TIMEOUT(group->readyMembers(), 2, 1000);
        QVERIFY(!avatar->isRetrying());
        QVERIFY(!permanent->hasImage());
        QTRY_VERIFY(!avatar->placeholderShown());
        QVERIFY(permanent->placeholderShown());
        QVERIFY(group->isComposite() && !group->placeholderShown());
        avatar->setProperty("avatarUrl", QString());
        QTRY_VERIFY(avatar->placeholderShown());
        avatar->setProperty("avatarUrl", lost);
        QTRY_VERIFY(avatar->hasImage() && !avatar->placeholderShown());
        photo->setProperty("source", QUrl(gone));
        QTRY_COMPARE(photo->property("ready").toBool(), true);
        AvatarImageProvider::clearMemCache();
    }

    void testUnreachableHostIsATemporaryImageFailure() {
        using Zalos::Core::Platform::AvatarImageProvider;
        AvatarImageProvider provider(false);
        const auto load = [&provider](const QString& url) {
            std::unique_ptr<QQuickImageResponse> response(
                provider.requestImageResponse(QString::fromLatin1(QUrl::toPercentEncoding(url)), QSize(40, 40)));
            QSignalSpy finished(response.get(), &QQuickImageResponse::finished);
            return finished.wait(25000);
        };
        const QString unresolved = QStringLiteral("https://zalos-fixture.invalid/a.jpg");
        const QString blocked = QStringLiteral("https://127.0.0.1/a.jpg");
        QVERIFY(load(unresolved));
        QVERIFY(ImageFailures::isTransient(unresolved));
        QVERIFY(load(blocked));
        QVERIFY(!ImageFailures::isTransient(blocked));
        AvatarImageProvider::clearMemCache();
    }

    void testRoundedImageReloadKeepsMaskChildrenStable() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString imgPath = dir.filePath(QStringLiteral("sample.png"));
        QImage sample(64, 64, QImage::Format_RGBA8888);
        sample.fill(QColor(0xE0, 0x30, 0x30));
        QVERIFY(sample.save(imgPath, "PNG"));

        ThemeManager themeMgr;
        QQmlEngine engine;
        prepareEngine(engine);

        {
            QImage rectSrc(200, 100, QImage::Format_RGBA8888);
            rectSrc.fill(QColor(0xE0, 0x30, 0x30));

            const QImage allRounded = Zalos::Core::Platform::AvatarImageProvider::makeRounded(
                rectSrc, QSize(120, 120), 16, false, true, QSize(120, 120));
            QCOMPARE(allRounded.size(), QSize(120, 120));
            QCOMPARE(qAlpha(allRounded.pixel(0, 0)), 0);
            QCOMPARE(qAlpha(allRounded.pixel(0, 119)), 0);
            QVERIFY(qAlpha(allRounded.pixel(60, 60)) > 240);

            const QImage topRounded = Zalos::Core::Platform::AvatarImageProvider::makeRounded(
                rectSrc, QSize(120, 120), 16, true, true, QSize(120, 120));
            QCOMPARE(topRounded.size(), QSize(120, 120));
            QCOMPARE(qAlpha(topRounded.pixel(0, 0)), 0);
            QVERIFY(qAlpha(topRounded.pixel(0, 119)) > 240);
            QVERIFY(qAlpha(topRounded.pixel(119, 119)) > 240);

            const QImage fitRounded = Zalos::Core::Platform::AvatarImageProvider::makeRounded(
                rectSrc, QSize(120, 120), 12, true, false, QSize(120, 60));
            QCOMPARE(fitRounded.size(), QSize(120, 60));
            QCOMPARE(qAlpha(fitRounded.pixel(0, 0)), 0);
            QVERIFY(qAlpha(fitRounded.pixel(0, 59)) > 240);

            QImage split(200, 100, QImage::Format_RGBA8888);
            split.fill(Qt::black);
            for (int y = 0; y < 100; ++y)
                for (int x = 100; x < 200; ++x) split.setPixelColor(x, y, Qt::white);
            const QImage sharp = Zalos::Core::Platform::AvatarImageProvider::makeRounded(
                split, QSize(200, 100), 16, false, true, QSize(200, 100));
            const QImage blurred = Zalos::Core::Platform::AvatarImageProvider::makeRounded(
                split, QSize(200, 100), 16, false, true, QSize(200, 100), 6);
            QCOMPARE(blurred.size(), QSize(200, 100));
            QVERIFY(qRed(sharp.pixel(98, 50)) < 10);
            QVERIFY(qRed(blurred.pixel(98, 50)) > 60);
            QVERIFY(qRed(blurred.pixel(98, 50)) < 128);
            QVERIFY(qRed(blurred.pixel(20, 50)) < 10);
            QVERIFY(qRed(blurred.pixel(180, 50)) > 245);
            QCOMPARE(qAlpha(blurred.pixel(0, 0)), 0);
            QCOMPARE(qAlpha(blurred.pixel(199, 99)), 0);
            QVERIFY(qAlpha(blurred.pixel(100, 50)) > 250);

            QImage white(200, 100, QImage::Format_RGBA8888);
            white.fill(Qt::white);
            const QRgb darkSurface = qRgba(30, 30, 30, 173);
            const QImage fixedTint = Zalos::Core::Platform::AvatarImageProvider::makeRounded(
                white, QSize(200, 100), 16, true, true, QSize(200, 100), 0, darkSurface, 0);
            QVERIFY(qAbs(qRed(fixedTint.pixel(100, 50)) - 102) <= 3);
            QCOMPARE(qAlpha(fixedTint.pixel(0, 0)), 0);
            QVERIFY(qAlpha(fixedTint.pixel(0, 99)) > 250);
            const QImage adaptiveBright = Zalos::Core::Platform::AvatarImageProvider::makeRounded(
                white, QSize(200, 100), 16, true, true, QSize(200, 100), 0, qRgba(30, 30, 30, 255), 45);
            QVERIFY(qRed(adaptiveBright.pixel(100, 50)) <= 120);
            QVERIFY(qRed(adaptiveBright.pixel(100, 50)) >= 110);
            QImage dim(200, 100, QImage::Format_RGBA8888);
            dim.fill(QColor(70, 70, 70));
            const QImage adaptiveDim = Zalos::Core::Platform::AvatarImageProvider::makeRounded(
                dim, QSize(200, 100), 16, true, true, QSize(200, 100), 0, darkSurface, 45);
            QVERIFY(qAbs(qRed(adaptiveDim.pixel(100, 50)) - 70) <= 2);
            QVERIFY(qAbs(Zalos::Core::Platform::AvatarImageProvider::readableTintAlpha(dim, qRgb(245, 245, 245), 4.5) - 0.343) < 0.02);
            QVERIFY(Zalos::Core::Platform::AvatarImageProvider::readableTintAlpha(white, qRgb(30, 30, 30), 3.0)
                    < Zalos::Core::Platform::AvatarImageProvider::readableTintAlpha(white, qRgb(30, 30, 30), 4.5));

            Zalos::Core::Platform::TextUtils textUtils;
            QVERIFY(textUtils.roundedMediaSourceUrl(QStringLiteral("https://example.invalid/c.jpg"), 16, true, true, 288, 136, 2,
                                                    QColor(30, 30, 30, 173), 45)
                        .startsWith(QStringLiteral("image://media/rr:16:1:1:288x136:2:ad1e1e1e:45/")));
            const QString blurUrl = textUtils.roundedMediaSourceUrl(QStringLiteral("https://example.invalid/c.jpg"),
                                                                    16, false, true, 288, 136, 5);
            QVERIFY2(blurUrl.startsWith(QStringLiteral("image://media/rr:16:0:1:288x136:5/")), qPrintable(blurUrl));
            QVERIFY(textUtils.roundedMediaSourceUrl(QStringLiteral("https://example.invalid/c.jpg"), 16, false, true, 288, 136)
                        .startsWith(QStringLiteral("image://media/rr:16:0:1:288x136/")));
        }

        QQmlComponent comp(&engine);
        comp.setData(
            "import QtQuick\n"
            "import QtQuick.Window\n"
            "import Zalos\n"
            "Window {\n"
            "  width: 200; height: 200\n"
            "  ZRoundedImage {\n"
            "    id: rounded\n"
            "    objectName: \"roundedTarget\"\n"
            "    anchors.centerIn: parent\n"
            "    width: 120; height: 120\n"
            "    radius: 16\n"
            "    cache: false\n"
            "  }\n"
            "}\n",
            QUrl(QStringLiteral("qrc:/test_rounded_image.qml")));
        std::unique_ptr<QObject> rootObj(comp.create());
        QVERIFY2(rootObj, qPrintable(comp.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(rootObj.get());
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto* rounded = window->findChild<QQuickItem*>(QStringLiteral("roundedTarget"));
        QVERIFY(rounded != nullptr);
        rounded->setProperty("sourceSize", QSize(120, 120));
        rounded->setProperty("source", QUrl::fromLocalFile(imgPath));

        QTRY_COMPARE_WITH_TIMEOUT(rounded->property("status").toInt(), 1, 2000);
        QTRY_VERIFY_WITH_TIMEOUT(([&]() {
            const QImage frame = window->grabWindow();
            if (frame.isNull()) return false;
            const QPoint center = rounded->mapToScene(QPointF(60, 60)).toPoint();
            const QPoint corner = rounded->mapToScene(QPointF(1, 1)).toPoint();
            const QColor cCenter = frame.pixelColor(center);
            const QColor cCorner = frame.pixelColor(corner);
            return cCenter.red() > 180 && cCenter.green() < 80 && cCorner != cCenter;
        }()), 2000);

        const QList<QQuickItem*> initialChildren = rounded->childItems();
        QList<QPointer<QQuickItem>> watchedChildren;
        for (QQuickItem* child : initialChildren) {
            watchedChildren.append(child);
            QObject* layerObj = child->property("layer").value<QObject*>();
            if (layerObj) {
                QCOMPARE(layerObj->property("enabled").toBool(), false);
            }
        }

        rounded->setProperty("sourceSize", QSize(180, 180));
        QEvent dprEvent(QEvent::DevicePixelRatioChange);
        QCoreApplication::sendEvent(window, &dprEvent);

        QCOMPARE(rounded->childItems(), initialChildren);
        for (const QPointer<QQuickItem>& ptr : watchedChildren) {
            QVERIFY2(!ptr.isNull(), "A ZRoundedImage child item was destroyed during async reload / DPR update");
        }

        QTRY_COMPARE_WITH_TIMEOUT(rounded->property("status").toInt(), 1, 2000);
        QCOMPARE(rounded->childItems(), initialChildren);

        window->resize(400, 300);
        rounded->setSize(QSizeF(280, 132));
        QCOMPARE(rounded->property("roundedBoxW").toInt(), 288);
        QCOMPARE(rounded->property("roundedBoxH").toInt(), 136);
        QTRY_VERIFY_WITH_TIMEOUT(([&]() {
            if (rounded->property("status").toInt() != 1) return false;
            const QImage frame = window->grabWindow();
            if (frame.isNull()) return false;
            const auto isFill = [&](qreal x, qreal y) {
                const QColor c = frame.pixelColor(rounded->mapToScene(QPointF(x, y)).toPoint());
                return c.red() > 180 && c.green() < 80;
            };
            return isFill(140, 66) && !isFill(8, 1) && !isFill(271, 1) && !isFill(8, 130) && !isFill(271, 130);
        }()), 3000);

        rounded->setProperty("source", QUrl());
        QCOMPARE(rounded->childItems(), initialChildren);
        for (const QPointer<QQuickItem>& ptr : watchedChildren) {
            QVERIFY(!ptr.isNull());
        }
    }

    void testSystemTraySniAndDbusMenu() {
        using Zalos::Core::Platform::DbusMenuItemProps;
        using Zalos::Core::Platform::DbusMenuLayoutItem;
        using Zalos::Core::Platform::SniPixmap;
        using Zalos::Core::Platform::SniToolTip;
        SystemTrayController::registerDbusTypes();

        QCOMPARE(QByteArray(QDBusMetaType::typeToSignature(QMetaType::fromType<SniPixmap>())),
                 QByteArray("(iiay)"));
        QCOMPARE(QByteArray(QDBusMetaType::typeToSignature(QMetaType::fromType<DbusMenuLayoutItem>())),
                 QByteArray("(ia{sv}av)"));
        QCOMPARE(QByteArray(QDBusMetaType::typeToSignature(QMetaType::fromType<DbusMenuItemProps>())),
                 QByteArray("(ia{sv})"));

        QImage pxTest(2, 1, QImage::Format_ARGB32);
        pxTest.setPixelColor(0, 0, QColor(0x11, 0x22, 0x33, 0x80));
        pxTest.setPixelColor(1, 0, QColor(0xAA, 0xBB, 0xCC, 0xFF));
        const QByteArray expectedBytes("\x80\x11\x22\x33\xFF\xAA\xBB\xCC", 8);
        QCOMPARE(SystemTrayController::toSniArgb32(pxTest), expectedBytes);

        SystemTrayController tray;
        const QImage initialBadge = tray.badgeImage();
        QCOMPARE(initialBadge.size(), QSize(64, 64));
        QCOMPARE(initialBadge.format(), QImage::Format_ARGB32);
        QCOMPARE(tray.sniPixmaps().size(), 1);
        QCOMPARE(tray.sniPixmaps().at(0).data.size(), 64 * 64 * 4);

        tray.setUnreadCount(5, false);
        QVERIFY(tray.badgeImage() != initialBadge);
        QVERIFY(tray.sniToolTip().title.contains(QStringLiteral("5")));

        const QImage fiveBadge = tray.badgeImage();
        tray.setUnreadCount(120, true);
        QVERIFY(tray.badgeImage() != fiveBadge);
        QVERIFY(tray.sniToolTip().subTitle.contains(QStringLiteral("@")));

        tray.setUnreadCount(5, false, true);
        const QColor mutedFill = tray.badgeImage().pixelColor(30, 44);
        QVERIFY(mutedFill.red() < 150 && mutedFill.green() < 150 && qAbs(mutedFill.red() - mutedFill.green()) < 30);
        tray.setUnreadCount(5, false, false);
        const QColor unmutedFill = tray.badgeImage().pixelColor(30, 44);
        QVERIFY(unmutedFill.red() > 200 && unmutedFill.green() < 100);
        tray.setUnreadCount(5, true, true);
        const QColor mentionFill = tray.badgeImage().pixelColor(30, 44);
        QVERIFY(mentionFill.red() > 200 && mentionFill.green() < 100);

        QVERIFY(tray.sniIconName().isEmpty());
        QVERIFY(tray.sniOverlayPixmaps().isEmpty());
        tray.setIconAppearance(true, false);
        QCOMPARE(tray.sniIconName(), QStringLiteral("zalos-symbolic"));
        const QString themeDir = tray.sniIconThemePath();
        QVERIFY(QFileInfo::exists(themeDir + QStringLiteral("/zalos-symbolic.svg")));
        QVERIFY(QFileInfo::exists(themeDir + QStringLiteral("/zalos-tray/index.theme")));
        QVERIFY(QFileInfo::exists(themeDir + QStringLiteral("/zalos-tray/scalable/apps/zalos-symbolic.svg")));
        QVERIFY(QFileInfo::exists(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                                  + QStringLiteral("/icons/hicolor/scalable/apps/zalos-symbolic.svg")));
        QCOMPARE(tray.sniOverlayPixmaps().size(), 1);
        QCOMPARE(tray.overlayImage().pixelColor(0, 0).alpha(), 0);
        QVERIFY(tray.overlayImage().pixelColor(30, 44).red() > 200);
        const QColor monoBase = tray.badgeImage().pixelColor(30, 44);
        QVERIFY2(!(monoBase.red() > 200 && monoBase.green() < 100), "the badge belongs to the overlay, not the symbolic base");
        tray.setUnreadCount(0, false, false);
        QVERIFY(tray.sniOverlayPixmaps().isEmpty());
        QCOMPARE(tray.sniPixmaps().size(), 1);
        tray.setIconAppearance(false, false);
        QVERIFY(tray.sniIconName().isEmpty());
        QVERIFY(tray.sniIconThemePath().isEmpty());
        tray.setUnreadCount(5, true, true);
        QVERIFY(tray.sniOverlayPixmaps().isEmpty());

        tray.setLanguage(QStringLiteral("vi"));
        const uint revStart = tray.menuRevision();
        tray.setLanguage(QStringLiteral("en"));
        QVERIFY(tray.menuRevision() > revStart);

        tray.setWindowVisible(false);
        auto findByLabel = [&tray](const QString& needle) -> QVariantMap {
            for (const QVariant& v : tray.menuSnapshot()) {
                const QVariantMap m = v.toMap();
                if (m.value(QStringLiteral("label")).toString().contains(needle)) return m;
            }
            return {};
        };
        QCOMPARE(findByLabel(QStringLiteral("Open Zalos")).value(QStringLiteral("visible")).toBool(), true);
        tray.setWindowVisible(true);
        QCOMPARE(findByLabel(QStringLiteral("Hide Zalos")).value(QStringLiteral("visible")).toBool(), true);

        tray.setAntiPeeking(true);
        QCOMPARE(findByLabel(QStringLiteral("Anti-peeking")).value(QStringLiteral("toggle-state")).toInt(), 1);
        tray.setAntiPeeking(false);
        QCOMPARE(findByLabel(QStringLiteral("Anti-peeking")).value(QStringLiteral("toggle-state")).toInt(), 0);

        QCOMPARE(findByLabel(QStringLiteral("Notifications")).value(QStringLiteral("toggle-state")).toInt(), 1);
        tray.setNotificationsEnabled(false);
        QCOMPARE(findByLabel(QStringLiteral("Notifications")).value(QStringLiteral("toggle-state")).toInt(), 0);
        tray.setNotificationsEnabled(true);
        QCOMPARE(findByLabel(QStringLiteral("Notifications")).value(QStringLiteral("toggle-state")).toInt(), 1);

        QSignalSpy markAllSpy(&tray, &SystemTrayController::markAllReadRequested);
        tray.setUnreadCount(0, false);
        const QVariantMap initialMarkAll = findByLabel(QStringLiteral("Mark as read"));
        QCOMPARE(initialMarkAll.value(QStringLiteral("visible")).toBool(), false);
        QCOMPARE(initialMarkAll.value(QStringLiteral("enabled")).toBool(), false);
        QVERIFY(!tray.triggerMenuItem(initialMarkAll.value(QStringLiteral("id")).toInt()));

        tray.setUnreadCount(3, false);
        const QVariantMap unreadMarkAll = findByLabel(QStringLiteral("Mark as read"));
        QCOMPARE(unreadMarkAll.value(QStringLiteral("visible")).toBool(), true);
        QCOMPARE(unreadMarkAll.value(QStringLiteral("enabled")).toBool(), true);
        QVERIFY(tray.triggerMenuItem(unreadMarkAll.value(QStringLiteral("id")).toInt()));
        QCOMPARE(markAllSpy.count(), 1);

        tray.setLocked(true);
        QCOMPARE(findByLabel(QStringLiteral("Mark as read")).value(QStringLiteral("visible")).toBool(), false);
        QVERIFY(!tray.triggerMenuItem(unreadMarkAll.value(QStringLiteral("id")).toInt()));
        tray.setLocked(false);
        QCOMPARE(findByLabel(QStringLiteral("Mark as read")).value(QStringLiteral("visible")).toBool(), true);
        tray.setUnreadCount(0, false);
        QCOMPARE(findByLabel(QStringLiteral("Mark as read")).value(QStringLiteral("visible")).toBool(), false);

        tray.setCallState(QStringLiteral("incoming"), QStringLiteral("Peer A"), true, false, false, false, false);
        QVERIFY(findByLabel(QStringLiteral("Incoming call: Peer A")).value(QStringLiteral("visible")).toBool());
        QVERIFY(findByLabel(QStringLiteral("Answer with video")).value(QStringLiteral("visible")).toBool());
        QVERIFY(findByLabel(QStringLiteral("Answer without camera")).value(QStringLiteral("visible")).toBool());
        QVERIFY(findByLabel(QStringLiteral("Decline call")).value(QStringLiteral("visible")).toBool());
        QVERIFY(!findByLabel(QStringLiteral("Mute microphone")).value(QStringLiteral("visible")).toBool());

        QSignalSpy acceptSpy(&tray, &SystemTrayController::acceptCallRequested);
        QSignalSpy rejectSpy(&tray, &SystemTrayController::rejectCallRequested);
        QVERIFY(tray.triggerMenuItem(findByLabel(QStringLiteral("Answer with video")).value(QStringLiteral("id")).toInt()));
        QVERIFY(tray.triggerMenuItem(findByLabel(QStringLiteral("Answer without camera")).value(QStringLiteral("id")).toInt()));
        QVERIFY(tray.triggerMenuItem(findByLabel(QStringLiteral("Decline call")).value(QStringLiteral("id")).toInt()));
        QCOMPARE(acceptSpy.count(), 2);
        QCOMPARE(acceptSpy.at(0).at(0).toBool(), false);
        QCOMPARE(acceptSpy.at(1).at(0).toBool(), true);
        QCOMPARE(rejectSpy.count(), 1);

        tray.setCallState(QStringLiteral("connected"), QStringLiteral("Peer A"), true, true, false, true, true);
        QVERIFY(!findByLabel(QStringLiteral("Answer with video")).value(QStringLiteral("visible")).toBool());
        QCOMPARE(findByLabel(QStringLiteral("Mute microphone")).value(QStringLiteral("toggle-state")).toInt(), 1);
        QCOMPARE(findByLabel(QStringLiteral("Mute speaker")).value(QStringLiteral("toggle-state")).toInt(), 0);
        QCOMPARE(findByLabel(QStringLiteral("Camera on")).value(QStringLiteral("toggle-state")).toInt(), 1);
        QCOMPARE(findByLabel(QStringLiteral("Share screen")).value(QStringLiteral("toggle-state")).toInt(), 1);
        QVERIFY(findByLabel(QStringLiteral("End call")).value(QStringLiteral("visible")).toBool());

        QVERIFY(findByLabel(QStringLiteral("Toggle light / dark mode")).isEmpty());

        QSignalSpy toggleWinSpy(&tray, &SystemTrayController::toggleWindowRequested);
        QSignalSpy quitSpy(&tray, &SystemTrayController::quitRequested);
        QSignalSpy settingsSpy(&tray, &SystemTrayController::openSettingsRequested);
        QSignalSpy notiSpy(&tray, &SystemTrayController::notificationsToggled);
        QSignalSpy showCallSpy(&tray, &SystemTrayController::showCallWindowRequested);
        QSignalSpy muteSpy(&tray, &SystemTrayController::toggleCallMuteRequested);
        QSignalSpy speakerSpy(&tray, &SystemTrayController::toggleCallSpeakerRequested);
        QSignalSpy camSpy(&tray, &SystemTrayController::toggleCallCameraRequested);
        QSignalSpy screenSpy(&tray, &SystemTrayController::toggleCallScreenShareRequested);
        QSignalSpy hangupSpy(&tray, &SystemTrayController::hangupCallRequested);
        QSignalSpy peekSpy(&tray, &SystemTrayController::antiPeekingToggled);

        tray.activateFromHost();
        QVERIFY(tray.triggerMenuItem(findByLabel(QStringLiteral("Hide Zalos")).value(QStringLiteral("id")).toInt()));
        QVERIFY(tray.triggerMenuItem(findByLabel(QStringLiteral("Settings")).value(QStringLiteral("id")).toInt()));
        QVERIFY(tray.triggerMenuItem(findByLabel(QStringLiteral("Notifications")).value(QStringLiteral("id")).toInt()));
        QVERIFY(tray.triggerMenuItem(findByLabel(QStringLiteral("Anti-peeking")).value(QStringLiteral("id")).toInt()));
        QVERIFY(tray.triggerMenuItem(findByLabel(QStringLiteral("Quit")).value(QStringLiteral("id")).toInt()));
        QVERIFY(tray.triggerMenuItem(findByLabel(QStringLiteral("In call: Peer A")).value(QStringLiteral("id")).toInt()));
        QVERIFY(tray.triggerMenuItem(findByLabel(QStringLiteral("Mute microphone")).value(QStringLiteral("id")).toInt()));
        QVERIFY(tray.triggerMenuItem(findByLabel(QStringLiteral("Mute speaker")).value(QStringLiteral("id")).toInt()));
        QVERIFY(tray.triggerMenuItem(findByLabel(QStringLiteral("Camera on")).value(QStringLiteral("id")).toInt()));
        QVERIFY(tray.triggerMenuItem(findByLabel(QStringLiteral("Share screen")).value(QStringLiteral("id")).toInt()));
        QVERIFY(tray.triggerMenuItem(findByLabel(QStringLiteral("End call")).value(QStringLiteral("id")).toInt()));
        QVERIFY(!tray.triggerMenuItem(99999));

        QCOMPARE(toggleWinSpy.count(), 2);
        QCOMPARE(settingsSpy.count(), 1);
        QCOMPARE(notiSpy.count(), 1);
        QCOMPARE(peekSpy.count(), 1);
        QCOMPARE(quitSpy.count(), 1);
        QCOMPARE(showCallSpy.count(), 1);
        QCOMPARE(muteSpy.count(), 1);
        QCOMPARE(speakerSpy.count(), 1);
        QCOMPARE(camSpy.count(), 1);
        QCOMPARE(screenSpy.count(), 1);
        QCOMPARE(hangupSpy.count(), 1);

        const DbusMenuLayoutItem layout = tray.menuLayout(0, -1, {});
        QCOMPARE(layout.properties.value(QStringLiteral("children-display")).toString(), QStringLiteral("submenu"));
        QCOMPARE(layout.children.size(), tray.menuSnapshot().size());
        QCOMPARE(tray.menuProperty(0, QStringLiteral("children-display")).toString(), QStringLiteral("submenu"));
        QCOMPARE(tray.menuGroupProperties({0, 1}, {}).size(), 2);
        tray.shutdown();
        QVERIFY(!tray.isVisible());
        tray.shutdown();
        QVERIFY(!tray.isVisible());
    }

    void testThemeContrastAndLayerSeparation() {
        QVERIFY(ThemeManager::contrastRatio(QColor(QStringLiteral("#FFFFFF")), QColor(QStringLiteral("#000000"))) > 20.9);
        QVERIFY(ThemeManager::oklabLightness(QColor(QStringLiteral("#000000"))) < 0.01);
        QVERIFY(ThemeManager::oklabLightness(QColor(QStringLiteral("#FFFFFF"))) > 0.99);

        const QColor baseNearBlack(QStringLiteral("#0F0F12"));
        const QColor lifted = ThemeManager::liftLightness(baseNearBlack, 0.08);
        QVERIFY(ThemeManager::oklabLightness(lifted) > ThemeManager::oklabLightness(baseNearBlack) + 0.05);

        const QColor darkBg(QStringLiteral("#22262B"));
        const QColor adjustedDark = ThemeManager::ensureContrast(QColor(QStringLiteral("#555555")), darkBg, 4.5, true);
        QVERIFY(ThemeManager::contrastRatio(adjustedDark, darkBg) >= 4.5);

        const QColor lightBg(QStringLiteral("#FFFFFF"));
        const QColor adjustedLight = ThemeManager::ensureContrast(QColor(QStringLiteral("#999999")), lightBg, 4.5, false);
        QVERIFY(ThemeManager::contrastRatio(adjustedLight, lightBg) >= 4.5);

        QSettings variantSettings;
        const QVariant savedLight = variantSettings.value("appearance/lightVariant");
        const QVariant savedDark = variantSettings.value("appearance/darkVariant");
        auto restoreVariants = qScopeGuard([&variantSettings, savedLight, savedDark]() {
            if (savedLight.isValid()) variantSettings.setValue("appearance/lightVariant", savedLight);
            else variantSettings.remove("appearance/lightVariant");
            if (savedDark.isValid()) variantSettings.setValue("appearance/darkVariant", savedDark);
            else variantSettings.remove("appearance/darkVariant");
        });
        variantSettings.remove("appearance/lightVariant");
        variantSettings.remove("appearance/darkVariant");
        ThemeManager tm;
        const auto popupBorderReadable = [&tm]() {
            const bool highContrast = (tm.themeMode() == ThemeManager::ZaloLight && tm.lightVariant() == ThemeManager::LightHighContrast)
                                      || (tm.themeMode() == ThemeManager::ZaloDark && tm.darkVariant() == ThemeManager::DarkHighContrast);
            const double target = highContrast ? ThemeManager::kPopupBorderContrastHigh : ThemeManager::kPopupBorderContrast;
            const QColor border = tm.popupBorderColor();
            const QColor fill = tm.surfaceColor();
            const auto opaque = [&fill](const QColor& c) {
                const double a = c.alphaF();
                return QColor::fromRgbF(c.redF() * a + fill.redF() * (1.0 - a), c.greenF() * a + fill.greenF() * (1.0 - a),
                                        c.blueF() * a + fill.blueF() * (1.0 - a));
            };
            if (border.alpha() != 255) return false;
            if (highContrast) {
                for (const QColor& bg : {tm.surfaceColor(), tm.chatBackgroundColor()}) {
                    if (ThemeManager::contrastRatio(tm.textColor(), bg) < 14.0
                        || ThemeManager::contrastRatio(tm.secondaryTextColor(), bg) < 8.5
                        || ThemeManager::contrastRatio(tm.placeholderColor(), bg) < 8.0) return false;
                }
            }
            if (!highContrast && ThemeManager::contrastRatio(border, fill) > 2.2) return false;
            const QColor railDivider = tm.railDividerColor();
            const double railTarget = highContrast ? ThemeManager::kRailDividerContrastHigh : ThemeManager::kRailDividerContrast;
            if (railDivider.alpha() != 255
                || ThemeManager::contrastRatio(railDivider, tm.railBackgroundColor()) < railTarget - 0.005) return false;
            for (const QColor& region : {fill, tm.elevatedSurfaceColor(), tm.chatBackgroundColor(), tm.chatChromeColor(),
                                         tm.chatBubbleTheir(), tm.chatBubbleMine(), tm.inputFillColor(), tm.selectedColor()}) {
                if (ThemeManager::contrastRatio(border, opaque(region)) < target - 0.005) return false;
            }
            return true;
        };
        const auto chromeLayersApart = [&tm, &popupBorderReadable]() {
            const auto gap = [](const QColor& a, const QColor& b) {
                return std::abs(ThemeManager::oklabLightness(a) - ThemeManager::oklabLightness(b));
            };
            const QColor chrome = tm.chatChromeColor();
            const QColor pinBar = tm.pinBarColor();
            const double surfaceL = ThemeManager::oklabLightness(tm.surfaceColor());
            const double chatL = ThemeManager::oklabLightness(tm.chatBackgroundColor());
            const double chromeL = ThemeManager::oklabLightness(chrome);
            return chrome.alpha() == 255 && pinBar.alpha() == 255
                && std::min(surfaceL, chatL) < chromeL && chromeL < std::max(surfaceL, chatL)
                && gap(chrome, tm.surfaceColor()) >= 0.015
                && gap(chrome, tm.chatBackgroundColor()) >= 0.015
                && ThemeManager::contrastRatio(tm.textColor(), chrome) >= 4.5
                && ThemeManager::contrastRatio(tm.secondaryTextColor(), chrome) >= 4.5
                && pinBar == (tm.isDarkMode()
                    ? QColor(std::min(255, tm.pinnedColor().red() + 11), std::min(255, tm.pinnedColor().green() + 11),
                             std::min(255, tm.pinnedColor().blue() + 11))
                    : [&tm, &chrome]() {
                          const int offset = tm.lightVariant() == ThemeManager::LightHighContrast ? 11 : 3;
                          return QColor(std::max(0, chrome.red() - offset), std::max(0, chrome.green() - offset), std::max(0, chrome.blue() - offset));
                      }())
                && popupBorderReadable()
                && ThemeManager::contrastRatio(tm.textColor(), pinBar) >= 4.5
                && ThemeManager::contrastRatio(tm.secondaryTextColor(), pinBar) >= 4.5;
        };
        const auto titleBarApart = [&tm]() {
            const auto gap = [](const QColor& a, const QColor& b) {
                return std::abs(ThemeManager::oklabLightness(a) - ThemeManager::oklabLightness(b));
            };
            const QColor bar = tm.titleBarColor();
            return gap(bar, tm.surfaceColor()) >= 0.03 && gap(bar, tm.chatChromeColor()) >= 0.03
                && gap(bar, tm.chatBackgroundColor()) >= 0.03 && gap(bar, tm.railBackgroundColor()) >= 0.03;
        };
        const auto pinnedAndTitleBarReadable = [&tm, &chromeLayersApart, &titleBarApart]() {
            const QColor pinned = tm.pinnedColor();
            const QColor surface = tm.surfaceColor();
            const bool tinted = tm.themeMode() == ThemeManager::ZaloLight && tm.lightVariant() == ThemeManager::LightAtmosphere;
            const bool pinnedApart = pinned != surface
                && (tinted || std::abs((pinned.blue() - pinned.red()) - (surface.blue() - surface.red())) <= 8);
            const auto lightGap = [](const QColor& a, const QColor& b) {
                return ThemeManager::oklabLightness(a) - ThemeManager::oklabLightness(b);
            };
            const bool pinnedStandsOut = tm.isDarkMode()
                || (lightGap(surface, pinned) >= 0.015 && (tm.lightVariant() == ThemeManager::LightHighContrast || lightGap(surface, pinned) <= 0.05));
            const bool pinnedHoverApart = std::abs(lightGap(tm.pinnedHoverColor(), pinned)) >= 0.015;
            return pinned.alpha() == 255 && pinnedApart && pinnedStandsOut && pinnedHoverApart
                && ThemeManager::contrastRatio(tm.textColor(), pinned) >= 4.5
                && ThemeManager::contrastRatio(tm.secondaryTextColor(), pinned) >= 4.5
                && ThemeManager::contrastRatio(tm.textColor(), tm.chatBackgroundColor()) >= 4.5
                && ThemeManager::contrastRatio(tm.secondaryTextColor(), tm.chatBackgroundColor()) >= 4.5
                && ThemeManager::contrastRatio(tm.titleBarInactiveTextColor(), tm.titleBarColor()) >= 4.5
                && ThemeManager::contrastRatio(tm.textColor(), tm.titleBarColor()) >= 7.0
                && titleBarApart()
                && chromeLayersApart();
        };
        const auto coloredTextReadable = [&tm]() {
            bool ok = true;
            const bool highContrast = (tm.themeMode() == ThemeManager::ZaloLight && tm.lightVariant() == ThemeManager::LightHighContrast)
                                      || (tm.themeMode() == ThemeManager::ZaloDark && tm.darkVariant() == ThemeManager::DarkHighContrast);
            for (const QColor& bg : {tm.surfaceColor(), tm.cardBackgroundColor(), tm.selectedColor(), tm.pinnedColor(), tm.chatBackgroundColor(), tm.chatBubbleMine()}) {
                for (const QColor& ink : {tm.uiLinkColor(), tm.dangerTextColor(), tm.successTextColor(), tm.secondaryTextColor(), tm.mutedTextColor()}) {
                    const double ratio = ThemeManager::contrastRatio(ink, bg);
                    if (ratio < 4.5) qWarning("%s on %s %.2f", qPrintable(ink.name()), qPrintable(bg.name()), ratio);
                    ok &= ratio >= 4.5;
                }
            }
            if (highContrast) {
                for (const QColor& bg : {tm.surfaceColor(), tm.chatBackgroundColor()}) {
                    ok &= ThemeManager::contrastRatio(tm.mutedTextColor(), bg) >= 8.0;
                }
            }
            ok &= ThemeManager::contrastRatio(tm.secondaryTextColor(), tm.surfaceColor())
                  > ThemeManager::contrastRatio(tm.mutedTextColor(), tm.surfaceColor());
            const auto over = [](const QColor& fg, const QColor& bg) {
                const double a = fg.alphaF();
                return QColor::fromRgbF(fg.redF() * a + bg.redF() * (1.0 - a),
                                        fg.greenF() * a + bg.greenF() * (1.0 - a),
                                        fg.blueF() * a + bg.blueF() * (1.0 - a));
            };
            const QColor hoverSurface = over(tm.hoverColor(), tm.surfaceColor());
            const QColor hoverCard = over(tm.hoverColor(), tm.cardBackgroundColor());
            const QColor hoverTheir = over(tm.hoverColor(), tm.chatBubbleTheir());
            const QColor hoverMine = over(tm.hoverColor(), tm.chatBubbleMine());
            const double senderFloor = highContrast ? 7.0 : 4.5;
            QSet<size_t> avatarSlots;
            for (int i = 0; i < 64; ++i) {
                const QString key = QStringLiteral("sender-fixture-%1").arg(i);
                const QColor c = tm.senderNameColor(key);
                ok &= c == tm.senderNameColor(key);
                for (const QColor& bg : {tm.surfaceColor(), tm.cardBackgroundColor(), tm.chatBackgroundColor(),
                                         tm.chatBubbleTheir(), tm.chatBubbleMine(), hoverSurface, hoverCard,
                                         hoverTheir, hoverMine, tm.selectedColor()}) {
                    const double ratio = ThemeManager::contrastRatio(c, bg);
                    if (ratio < senderFloor) qWarning("sender %s on %s %.2f < %.2f", qPrintable(c.name()), qPrintable(bg.name()), ratio, senderFloor);
                    ok &= ratio >= senderFloor;
                }
                const QColor avatar = tm.avatarFillColor(key);
                ok &= avatar == tm.avatarFillColor(key);
                ok &= ThemeManager::contrastRatio(avatar, QColor(Qt::white)) >= 4.5;
                avatarSlots.insert(ThemeManager::identityColorSlot(key));
            }
            ok &= avatarSlots.size() == 8;
            return ok;
        };
        const auto textLevelsApart = [&tm](bool highContrast) {
            const QColor bg = tm.surfaceColor();
            const double primary = ThemeManager::contrastRatio(tm.textColor(), bg);
            const double secondary = ThemeManager::contrastRatio(tm.secondaryTextColor(), bg);
            const double icon = ThemeManager::contrastRatio(tm.iconColor(), bg);
            const bool ok = highContrast ? primary > secondary
                                         : primary >= secondary * 2.0 && secondary >= icon * 1.25 && primary <= 15.5;
            if (!ok) qWarning("text levels %.2f %.2f %.2f", primary, secondary, icon);
            return ok;
        };
        for (const int combo : {0, 1, 2, 3, 4, 5, 6, 7}) {
            const int mode = combo >= 4 ? 1 : 0;
            const int variant = mode == 0 ? combo : combo - 4;
            tm.setThemeMode(mode);
            if (mode == 0) tm.setLightVariant(variant);
            else tm.setDarkVariant(variant);
            QVERIFY(ThemeManager::contrastRatio(tm.inactiveSubtleColor(), tm.surfaceColor()) >= 3.0);
            QVERIFY(ThemeManager::contrastRatio(tm.placeholderColor(), tm.surfaceColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.placeholderColor(), tm.inputFillColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(QColor(QStringLiteral("#FFFFFF")), tm.badgeColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.secondaryTextColor(), tm.surfaceColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.textColor(), tm.surfaceColor()) >= 7.0);
            const auto apart = [](const QColor& a, const QColor& b) {
                return std::abs(ThemeManager::oklabLightness(a) - ThemeManager::oklabLightness(b)) >= 0.03;
            };
            QVERIFY(apart(tm.controlFillColor(), tm.cardBackgroundColor()));
            QVERIFY(apart(tm.mediaPlaceholderColor(), tm.chatBackgroundColor()));
            QVERIFY(ThemeManager::contrastRatio(tm.textColor(), tm.mediaPlaceholderColor()) >= 7.0);
            QVERIFY(ThemeManager::contrastRatio(tm.textColor(), tm.controlFillColor()) >= 7.0);
            QVERIFY(ThemeManager::contrastRatio(tm.textColor(), tm.chatBubbleMine()) >= 7.0);
            QVERIFY(ThemeManager::contrastRatio(tm.textColor(), tm.chatBubbleTheir()) >= 7.0);
            QVERIFY(ThemeManager::contrastRatio(QColor(QStringLiteral("#FFFFFF")), tm.accentColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.railForegroundColor(), tm.railBackgroundColor()) >= 4.5);
            QVERIFY(apart(tm.surfaceColor(), tm.chatBackgroundColor()));
            QVERIFY(apart(tm.chatBubbleTheir(), tm.chatBackgroundColor()));
            const auto readable = [&tm, combo](const char* what, const QColor& fg, const QColor& bg, double min) {
                const double ratio = ThemeManager::contrastRatio(fg, bg);
                if (ratio < min) qWarning("combo %d: %s %.2f < %.2f", combo, what, ratio, min);
                return ratio >= min;
            };
            const auto layered = [combo](const char* what, const QColor& a, const QColor& b, double min) {
                const double gap = std::abs(ThemeManager::oklabLightness(a) - ThemeManager::oklabLightness(b));
                if (gap < min) qWarning("combo %d: %s %.3f < %.3f", combo, what, gap, min);
                return gap >= min;
            };
            bool legible = readable("secondary on selected", tm.secondaryTextColor(), tm.selectedColor(), 4.5);
            legible &= readable("icon on selected", tm.iconColor(), tm.selectedColor(), 3.0);
            legible &= readable("secondary on input", tm.secondaryTextColor(), tm.inputFillColor(), 4.5);
            legible &= readable("link on own bubble", tm.linkColor(), tm.chatBubbleMine(), 4.5);
            legible &= readable("secondary on own bubble", tm.secondaryTextColor(), tm.chatBubbleMine(), 4.5);
            legible &= readable("placeholder on popup", tm.placeholderColor(), tm.elevatedSurfaceColor(), 4.5);
            legible &= readable("success on surface", tm.successColor(), tm.surfaceColor(), 3.0);
            legible &= readable("secondary on chat", tm.secondaryTextColor(), tm.chatBackgroundColor(), 4.5);
            legible &= readable("icon on surface", tm.iconColor(), tm.surfaceColor(), 3.0);
            legible &= textLevelsApart(variant == 2);
            legible &= coloredTextReadable();
            legible &= layered("card on surface", tm.cardBackgroundColor(), tm.surfaceColor(), 0.015);
            legible &= layered("own bubble on chat", tm.chatBubbleMine(), tm.chatBackgroundColor(), 0.03);
            QVERIFY2(legible, qPrintable(QString::number(combo)));
            QVERIFY2(chromeLayersApart(), qPrintable(QString::number(combo)));
            QVERIFY2(pinnedAndTitleBarReadable(), qPrintable(QString::number(combo)));
            if (variant == 2) {
                QVERIFY(ThemeManager::contrastRatio(tm.textColor(), tm.surfaceColor()) >= 12.0);
                QVERIFY(ThemeManager::contrastRatio(tm.secondaryTextColor(), tm.surfaceColor()) >= 7.0);
                QVERIFY(ThemeManager::contrastRatio(tm.placeholderColor(), tm.surfaceColor()) >= 7.0);
                QVERIFY(ThemeManager::contrastRatio(tm.inactiveSubtleColor(), tm.surfaceColor()) >= 4.5);
            }
            if (mode == 0 && variant == ThemeManager::LightAtmosphere) {
                const QColor blueSurface = tm.surfaceColor();
                const QColor blueChat = tm.chatBackgroundColor();
                const QStringList presets{QStringLiteral("blue"), QStringLiteral("teal"), QStringLiteral("emerald"),
                                          QStringLiteral("amber"), QStringLiteral("orange"), QStringLiteral("rose"),
                                          QStringLiteral("pink"), QStringLiteral("violet"), QStringLiteral("brown"),
                                          QStringLiteral("gray")};
                for (const QString& preset : presets) {
                    tm.setAccentPreset(preset);
                    const double mineGap = ThemeManager::oklabLightness(tm.chatBubbleMine())
                                           - ThemeManager::oklabLightness(tm.chatBackgroundColor());
                    const double theirGap = ThemeManager::oklabLightness(tm.chatBubbleTheir())
                                            - ThemeManager::oklabLightness(tm.chatBubbleMine());
                    QVERIFY2(mineGap >= 0.07, qPrintable(preset + QStringLiteral(": mine-chat ") + QString::number(mineGap)));
                    QVERIFY2(theirGap >= 0.02, qPrintable(preset + QStringLiteral(": their-mine ") + QString::number(theirGap)));
                    QVERIFY2(ThemeManager::contrastRatio(tm.textColor(), tm.chatBubbleMine()) >= 7.0, qPrintable(preset));
                    QVERIFY2(ThemeManager::contrastRatio(tm.secondaryTextColor(), tm.chatBackgroundColor()) >= 4.5, qPrintable(preset));
                    QCOMPARE(tm.previewColor(0, ThemeManager::LightAtmosphere, QStringLiteral("chat")), tm.chatBackgroundColor());
                    QCOMPARE(tm.previewColor(0, ThemeManager::LightAtmosphere, QStringLiteral("bubbleMine")), tm.chatBubbleMine());
                }
                tm.setAccentPreset(QStringLiteral("rose"));
                QVERIFY(tm.surfaceColor() != blueSurface);
                QVERIFY(tm.chatBackgroundColor() != blueChat);
                QVERIFY(ThemeManager::contrastRatio(tm.textColor(), tm.surfaceColor()) >= 7.0);
                tm.setAccentPreset(QStringLiteral("emerald"));
                QVERIFY(ThemeManager::contrastRatio(tm.textColor(), tm.surfaceColor()) >= 7.0);
                tm.setAccentPreset(QStringLiteral("blue"));
            }
        }
        tm.setLightVariant(ThemeManager::LightStandard);
        tm.setDarkVariant(ThemeManager::DarkStandard);
        tm.setThemeMode(0);
        QCOMPARE(tm.pinnedColor().alpha(), 255);

        tm.setThemeMode(1);
        QCOMPARE(tm.railBackgroundColor(), QColor(QStringLiteral("#111317")));
        QCOMPARE(tm.chatBackgroundColor(), QColor(QStringLiteral("#0E1115")));
        QCOMPARE(tm.surfaceColor(), QColor(QStringLiteral("#1F252C")));
        QCOMPARE(tm.chatBubbleTheir(), QColor(QStringLiteral("#272D36")));
        QCOMPARE(tm.cardBackgroundColor(), QColor(QStringLiteral("#272D36")));

        tm.setThemeMode(2);
        {
            QPalette nearBlack;
            nearBlack.setColor(QPalette::Window, QColor(QStringLiteral("#0F0F12")));
            nearBlack.setColor(QPalette::Base, QColor(QStringLiteral("#0F0F12")));
            nearBlack.setColor(QPalette::WindowText, QColor(QStringLiteral("#E8E8EC")));
            nearBlack.setColor(QPalette::Text, QColor(QStringLiteral("#E8E8EC")));
            nearBlack.setColor(QPalette::Button, QColor(QStringLiteral("#EFEFEF")));
            nearBlack.setColor(QPalette::ButtonText, QColor(QStringLiteral("#000000")));
            nearBlack.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(QStringLiteral("#000000")));
            nearBlack.setColor(QPalette::Highlight, QColor(QStringLiteral("#0068FF")));
            nearBlack.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#FFFFFF")));
            tm.setSystemPaletteForTesting(nearBlack);

            QVERIFY(tm.isDarkMode());
            QVERIFY(ThemeManager::oklabLightness(tm.surfaceColor()) - ThemeManager::oklabLightness(tm.chatBackgroundColor()) >= 0.04);
            QVERIFY(ThemeManager::oklabLightness(tm.chatBubbleTheir()) - ThemeManager::oklabLightness(tm.chatBackgroundColor()) >= 0.06);
            QVERIFY(tm.inputFillColor() != tm.surfaceColor());
            QVERIFY(std::abs(ThemeManager::oklabLightness(tm.surfaceColor()) - ThemeManager::oklabLightness(tm.inputFillColor())) >= 0.045);
            QVERIFY(tm.railBackgroundColor() != tm.surfaceColor());
            QVERIFY(ThemeManager::contrastRatio(tm.inactiveSubtleColor(), tm.surfaceColor()) >= 3.0);
            QVERIFY(ThemeManager::contrastRatio(tm.placeholderColor(), tm.surfaceColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.placeholderColor(), tm.inputFillColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.secondaryTextColor(), tm.surfaceColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.textColor(), tm.surfaceColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.buttonTextColor(), tm.buttonFillColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.disabledButtonTextColor(), tm.disabledButtonFillColor()) >= 3.0);
            QVERIFY(ThemeManager::contrastRatio(tm.secondaryButtonTextColor(), tm.secondaryButtonFillColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.linkColor(), tm.surfaceColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.uiLinkColor(), tm.surfaceColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.selectionTextColor(), tm.accentColor()) >= 4.5);
            QVERIFY(pinnedAndTitleBarReadable());
        }

        for (int mode : {0, 1}) {
            tm.setThemeMode(mode);
            for (int variant : {0, 1, 2}) {
                if (mode == 0) tm.setLightVariant(variant);
                else tm.setDarkVariant(variant);
                QVERIFY(ThemeManager::contrastRatio(tm.buttonTextColor(), tm.buttonFillColor()) >= 4.5);
                QVERIFY(ThemeManager::contrastRatio(tm.disabledButtonTextColor(), tm.disabledButtonFillColor()) >= 3.0);
                QVERIFY(ThemeManager::contrastRatio(tm.secondaryButtonTextColor(), tm.secondaryButtonFillColor()) >= 4.5);
                QVERIFY(ThemeManager::contrastRatio(tm.linkColor(), tm.surfaceColor()) >= 4.5);
                QVERIFY(ThemeManager::contrastRatio(tm.selectionTextColor(), tm.accentColor()) >= 4.5);
            }
        }
        for (const QString& preset : {QStringLiteral("brown"), QStringLiteral("gray")}) {
            QCOMPARE(ThemeManager::normalizeAccentPreset(preset), preset);
            tm.setAccentPreset(preset);
            for (int mode : {0, 1}) {
                tm.setThemeMode(mode);
                const int variantCount = mode == 0 ? 3 : 4;
                for (int variant = 0; variant < variantCount; ++variant) {
                    if (mode == 0) tm.setLightVariant(variant);
                    else tm.setDarkVariant(variant);
                    QVERIFY(ThemeManager::contrastRatio(tm.buttonTextColor(), tm.buttonFillColor()) >= 4.5);
                    QVERIFY(ThemeManager::contrastRatio(tm.linkColor(), tm.surfaceColor()) >= 4.5);
                    QVERIFY(ThemeManager::contrastRatio(tm.uiLinkColor(), tm.surfaceColor()) >= 4.5);
                    QVERIFY(ThemeManager::contrastRatio(tm.selectionTextColor(), tm.accentColor()) >= 4.5);
                }
            }
        }
        for (const int combo : {0, 1, 2, 3, 4, 5, 6, 7}) {
            const int mode = combo >= 4 ? 1 : 0;
            tm.setThemeMode(mode);
            if (mode == 0) tm.setLightVariant(combo);
            else tm.setDarkVariant(combo - 4);
            for (const char* accent : {"#3080AA", "#E0457B", "#F2C200", "#2E7D32", "#7C4DFF", "#8A8F98"}) {
                QVERIFY(tm.setCustomAccent(QLatin1String(accent)));
                const QByteArray where = QByteArray(accent) + " combo " + QByteArray::number(combo);
                QVERIFY2(coloredTextReadable(), where.constData());
                QVERIFY2(ThemeManager::contrastRatio(tm.secondaryTextColor(), tm.chatBubbleMine()) >= 4.5, where.constData());
            }
        }
        tm.setAccentPreset(QStringLiteral("blue"));
        tm.setLightVariant(0);
        tm.setDarkVariant(0);
        tm.setThemeMode(2);

        {
            QPalette midDark;
            midDark.setColor(QPalette::Window, QColor(QStringLiteral("#232629")));
            midDark.setColor(QPalette::Base, QColor(QStringLiteral("#1B1E20")));
            midDark.setColor(QPalette::WindowText, QColor(QStringLiteral("#EFF0F1")));
            midDark.setColor(QPalette::Text, QColor(QStringLiteral("#EFF0F1")));
            midDark.setColor(QPalette::Highlight, QColor(QStringLiteral("#3DAEE9")));
            midDark.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#FFFFFF")));
            tm.setSystemPaletteForTesting(midDark);

            QVERIFY(tm.isDarkMode());
            QVERIFY(tm.surfaceColor() != tm.chatBackgroundColor());
            QVERIFY(tm.chatBubbleTheir() != tm.chatBackgroundColor());
            QVERIFY(ThemeManager::contrastRatio(tm.inactiveSubtleColor(), tm.surfaceColor()) >= 3.0);
            QVERIFY(ThemeManager::contrastRatio(tm.placeholderColor(), tm.surfaceColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.placeholderColor(), tm.inputFillColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.secondaryTextColor(), tm.surfaceColor()) >= 4.5);
            QVERIFY(pinnedAndTitleBarReadable());
        }

        {
            QPalette pureWhite;
            pureWhite.setColor(QPalette::Window, QColor(QStringLiteral("#FFFFFF")));
            pureWhite.setColor(QPalette::Base, QColor(QStringLiteral("#FFFFFF")));
            pureWhite.setColor(QPalette::WindowText, QColor(QStringLiteral("#111111")));
            pureWhite.setColor(QPalette::Text, QColor(QStringLiteral("#111111")));
            pureWhite.setColor(QPalette::Highlight, QColor(QStringLiteral("#0068FF")));
            pureWhite.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#FFFFFF")));
            tm.setSystemPaletteForTesting(pureWhite);

            QVERIFY(!tm.isDarkMode());
            QVERIFY(tm.chatBackgroundColor() != tm.surfaceColor());
            QVERIFY(tm.chatBubbleTheir() != tm.chatBackgroundColor());
            QVERIFY(ThemeManager::contrastRatio(tm.inactiveSubtleColor(), tm.surfaceColor()) >= 3.0);
            QVERIFY(ThemeManager::contrastRatio(tm.placeholderColor(), tm.surfaceColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.placeholderColor(), tm.inputFillColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.secondaryTextColor(), tm.surfaceColor()) >= 4.5);
            QVERIFY(pinnedAndTitleBarReadable());

            pureWhite.setColor(QPalette::Highlight, QColor(QStringLiteral("#FFF3A0")));
            tm.setSystemPaletteForTesting(pureWhite);
            QVERIFY(pinnedAndTitleBarReadable());
        }

        tm.setThemeMode(ThemeManager::ZaloLight);
        QVERIFY(tm.setCustomAccent(QStringLiteral("#E0457B")));
        QVERIFY(pinnedAndTitleBarReadable());
        QCOMPARE(tm.pinnedColor(), QColor(QStringLiteral("#F0F2F5")));
        tm.setThemeMode(ThemeManager::ZaloDark);
        QVERIFY(pinnedAndTitleBarReadable());
        tm.setAccentPreset(QStringLiteral("blue"));
    }

    void testCustomAccentFollowsColorAndStaysReadable() {
        ThemeManager tm;
        tm.setThemeMode(ThemeManager::ZaloLight);
        QVERIFY(!tm.setCustomAccent(QStringLiteral("#GG0000")));
        QCOMPARE(tm.hexFromHsv(0.0, 1.0, 1.0), QStringLiteral("#ff0000"));
        QCOMPARE(tm.hexFromHsv(0.0, 0.0, 1.0), QStringLiteral("#ffffff"));
        QVERIFY(tm.setCustomAccent(QStringLiteral("#7A3EB1")));
        QCOMPARE(tm.accentPreset(), QStringLiteral("custom"));
        QCOMPARE(tm.customAccentHex().toLower(), QStringLiteral("#7a3eb1"));
        QVERIFY(!tm.customAccentAdjusted());
        QVERIFY(ThemeManager::contrastRatio(tm.accentColor(), tm.surfaceColor()) >= 3.0);
        QVERIFY(tm.setCustomAccent(QStringLiteral("#FFF700")));
        QVERIFY(tm.customAccentAdjusted());
        QVERIFY(ThemeManager::contrastRatio(tm.accentColor(), tm.surfaceColor()) >= 3.0);
        tm.setThemeMode(ThemeManager::ZaloDark);
        QVERIFY(tm.setCustomAccent(QStringLiteral("#1B1B5E")));
        QVERIFY(tm.customAccentAdjusted());
        QVERIFY(ThemeManager::contrastRatio(tm.accentColor(), tm.surfaceColor()) >= 3.0);
        tm.setAccentPreset(QStringLiteral("blue"));
    }

    void testAccentAdjustedNoteFollowsTheTheme() {
        ThemeManager tm;
        tm.setThemeMode(ThemeManager::ZaloLight);
        QVERIFY(tm.setCustomAccent(QStringLiteral("#1B1B5E")));
        QVERIFY(!tm.customAccentAdjusted());
        QSignalSpy changed(&tm, &ThemeManager::customAccentAdjustedChanged);
        tm.setThemeMode(ThemeManager::ZaloDark);
        QVERIFY(tm.customAccentAdjusted());
        QCOMPARE(changed.count(), 1);
        tm.setThemeMode(ThemeManager::ZaloLight);
        QVERIFY(!tm.customAccentAdjusted());
        QCOMPARE(changed.count(), 2);
        QVERIFY(tm.setCustomAccent(QStringLiteral("#FFF700")));
        QVERIFY(tm.customAccentAdjusted());
        QCOMPARE(changed.count(), 3);
        tm.setAccentPreset(QStringLiteral("blue"));
        QCOMPARE(changed.count(), 4);
    }

    void testThemePreviewsUseTheAccentOfTheirOwnTheme() {
        ThemeManager tm;
        const auto previews = [&tm]() {
            return QList<QColor>{tm.lightPreviewSurfaceColor(), tm.lightPreviewRailColor(), tm.lightPreviewChatColor(),
                                 tm.lightPreviewBubbleMineColor(), tm.darkPreviewSurfaceColor(), tm.darkPreviewRailColor(),
                                 tm.darkPreviewChatColor(), tm.darkPreviewBubbleMineColor()};
        };
        for (const char* accent : {"#FFF700", "#1B1B5E"}) {
            tm.setThemeMode(ThemeManager::ZaloLight);
            QVERIFY(tm.setCustomAccent(QString::fromLatin1(accent)));
            const QList<QColor> chosenInLight = previews();
            QCOMPARE(tm.lightPreviewRailColor(), ThemeManager::liftLightness(tm.accentColor(), -0.05));
            tm.setThemeMode(ThemeManager::ZaloDark);
            QCOMPARE(previews(), chosenInLight);
            QVERIFY(tm.setCustomAccent(QString::fromLatin1(accent)));
            QCOMPARE(previews(), chosenInLight);
        }
        tm.setAccentPreset(QStringLiteral("blue"));
    }

    void testDarkRailStatesFollowAccent() {
        ThemeManager tm;
        const QStringList presets{"blue", "sky", "indigo", "teal", "emerald", "amber", "orange",
                                  "rose", "pink", "violet", "brown", "gray"};
        tm.setThemeMode(ThemeManager::ZaloDark);
        for (int variant = 0; variant < 4; ++variant) {
            tm.setDarkVariant(variant);
            for (const QString& preset : presets) {
                tm.setAccentPreset(preset);
                const QColor rail = tm.railBackgroundColor();
                const double hover = ThemeManager::contrastRatio(tm.railButtonHoverColor(), rail);
                const double pressed = ThemeManager::contrastRatio(tm.railButtonPressedColor(), rail);
                const double active = ThemeManager::contrastRatio(tm.railActiveButtonColor(), rail);
                const double activeHover = ThemeManager::contrastRatio(tm.railActiveHoverColor(), rail);
                const QString where = preset + QStringLiteral(" variant ") + QString::number(variant);
                QVERIFY2(hover > 1.0 && hover < pressed, qPrintable(where));
                QVERIFY2(pressed < active, qPrintable(where));
                QVERIFY2(active >= 1.8, qPrintable(where));
                QVERIFY2(activeHover > active, qPrintable(where));
                QVERIFY2(ThemeManager::contrastRatio(tm.railForegroundColor(), tm.railActiveHoverColor()) >= 4.5, qPrintable(where));
                const QColor accent = tm.accentColor();
                const QColor activeColor = tm.railActiveButtonColor();
                const int accentHue = accent.hslHue();
                const int activeHue = activeColor.hslHue();
                if (accent.hslSaturation() > 60 && accentHue >= 0 && activeHue >= 0) {
                    const int diff = qAbs(accentHue - activeHue);
                    QVERIFY2(qMin(diff, 360 - diff) <= 30, qPrintable(where));
                }
            }
        }
        tm.setAccentPreset(QStringLiteral("blue"));
        tm.setDarkVariant(0);
        tm.setThemeMode(ThemeManager::ZaloDark);
        {
            QQmlEngine bindingEngine;
            bindingEngine.rootContext()->setContextProperty(QStringLiteral("tmRef"), &tm);
            QQmlComponent bindingComponent(&bindingEngine);
            bindingComponent.setData("import QtQuick\nQtObject {\n"
                                     "    property color active: tmRef.railActiveButtonColor\n"
                                     "    property color activeHover: tmRef.railActiveHoverColor\n"
                                     "    property color hover: tmRef.railButtonHoverColor\n"
                                     "    property color pressed: tmRef.railButtonPressedColor\n}",
                                     QUrl());
            std::unique_ptr<QObject> bound(bindingComponent.create());
            QVERIFY2(bound != nullptr, qPrintable(bindingComponent.errorString()));
            for (const QString& preset : {QStringLiteral("rose"), QStringLiteral("emerald"), QStringLiteral("violet"), QStringLiteral("blue")}) {
                tm.setAccentPreset(preset);
                QCOMPARE(bound->property("active").value<QColor>(), tm.railActiveButtonColor());
                QCOMPARE(bound->property("activeHover").value<QColor>(), tm.railActiveHoverColor());
                QCOMPARE(bound->property("hover").value<QColor>(), tm.railButtonHoverColor());
                QCOMPARE(bound->property("pressed").value<QColor>(), tm.railButtonPressedColor());
            }
        }
        tm.setAccentPreset(QStringLiteral("blue"));
        tm.setDarkVariant(0);
        tm.setThemeMode(ThemeManager::ZaloLight);
        tm.setAccentPreset(QStringLiteral("emerald"));
        QCOMPARE(tm.railActiveButtonColor().alpha(), 0xF2);
        QVERIFY(ThemeManager::contrastRatio(tm.accentColor(), QColor(255, 255, 255)) >= 3.0);
        tm.setAccentPreset(QStringLiteral("blue"));
        tm.setThemeMode(2);
    }

    void testShortcutPrimaryTextFallback() {
        using Zalos::Core::Platform::ShortcutMap;
        QTemporaryDir config;
        ShortcutMap map;
        map.load(config.path());
        QCOMPARE(map.primaryText(QStringLiteral("composer.voice")), QStringLiteral("Ctrl+Shift+R"));
        QCOMPARE(map.primaryText(QStringLiteral("unknown")), QString());
        QVERIFY(map.keys(QStringLiteral("unknown")).isEmpty());
    }

    void testEveryShortcutCommandHasALabel() {
        using Zalos::Core::Platform::ShortcutMap;
        QTemporaryDir config;
        ShortcutMap map;
        map.load(config.path());
        const QStringList commands = map.commands();
        QCOMPARE(QSet<QString>(commands.cbegin(), commands.cend()).size(), commands.size());
        const QHash<QString, QStringList> defaults = ShortcutMap::defaults();
        for (auto it = defaults.cbegin(); it != defaults.cend(); ++it) QVERIFY2(commands.contains(it.key()), qPrintable(it.key()));
        for (const QString& command : commands) {
            const QString vi = map.label(command, false);
            const QString en = map.label(command, true);
            QVERIFY2(defaults.contains(command), qPrintable(command));
            QVERIFY2(!vi.isEmpty() && vi != command, qPrintable(command));
            QVERIFY2(!en.isEmpty() && en != command && en != vi, qPrintable(command));
        }
        QCOMPARE(map.label(QStringLiteral("chat.next"), false), QStringLiteral("Hội thoại tiếp theo"));
        QCOMPARE(map.label(QStringLiteral("edit.selectAll"), true), QStringLiteral("Select all"));
        QCOMPARE(map.label(QStringLiteral("made.up"), true), QStringLiteral("made.up"));
        QCOMPARE(map.primaryText(QStringLiteral("call.startVoice")), QStringLiteral("Ctrl+Alt+C"));
        QCOMPARE(map.primaryText(QStringLiteral("call.startVideo")), QStringLiteral("Ctrl+Alt+V"));
        QSet<QString> taken;
        for (const QString& command : commands) {
            for (const QString& key : map.keys(command)) {
                QVERIFY2(!taken.contains(key), qPrintable(command));
                taken.insert(key);
            }
        }

        Zalos::Core::Views::ShortcutLayout layout;
        layout.setShortcuts(&map);
        for (int i = 0; i < layout.groupCount(); ++i) {
            const QString key = layout.groupAt(i)->key();
            QVERIFY2(map.groupTitle(key, true) != QLatin1String("Other"), qPrintable(key));
            QVERIFY2(map.groupTitle(key, false) != QStringLiteral("Khác"), qPrintable(key));
        }
        QCOMPARE(map.groupTitle(QStringLiteral("interface"), false), QStringLiteral("Giao diện & ứng dụng"));
        QCOMPARE(map.groupTitle(QStringLiteral("other"), false), QStringLiteral("Khác"));
        QCOMPARE(map.groupTitle(QStringLiteral("other"), true), QStringLiteral("Other"));
    }

    void testBoundedHashEvictsInInsertionOrder() {
        BoundedSet<QString> ids;
        for (int i = 0; i < kMaxTrackedIds; ++i) ids.insert(QStringLiteral("u-b%1").arg(i));
        QCOMPARE(int(ids.size()), kMaxTrackedIds);
        ids.insert(QStringLiteral("u-b0"));
        QCOMPARE(int(ids.size()), kMaxTrackedIds);
        ids.insert(QStringLiteral("u-new"));
        QVERIFY(!ids.contains(QStringLiteral("u-b0")));
        QVERIFY(ids.contains(QStringLiteral("u-b1")));
        QVERIFY(ids.contains(QStringLiteral("u-new")));
        QCOMPARE(int(ids.size()), kMaxTrackedIds);
    }

    void testSavedWindowSizeIsRestored() {
        QSettings().setValue(QStringLiteral("window/width"), 640);
        QSettings().setValue(QStringLiteral("window/height"), 560);
        const auto cleanup = qScopeGuard([]() { QSettings().remove(QStringLiteral("window")); });
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine);
        QVERIFY(window != nullptr);
        QCOMPARE(window->width(), 640);
    }

    void testMaximizedWindowStaysHiddenWhenStartedInTray() {
        QSettings().setValue(QStringLiteral("window/maximized"), true);
        const auto cleanup = qScopeGuard([]() { QSettings().remove(QStringLiteral("window")); });
        QQuickWindow window;
        Zalos::Core::Platform::WindowStateKeeper keeper;
        keeper.setWindow(&window);
        keeper.restore(true);
        QVERIFY(!window.isVisible());
        keeper.showAndActivate();
        QCOMPARE(window.visibility(), QWindow::Maximized);
    }

    void testEveryWayToTheTrayIsAnnounced() {
        QSettings().remove(QStringLiteral("window"));
        const auto cleanup = qScopeGuard([]() { QSettings().remove(QStringLiteral("window")); });
        QQuickWindow window;
        Zalos::Core::Platform::WindowStateKeeper keeper;
        QSignalSpy hidden(&keeper, &Zalos::Core::Platform::WindowStateKeeper::hiddenToTray);
        keeper.setWindow(&window);
        keeper.restore(true);
        QCOMPARE(hidden.count(), 1);
        keeper.toggle();
        QTRY_VERIFY(window.isVisible());
        QCOMPARE(hidden.count(), 1);
        keeper.hideForScreenshot();
        QCOMPARE(hidden.count(), 1);
        keeper.restoreAfterScreenshot();
        QTRY_VERIFY(window.isVisible());
        keeper.hideToTray();
        QCOMPARE(hidden.count(), 2);
    }

    void testLazyPopupLifetime() {
        ThemeManager themeMgr;
        QQmlEngine engine;
        engine.addImportPath(QStringLiteral("qrc:/"));
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        QQmlComponent component(&engine);
        component.setData(R"(import QtQuick
import Zalos
Window {
    width: 300; height: 200; visible: true
    Item {
        objectName: "host"
        LazyPopup { objectName: "kept"; ZPopup { objectName: "keptPopup"; width: 50; height: 50 } }
        LazyPopup { objectName: "dropped"; destroyOnClose: true; ZPopup { objectName: "droppedPopup"; width: 50; height: 50 } }
        LazyPopup { objectName: "remote"; destroyOnClose: true; source: "qrc:/Zalos/src/qml/common/ZPopup.qml" }
    }
})", QUrl());
        QScopedPointer<QObject> window(component.create());
        QVERIFY2(window, qPrintable(component.errorString()));
        auto* host = window->findChild<QQuickItem*>(QStringLiteral("host"));
        QVERIFY(host != nullptr);
        for (const char* name : {"kept", "dropped", "remote"}) {
            QObject* lazy = window->findChild<QObject*>(QLatin1String(name));
            QVERIFY(lazy != nullptr);
            QVERIFY(lazy->property("item").value<QObject*>() == nullptr);
            QVERIFY(QMetaObject::invokeMethod(lazy, "close"));
            QVERIFY(lazy->property("item").value<QObject*>() == nullptr);
            QVERIFY(QMetaObject::invokeMethod(lazy, "open"));
            QPointer<QObject> popup = lazy->property("item").value<QObject*>();
            QVERIFY(popup != nullptr);
            QCOMPARE(popup->property("parent").value<QQuickItem*>(), host);
            QTRY_VERIFY(lazy->property("opened").toBool());
            QVERIFY(QMetaObject::invokeMethod(lazy, "close"));
            QTRY_VERIFY(!lazy->property("opened").toBool());
            if (QLatin1String(name) != QLatin1String("kept")) QTRY_VERIFY(popup.isNull());
            QCOMPARE(lazy->property("item").value<QObject*>(), popup.data());
            QVERIFY(QMetaObject::invokeMethod(lazy, "open"));
            QTRY_VERIFY(lazy->property("opened").toBool());
        }
    }

    void testActivatingTheWindowKeepsItsSize() {
        QSettings().remove(QStringLiteral("window"));
        auto cleanup = qScopeGuard([]() { QSettings().remove(QStringLiteral("window")); });
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine);
        QVERIFY(window != nullptr);
        for (const QWindow::Visibility shown : {QWindow::Maximized, QWindow::FullScreen, QWindow::Windowed}) {
            window->setVisibility(shown);
            QTRY_COMPARE_WITH_TIMEOUT(window->visibility(), shown, 1000);
            QVERIFY(QMetaObject::invokeMethod(window, "showAndActivate"));
            QTest::qWait(50);
            QCOMPARE(window->visibility(), shown);
            QVERIFY(QMetaObject::invokeMethod(window, "hideToTray"));
            QTRY_VERIFY_WITH_TIMEOUT(!window->isVisible(), 1000);
            QVERIFY(QMetaObject::invokeMethod(window, "showAndActivate"));
            QTRY_COMPARE_WITH_TIMEOUT(window->visibility(), shown, 1000);
        }
    }

    void testScreenshotPreservesWindowVisibility() {
        QSettings().remove(QStringLiteral("window"));
        auto cleanup = qScopeGuard([]() {
            QSettings().remove(QStringLiteral("window"));
        });

        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine);
        QVERIFY(window != nullptr);

        window->showMaximized();
        QTRY_COMPARE_WITH_TIMEOUT(window->visibility(), QWindow::Maximized, 1000);
        emit client.requestRestoreAfterScreenshot();
        QCoreApplication::processEvents();
        QTest::qWait(50);
        QVERIFY(window->isVisible());
        QCOMPARE(window->visibility(), QWindow::Maximized);

        window->showFullScreen();
        QTRY_COMPARE_WITH_TIMEOUT(window->visibility(), QWindow::FullScreen, 1000);
        emit client.requestRestoreAfterScreenshot();
        QCoreApplication::processEvents();
        QTest::qWait(50);
        QVERIFY(window->isVisible());
        QCOMPARE(window->visibility(), QWindow::FullScreen);

        window->showMaximized();
        QTRY_COMPARE_WITH_TIMEOUT(window->visibility(), QWindow::Maximized, 1000);
        emit client.requestHideForScreenshot();
        QTRY_VERIFY_WITH_TIMEOUT(!window->isVisible(), 1000);
        emit client.requestRestoreAfterScreenshot();
        QTRY_VERIFY_WITH_TIMEOUT(window->isVisible(), 1000);
        QTRY_COMPARE_WITH_TIMEOUT(window->visibility(), QWindow::Maximized, 1000);

        window->showFullScreen();
        QTRY_COMPARE_WITH_TIMEOUT(window->visibility(), QWindow::FullScreen, 1000);
        emit client.requestHideForScreenshot();
        QTRY_VERIFY_WITH_TIMEOUT(!window->isVisible(), 1000);
        emit client.requestRestoreAfterScreenshot();
        QTRY_VERIFY_WITH_TIMEOUT(window->isVisible(), 1000);
        QTRY_COMPARE_WITH_TIMEOUT(window->visibility(), QWindow::FullScreen, 1000);

        window->showNormal();
        QTRY_COMPARE_WITH_TIMEOUT(window->visibility(), QWindow::Windowed, 1000);
        emit client.requestHideForScreenshot();
        QTRY_VERIFY_WITH_TIMEOUT(!window->isVisible(), 1000);
        emit client.requestRestoreAfterScreenshot();
        QTRY_VERIFY_WITH_TIMEOUT(window->isVisible(), 1000);
        QTRY_COMPARE_WITH_TIMEOUT(window->visibility(), QWindow::Windowed, 1000);
    }

    void testVideoFramesConvertLikeQt() {
        using namespace Zalos::Core::Media;
        auto fill = [](ZVideoFrame& frame, int planes, int h) {
            for (int plane = 0; plane < planes; ++plane) {
                uchar* bits = frame.writableBits(plane);
                const int stride = frame.bytesPerLine(plane);
                const int rows = (planes > 1 && plane > 0) ? (h + 1) / 2 : h;
                const int bytes = stride * rows;
                for (int i = 0; i < bytes; ++i) bits[i] = uchar(40 + ((i / stride) / 4 * 3 + (i % stride) / 8 * 5 + plane * 60) % 170);
            }
        };
        const QList<QPair<ZVideoFrame::PixelFormat, int>> formats{
            {ZVideoFrame::PixelFormat::YUV420P, 3},
            {ZVideoFrame::PixelFormat::NV12, 2},
            {ZVideoFrame::PixelFormat::YUYV, 1},
            {ZVideoFrame::PixelFormat::UYVY, 1},
            {ZVideoFrame::PixelFormat::RGB32, 1},
        };
        for (const auto& entry : formats) {
            ZVideoFrame frame(QSize(320, 240), entry.first);
            fill(frame, entry.second, 240);
            QVERIFY(canConvertVideoFrame(frame));
            const QImage expected = frame.toImage().convertToFormat(QImage::Format_RGB32);
            const QImage actual = convertVideoFrame(frame).convertToFormat(QImage::Format_RGB32);
            QCOMPARE(actual.size(), expected.size());
            int worst = 0;
            for (int y = 4; y < 236; y += 3) {
                for (int x = 4; x < 316; x += 3) {
                    const QRgb a = actual.pixel(x, y);
                    const QRgb b = expected.pixel(x, y);
                    worst = std::max({worst, qAbs(qRed(a) - qRed(b)), qAbs(qGreen(a) - qGreen(b)), qAbs(qBlue(a) - qBlue(b))});
                }
            }
            QVERIFY2(worst <= 4, qPrintable(QStringLiteral("format %1 differs by %2").arg(int(entry.first)).arg(worst)));
        }
        QVERIFY(!canConvertVideoFrame(ZVideoFrame()));

        ZVideoFrame large(QSize(1280, 720), ZVideoFrame::PixelFormat::YUV420P);
        fill(large, 3, 720);
        QElapsedTimer clock;
        clock.start();
        for (int i = 0; i < 20; ++i) QVERIFY(!convertVideoFrame(large).isNull());
        qInfo() << "convert 1280x720 ms" << double(clock.nsecsElapsed()) / 20e6;
    }

    void testVideoFrameBuffersAreReused() {
        using Zalos::Core::Media::ZVideoFrame;
        using Format = ZVideoFrame::PixelFormat;
        const QSize size(64, 48);
        ZVideoFrame::releasePool();
        QCOMPARE(ZVideoFrame::pooledBufferCount(), qsizetype(0));

        const uchar* firstBits = nullptr;
        {
            const ZVideoFrame first(size, Format::YUV420P, ZVideoFrame::ColorSpace::BT709, ZVideoFrame::ColorRange::Full);
            firstBits = first.bits(0);
            const ZVideoFrame shared = first;
            const ZVideoFrame second(size, Format::YUV420P);
            QVERIFY(second.bits(0) != firstBits);
            QCOMPARE(ZVideoFrame::pooledBufferCount(), qsizetype(2));
        }
        ZVideoFrame held(size, Format::YUV420P);
        QCOMPARE(held.bits(0), firstBits);
        QCOMPARE(held.colorSpace(), ZVideoFrame::ColorSpace::Undefined);
        QCOMPARE(held.colorRange(), ZVideoFrame::ColorRange::Limited);
        QCOMPARE(ZVideoFrame::pooledBufferCount(), qsizetype(2));

        std::memset(held.writableBits(0), 90, size_t(held.bytesPerLine(0) * size.height()));
        for (int i = 0; i < 200; ++i) {
            ZVideoFrame next(size, Format::YUV420P);
            QVERIFY(next.bits(0) != held.bits(0));
            std::memset(next.writableBits(0), i, size_t(next.bytesPerLine(0) * size.height()));
        }
        QCOMPARE(int(held.bits(0)[0]), 90);

        const ZVideoFrame wider(QSize(128, 48), Format::YUV420P);
        QCOMPARE(wider.bytesPerLine(0), 128);
        const ZVideoFrame otherFormat(size, Format::NV12);
        QVERIFY(otherFormat.bits(2) == nullptr);

        QList<ZVideoFrame> many;
        for (int i = 0; i < 40; ++i) many.append(ZVideoFrame(size, Format::YUYV));
        QVERIFY(ZVideoFrame::pooledBufferCount() <= 8);

        ZVideoFrame::releasePool();
        QCOMPARE(ZVideoFrame::pooledBufferCount(), qsizetype(0));
        QCOMPARE(int(held.bits(0)[0]), 90);
        many.clear();
        held = ZVideoFrame();
        QCOMPARE(ZVideoFrame::pooledBufferCount(), qsizetype(0));
    }

    void testSoftwareVideoItemSkipsUnseenFrames() {
        using Zalos::Core::Media::SoftwareVideoItem;
        using Zalos::Core::Media::ZVideoFrame;
        const auto grayFrame = [](int level) {
            ZVideoFrame frame(QSize(160, 160), ZVideoFrame::PixelFormat::YUV420P);
            std::memset(frame.writableBits(0), level, size_t(frame.bytesPerLine(0) * 160));
            std::memset(frame.writableBits(1), 128, size_t(frame.bytesPerLine(1) * 80));
            std::memset(frame.writableBits(2), 128, size_t(frame.bytesPerLine(2) * 80));
            return frame;
        };
        QQuickWindow window;
        window.setColor(Qt::black);
        window.resize(160, 160);
        auto* item = new SoftwareVideoItem(window.contentItem());
        item->setSize(QSizeF(160, 160));
        item->videoSink()->setVideoFrame(grayFrame(40));
        QTest::qWait(50);
        QCOMPARE(item->conversionCount(), quint64(0));

        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(item->conversionCount(), quint64(1), 2000);

        item->setVisible(false);
        for (const int level : {70, 100, 200}) item->videoSink()->setVideoFrame(grayFrame(level));
        QTest::qWait(50);
        QCOMPARE(item->conversionCount(), quint64(1));
        item->setVisible(true);
        QTRY_VERIFY_WITH_TIMEOUT(qGreen(window.grabWindow().pixel(80, 80)) > 180, 2000);
        QCOMPARE(item->conversionCount(), quint64(2));

        window.hide();
        for (const int level : {150, 100, 40}) item->videoSink()->setVideoFrame(grayFrame(level));
        QTest::qWait(50);
        QCOMPARE(item->conversionCount(), quint64(2));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(item->conversionCount(), quint64(3), 2000);
        QTRY_VERIFY_WITH_TIMEOUT(qGreen(window.grabWindow().pixel(80, 80)) < 60, 2000);
    }

    void testSoftwareVideoItemDropsLateFrames() {
        using Zalos::Core::Media::SoftwareVideoItem;
        using Zalos::Core::Media::ZVideoFrame;
        ZVideoFrame frame(QSize(640, 480), ZVideoFrame::PixelFormat::YUV420P);
        QQuickWindow window;
        window.resize(640, 480);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* item = new SoftwareVideoItem(window.contentItem());
        item->setSize(QSizeF(640, 480));
        item->videoSink()->setVideoFrame(frame);
        QVERIFY(item->hasFrame());
        item->videoSink()->setVideoFrame(ZVideoFrame());
        QTest::qWait(50);
        QVERIFY(!item->hasFrame());
        QVERIFY(item->frameSize().isEmpty());
        item->videoSink()->setVideoFrame(frame);
        delete item;
        QTest::qWait(50);
    }

    void testSoftwareVideoItemRendersFrames() {
        using Zalos::Core::Media::SoftwareVideoItem;

        QRectF target;
        QRectF source;
        SoftwareVideoItem::computeRects(QSizeF(160, 160), QSize(160, 80), Qt::IgnoreAspectRatio, &target, &source);
        QCOMPARE(target, QRectF(0, 0, 160, 160));
        QCOMPARE(source, QRectF(0, 0, 160, 80));

        SoftwareVideoItem::computeRects(QSizeF(160, 160), QSize(160, 80), Qt::KeepAspectRatio, &target, &source);
        QCOMPARE(target, QRectF(0, 40, 160, 80));
        QCOMPARE(source, QRectF(0, 0, 160, 80));

        SoftwareVideoItem::computeRects(QSizeF(160, 160), QSize(80, 160), Qt::KeepAspectRatio, &target, &source);
        QCOMPARE(target, QRectF(40, 0, 80, 160));
        QCOMPARE(source, QRectF(0, 0, 80, 160));

        SoftwareVideoItem::computeRects(QSizeF(80, 80), QSize(160, 80), Qt::KeepAspectRatioByExpanding, &target, &source);
        QCOMPARE(target, QRectF(0, 0, 80, 80));
        QCOMPARE(source, QRectF(40, 0, 80, 80));

        SoftwareVideoItem::computeRects(QSizeF(80, 80), QSize(80, 160), Qt::KeepAspectRatioByExpanding, &target, &source);
        QCOMPARE(target, QRectF(0, 0, 80, 80));
        QCOMPARE(source, QRectF(0, 40, 80, 80));

        {
            using Zalos::Core::Media::ZVideoFrame;
            using Zalos::Core::Media::ZMediaPlayer;
            QQuickWindow window;
            window.setColor(Qt::black);
            window.resize(160, 160);
            auto* item = new SoftwareVideoItem(window.contentItem());
            item->setSize(QSizeF(160, 160));
            QVERIFY(item->videoSink() != nullptr);

            ZVideoFrame yuvFrame(QSize(160, 80), ZVideoFrame::PixelFormat::YUV420P);
            std::memset(yuvFrame.writableBits(0), 150, size_t(yuvFrame.bytesPerLine(0) * 80));
            std::memset(yuvFrame.writableBits(1), 44, size_t(yuvFrame.bytesPerLine(1) * 40));
            std::memset(yuvFrame.writableBits(2), 21, size_t(yuvFrame.bytesPerLine(2) * 40));
            item->videoSink()->setVideoFrame(yuvFrame);
            QVERIFY(item->hasFrame());
            QCOMPARE(item->frameSize(), QSize(160, 80));

            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            QTest::qWait(50);
            QImage grab = window.grabWindow();
            QVERIFY(!grab.isNull());
            const QRgb centerGreen = grab.pixel(80, 80);
            QVERIFY2(qGreen(centerGreen) > 170 && qRed(centerGreen) < 80 && qBlue(centerGreen) < 80,
                     qPrintable(QStringLiteral("expected green center pixel, got (%1,%2,%3)")
                                    .arg(qRed(centerGreen)).arg(qGreen(centerGreen)).arg(qBlue(centerGreen))));
            const QRgb topLetterbox = grab.pixel(80, 10);
            QVERIFY2(qRed(topLetterbox) < 20 && qGreen(topLetterbox) < 20 && qBlue(topLetterbox) < 20,
                     qPrintable(QStringLiteral("expected black letterbox pixel, got (%1,%2,%3)")
                                    .arg(qRed(topLetterbox)).arg(qGreen(topLetterbox)).arg(qBlue(topLetterbox))));

            item->setFillMode(Qt::KeepAspectRatioByExpanding);
            QTest::qWait(50);
            grab = window.grabWindow();
            const QRgb croppedTop = grab.pixel(80, 10);
            QVERIFY2(qGreen(croppedTop) > 170 && qRed(croppedTop) < 80 && qBlue(croppedTop) < 80,
                     qPrintable(QStringLiteral("expected green cropped pixel, got (%1,%2,%3)")
                                    .arg(qRed(croppedTop)).arg(qGreen(croppedTop)).arg(qBlue(croppedTop))));

            QImage blueImg(160, 160, QImage::Format_ARGB32);
            blueImg.fill(0xFF0000FF);
            item->videoSink()->setVideoFrame(ZVideoFrame::fromImage(blueImg));
            QTest::qWait(50);
            grab = window.grabWindow();
            const QRgb centerBlue = grab.pixel(80, 80);
            QVERIFY2(qBlue(centerBlue) > 200 && qRed(centerBlue) < 40 && qGreen(centerBlue) < 40,
                     qPrintable(QStringLiteral("expected blue pixel, got (%1,%2,%3)")
                                    .arg(qRed(centerBlue)).arg(qGreen(centerBlue)).arg(qBlue(centerBlue))));

            item->videoSink()->setVideoFrame(ZVideoFrame());
            QVERIFY(!item->hasFrame());
            QVERIFY(item->frameSize().isEmpty());

            ZMediaPlayer player;
            player.setVideoOutput(item);
            QCOMPARE(player.videoOutput(), item);
        }

        const QByteArray prevBackend = qgetenv("QT_QUICK_BACKEND");
        const auto restoreBackend = qScopeGuard([&prevBackend]() {
            if (prevBackend.isNull()) qunsetenv("QT_QUICK_BACKEND");
            else qputenv("QT_QUICK_BACKEND", prevBackend);
        });
        qputenv("QT_QUICK_BACKEND", "software");

        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        QQmlApplicationEngine engine;
        engine.addImportPath(QStringLiteral("qrc:/"));
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        engine.loadFromModule("Zalos", "ZVideoView");
        auto* rootItem = qobject_cast<QQuickItem*>(engine.rootObjects().value(0));
        QVERIFY(rootItem != nullptr);
        auto* swItem = qobject_cast<SoftwareVideoItem*>(rootItem->property("output").value<QObject*>());
        QVERIFY(swItem != nullptr);
        QCOMPARE(rootItem->property("videoSink").value<QObject*>(), static_cast<QObject*>(swItem->videoSink()));
    }

    void testBoundLoaderAndMainQmlQt64Safe() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("bound component|Component is not ready")));

        {
            QQmlEngine engine;
            engine.addImportPath(QStringLiteral("qrc:/"));
            engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
            const QByteArray qml =
                "pragma ComponentBehavior: Bound\n"
                "import QtQuick\n"
                "import Zalos\n"
                "Item {\n"
                "    id: box\n"
                "    property bool on: true\n"
                "    property string outerTag: 'hello'\n"
                "    Loader {\n"
                "        id: impLoader\n"
                "        objectName: 'impLoader'\n"
                "        active: box.on\n"
                "        sourceComponent: Item {\n"
                "            implicitWidth: 120\n"
                "            implicitHeight: 44\n"
                "            readonly property string echoed: box.outerTag\n"
                "        }\n"
                "    }\n"
                "    Loader {\n"
                "        id: expLoader\n"
                "        objectName: 'expLoader'\n"
                "        active: box.on\n"
                "        sourceComponent: Rectangle {\n"
                "            width: 96\n"
                "            height: 28\n"
                "        }\n"
                "    }\n"
                "}\n";
            QQmlComponent comp(&engine);
            comp.setData(qml, QUrl(QStringLiteral("qrc:/Zalos/TestBoundLoader.qml")));
            QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
            std::unique_ptr<QObject> root(comp.create());
            QVERIFY(root != nullptr);
            auto* impLoader = root->findChild<QQuickItem*>(QStringLiteral("impLoader"));
            auto* expLoader = root->findChild<QQuickItem*>(QStringLiteral("expLoader"));
            QVERIFY(impLoader != nullptr && expLoader != nullptr);
            auto* impItem = impLoader->property("item").value<QQuickItem*>();
            auto* expItem = expLoader->property("item").value<QQuickItem*>();
            QVERIFY(impItem != nullptr);
            QVERIFY(expItem != nullptr);
            QCOMPARE(impItem->property("echoed").toString(), QStringLiteral("hello"));
            QCOMPARE(impLoader->implicitWidth(), 120.0);
            QCOMPARE(impLoader->implicitHeight(), 44.0);
            QCOMPARE(expLoader->width(), 96.0);
            QCOMPARE(expLoader->height(), 28.0);

            root->setProperty("on", false);
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            QVERIFY(impLoader->property("item").value<QQuickItem*>() == nullptr);
            QVERIFY(expLoader->property("item").value<QQuickItem*>() == nullptr);
        }

        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(false);
        QQmlApplicationEngine engine;
        prepareEngine(engine);
        engine.addImageProvider("screenshot", new Zalos::Core::Platform::ScreenshotPreviewProvider);
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        QTest::qWait(150);

        client.setLoggedInForTesting(true);
        client.ui()->setProperty("showSettingsModal", true);
        QTest::qWait(250);
        client.ui()->setProperty("showSettingsModal", false);
        QTest::qWait(50);
    }

    void testRailMenuFitsBesideRailInPortrait() {
        ThemeManager themeMgr;
        themeMgr.setInterfaceScalePercent(90);
        const auto restoreScale = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        QQmlEngine engine;
        engine.addImportPath(QStringLiteral("qrc:/"));
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));

        const QByteArray qml =
            "import QtQuick\n"
            "import QtQuick\n"
            "import Zalos\n"
            "Window {\n"
            "    id: win\n"
            "    width: 390\n"
            "    height: 800\n"
            "    visible: true\n"
            "    Item {\n"
            "        id: rail\n"
            "        width: 52\n"
            "        height: win.height\n"
            "        ZPopupMenu {\n"
            "            id: railMenu\n"
            "            objectName: 'railMenu'\n"
            "            sideOffset: rail.width + Theme.dp(6)\n"
            "            x: rail.width + Theme.dp(6)\n"
            "            contentItem: Item { implicitWidth: 600; implicitHeight: 20 }\n"
            "        }\n"
            "        ZPopupMenu {\n"
            "            id: plainMenu\n"
            "            objectName: 'plainMenu'\n"
            "            x: rail.width + Theme.dp(6)\n"
            "            contentItem: Item { implicitWidth: 600; implicitHeight: 20 }\n"
            "        }\n"
            "    }\n"
            "    Item {\n"
            "        x: 120\n"
            "        y: 90\n"
            "        ZPopupMenu {\n"
            "            objectName: 'offsetMenu'\n"
            "            x: 7\n"
            "            y: 5\n"
            "            contentItem: Item { implicitWidth: 100; implicitHeight: 30 }\n"
            "        }\n"
            "    }\n"
            "    ZPopupMenu {\n"
            "        objectName: 'overlayMenu'\n"
            "        parent: ZOverlay.overlay\n"
            "        x: 30\n"
            "        y: 40\n"
            "        contentItem: Item { implicitWidth: 100; implicitHeight: 30 }\n"
            "    }\n"
            "}\n";
        QQmlComponent comp(&engine);
        comp.setData(qml, QUrl(QStringLiteral("qrc:/Zalos/TestRailMenu.qml")));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
        std::unique_ptr<QObject> root(comp.create());
        QVERIFY(root != nullptr);

        QObject* railMenu = root->findChild<QObject*>(QStringLiteral("railMenu"));
        QObject* plainMenu = root->findChild<QObject*>(QStringLiteral("plainMenu"));
        QVERIFY(railMenu && plainMenu);
        QTRY_COMPARE(root->property("width").toDouble(), 390.0);
        QTest::qWait(150);
        QVERIFY(QMetaObject::invokeMethod(railMenu, "open"));
        QVERIFY(QMetaObject::invokeMethod(plainMenu, "open"));
        QTRY_VERIFY(railMenu->property("width").toDouble() > 0);
        const double railX = railMenu->property("x").toDouble();
        const QString state = QStringLiteral("win=%1 x=%2 w=%3 plain=%4")
                                  .arg(root->property("width").toDouble())
                                  .arg(railX)
                                  .arg(railMenu->property("width").toDouble())
                                  .arg(plainMenu->property("width").toDouble());
        QVERIFY2(qFuzzyCompare(railX, 58.0), qPrintable(state));
        QVERIFY2(qFuzzyCompare(railMenu->property("width").toDouble(), qMin(360.0, 390.0 - railX - 8.0)), qPrintable(state));
        QVERIFY2(qFuzzyCompare(plainMenu->property("width").toDouble(), 360.0), qPrintable(state));

        QVERIFY(QMetaObject::invokeMethod(railMenu, "close"));
        QVERIFY(QMetaObject::invokeMethod(plainMenu, "close"));
        auto* window = qobject_cast<QQuickWindow*>(root.get());
        QVERIFY(window);
        auto* activity = Zalos::Core::Platform::InputActivity::s_instance;
        std::unique_ptr<Zalos::Core::Platform::InputActivity> ownedActivity;
        if (!activity) {
            ownedActivity = std::make_unique<Zalos::Core::Platform::InputActivity>();
            activity = ownedActivity.get();
        }
        window->installEventFilter(activity);
        QPointingDevice* touchScreen = QTest::createTouchDevice(QInputDevice::DeviceType::TouchScreen);
        QTest::touchEvent(window, touchScreen).press(0, QPoint(200, 400), window);
        QTest::touchEvent(window, touchScreen).release(0, QPoint(200, 400), window);
        QTRY_VERIFY(activity->touchActive());
        QVERIFY(QMetaObject::invokeMethod(railMenu, "open"));
        QTRY_VERIFY(railMenu->property("sheet").toBool());
        QTRY_VERIFY2(railMenu->property("width").toDouble() <= 360.0, qPrintable(QString::number(railMenu->property("width").toDouble())));
        QVERIFY(railMenu->property("width").toDouble() <= 390.0 - 16.0);
        const auto shownAt = [](QObject* menu) {
            auto* body = menu->property("contentItem").value<QQuickItem*>();
            return body->parentItem()->mapRectToScene(QRectF(QPointF(), body->parentItem()->size()));
        };
        const auto docked = [&](QObject* menu) {
            const QRectF frame = shownAt(menu);
            return menu->property("opened").toBool() && qAbs(frame.center().x() - window->width() / 2.0) <= 0.5
                && qAbs(frame.bottom() - (window->height() - menu->property("bottomMargin").toDouble())) < 0.01;
        };
        QTRY_VERIFY(docked(railMenu));
        QVERIFY(QMetaObject::invokeMethod(railMenu, "close"));
        window->resize(420, 700);
        for (const char* name : {"offsetMenu", "overlayMenu"}) {
            auto* menu = root->findChild<Zalos::Core::Platform::ZPopupBase*>(QString::fromLatin1(name));
            QVERIFY2(menu, name);
            QVERIFY(QMetaObject::invokeMethod(menu, "open"));
            QTRY_VERIFY2(docked(menu), name);
            QVERIFY(menu->containsScenePoint(shownAt(menu).center()));
        }
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(window->width() / 2, window->height() - 20));
        QTRY_VERIFY(!activity->touchActive());
        for (const auto& [name, place] : {std::pair{"offsetMenu", QPointF(127, 95)}, std::pair{"overlayMenu", QPointF(30, 40)}}) {
            auto* menu = root->findChild<QObject*>(QString::fromLatin1(name));
            QVERIFY2(docked(menu), name);
            QVERIFY(QMetaObject::invokeMethod(menu, "close"));
            QVERIFY(QMetaObject::invokeMethod(menu, "open"));
            QTRY_COMPARE(shownAt(menu).topLeft(), place);
            QVERIFY(QMetaObject::invokeMethod(menu, "close"));
        }
        window->removeEventFilter(activity);
    }

    void testTextTooLongSignalDrivesComposerShake() {
        ZaloClient client;
        client.selectConversation(QStringLiteral("c-fixture"), QStringLiteral("Fixture"), QString());
        QSignalSpy tooLong(&client, &ZaloClient::textTooLong);
        client.sendMessage(QString(150001, QLatin1Char('a')));
        QCOMPARE(tooLong.count(), 1);
    }

    void testMenusCloseWhenDismissRequested() {
        ZaloClient client;
        ThemeManager themeMgr;
        QQmlEngine engine;
        engine.addImportPath(QStringLiteral("qrc:/"));
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        const QByteArray qml =
            "import QtQuick\n"
            "import QtQuick\n"
            "import Zalos\n"
            "Window {\n"
            "    width: 400\n"
            "    height: 300\n"
            "    visible: true\n"
            "    function dismiss(): void { UiWindow.dismissMenusRequested(); }\n"
            "    ZPopupMenu {\n"
            "        objectName: 'dismissMenu'\n"
            "        contentItem: Item { implicitWidth: 120; implicitHeight: 40 }\n"
            "    }\n"
            "    ZPopup {\n"
            "        objectName: 'dismissPopup'\n"
            "        contentItem: Item { implicitWidth: 120; implicitHeight: 40 }\n"
            "    }\n"
            "    ZPopup {\n"
            "        objectName: 'keepModal'\n"
            "        modal: true\n"
            "        contentItem: Item { implicitWidth: 120; implicitHeight: 40 }\n"
            "    }\n"
            "}\n";
        QQmlComponent comp(&engine);
        comp.setData(qml, QUrl(QStringLiteral("qrc:/Zalos/TestMenuDismiss.qml")));
        std::unique_ptr<QObject> root(comp.create());
        QVERIFY2(root != nullptr, qPrintable(comp.errorString()));
        QObject* menu = root->findChild<QObject*>(QStringLiteral("dismissMenu"));
        QVERIFY(menu != nullptr);
        QObject* popup = root->findChild<QObject*>(QStringLiteral("dismissPopup"));
        QObject* modal = root->findChild<QObject*>(QStringLiteral("keepModal"));
        QVERIFY(popup != nullptr && modal != nullptr);
        for (QObject* p : {menu, popup, modal}) QMetaObject::invokeMethod(p, "open");
        QTRY_VERIFY(menu->property("opened").toBool() && popup->property("opened").toBool()
                    && modal->property("opened").toBool());
        QMetaObject::invokeMethod(root.get(), "dismiss");
        QTRY_VERIFY(!menu->property("visible").toBool() && !popup->property("visible").toBool());
        QVERIFY(modal->property("visible").toBool());
    }

    void testModalScrimBlocksHoverBehindIt() {
        ZaloClient client;
        ThemeManager themeMgr;
        QQmlEngine engine;
        engine.addImportPath(QStringLiteral("qrc:/"));
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        const QByteArray qml =
            "import QtQuick\n"
            "import Zalos\n"
            "Window {\n"
            "    width: 300\n"
            "    height: 200\n"
            "    visible: true\n"
            "    property bool behindHovered: behindHover.hovered\n"
            "    property alias scrimShown: scrim.visible\n"
            "    property int behindClicks: 0\n"
            "    property int dismissals: 0\n"
            "    Rectangle { anchors.fill: parent; HoverHandler { id: behindHover } }\n"
            "    MouseArea { anchors.fill: parent; acceptedButtons: Qt.RightButton; onClicked: behindClicks++ }\n"
            "    ZModalScrim { id: scrim; visible: false; onDismissed: dismissals++ }\n"
            "}\n";
        QQmlComponent comp(&engine);
        comp.setData(qml, QUrl(QStringLiteral("qrc:/Zalos/TestScrimHover.qml")));
        std::unique_ptr<QObject> root(comp.create());
        QVERIFY2(root != nullptr, qPrintable(comp.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.get());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::mouseMove(window, QPoint(100, 100));
        QTRY_VERIFY(root->property("behindHovered").toBool());
        QTest::mouseMove(window, QPoint(10, 10));
        root->setProperty("scrimShown", true);
        QTest::mouseMove(window, QPoint(120, 110));
        QTest::qWait(50);
        QVERIFY(!root->property("behindHovered").toBool());
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, QPoint(120, 110));
        QCOMPARE(root->property("behindClicks").toInt(), 0);
        QCOMPARE(root->property("dismissals").toInt(), 0);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(120, 110));
        QCOMPARE(root->property("dismissals").toInt(), 1);
    }

    void testMenuAtAPointStaysInsideItsArea() {
        const QSizeF area(400, 300);
        const QSizeF menu(120, 90);
        const auto at = [&](qreal x, qreal y) { return PopupPlacement::pointInArea({x, y}, menu, area); };
        QCOMPARE(at(100, 80), QPointF(100, 80));
        QCOMPARE(at(272, 202), QPointF(272, 202));
        QCOMPARE(at(273, 203), QPointF(153, 113));
        QCOMPARE(at(399, 299), QPointF(272, 202));
        QCOMPARE(at(-40, -5), QPointF(8, 8));
        QCOMPARE(at(3, 250), QPointF(8, 160));
        QCOMPARE(at(390, 2), QPointF(270, 8));
        QCOMPARE(PopupPlacement::pointInArea({200, 150}, {500, 400}, area), QPointF(8, 8));

        QQuickItem host;
        host.setSize(area);
        QQuickItem popup(&host);
        popup.setSize(QSizeF(120, 10));
        popup.setImplicitHeight(90);
        PopupPlacement placement;
        placement.placeAtPoint(&popup, &host, 300, 250);
        QCOMPARE(popup.position(), QPointF(180, 160));
        placement.placeAtPoint(&popup, nullptr, 10, 10);
        placement.placeAtPoint(nullptr, &host, 10, 10);
        QCOMPARE(popup.position(), QPointF(180, 160));
    }

    void testPopupsShareOneFrame() {
        ZaloClient client;
        ThemeManager themeMgr;
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent component(&engine);
        component.setData(R"(import QtQuick
import Zalos
Window {
    width: 400; height: 300; visible: true
    ZPopup { objectName: "plain"; property real wanted: Theme.dp8 }
    ZPopup { objectName: "tinted"; property real wanted: 21; cornerRadius: 21; fillColor: "teal" }
    ZPopupMenu { objectName: "menu"; property real wanted: Theme.dp8 }
    ZPopupMenu { objectName: "roundMenu"; property real wanted: 17; cornerRadius: 17 }
    ZDialog { objectName: "dialog"; property real wanted: Theme.radiusLarge }
    ZConfirmDialog { objectName: "confirm"; property real wanted: Theme.dp12 }
})", QUrl());
        QScopedPointer<QObject> window(component.create());
        QVERIFY2(window, qPrintable(component.errorString()));
        for (const char* name : {"plain", "tinted", "menu", "roundMenu", "dialog", "confirm"}) {
            QObject* popup = window->findChild<QObject*>(QLatin1String(name));
            QVERIFY2(popup != nullptr, name);
            auto* frame = popup->property("background").value<QQuickItem*>();
            QVERIFY2(frame != nullptr, name);
            QCOMPARE(frame->property("radius").toReal(), popup->property("wanted").toReal());
            const QColor fill = QLatin1String(name) == QLatin1String("tinted") ? QColor(QStringLiteral("teal")) : themeMgr.surfaceColor();
            QCOMPARE(frame->property("color").value<QColor>(), fill);
            auto* border = frame->property("border").value<QObject*>();
            QVERIFY2(border != nullptr, name);
            QCOMPARE(border->property("color").value<QColor>(), themeMgr.popupBorderColor());
            QCOMPARE(border->property("width").toReal(), 1.0);
        }
        QObject* plain = window->findChild<QObject*>(QStringLiteral("plain"));
        plain->setProperty("cornerRadius", 5.0);
        QCOMPARE(plain->property("background").value<QQuickItem*>()->property("radius").toReal(), 5.0);
    }

    void testPopupEdgesSnapToDevicePixels() {
        ZaloClient client;
        ThemeManager themeMgr;
        themeMgr.setInterfaceScalePercent(90);
        const auto restoreScale = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        QQmlEngine engine;
        engine.addImportPath(QStringLiteral("qrc:/"));
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        const QByteArray qml =
            "import QtQuick\n"
            "import QtQuick\n"
            "import Zalos\n"
            "Window {\n"
            "    width: 400\n"
            "    height: 300\n"
            "    visible: true\n"
            "    ZPopupMenu {\n"
            "        objectName: 'snapMenu'\n"
            "        x: 10.4\n"
            "        y: 20.6\n"
            "        contentItem: Item { implicitWidth: 150.3; implicitHeight: 61.7 }\n"
            "    }\n"
            "}\n";
        QQmlComponent comp(&engine);
        comp.setData(qml, QUrl(QStringLiteral("qrc:/Zalos/TestPopupSnap.qml")));
        std::unique_ptr<QObject> root(comp.create());
        QVERIFY2(root != nullptr, qPrintable(comp.errorString()));
        QObject* menu = root->findChild<QObject*>(QStringLiteral("snapMenu"));
        QVERIFY(menu != nullptr);
        QMetaObject::invokeMethod(menu, "open");
        QTRY_VERIFY(menu->property("opened").toBool());
        auto* background = menu->property("background").value<QQuickItem*>();
        QVERIFY(background != nullptr);
        const auto fractional = [](qreal v) { return std::abs(v - std::round(v)); };
        QTRY_VERIFY(fractional(background->mapToScene(QPointF(0, 0)).x()) < 0.01);
        const QPointF topLeft = background->mapToScene(QPointF(0, 0));
        const QPointF bottomRight = background->mapToScene(QPointF(background->width(), background->height()));
        QVERIFY2(fractional(topLeft.y()) < 0.01, qPrintable(QString::number(topLeft.y())));
        QVERIFY2(fractional(bottomRight.x()) < 0.01, qPrintable(QString::number(bottomRight.x())));
        QVERIFY2(fractional(bottomRight.y()) < 0.01, qPrintable(QString::number(bottomRight.y())));
        auto* content = menu->property("contentItem").value<QQuickItem*>();
        QVERIFY(content != nullptr);
        const QPointF contentTopLeft = content->mapToScene(QPointF(0, 0));
        QVERIFY2(fractional(contentTopLeft.x()) < 0.01, qPrintable(QString::number(contentTopLeft.x())));
        QVERIFY2(fractional(contentTopLeft.y()) < 0.01, qPrintable(QString::number(contentTopLeft.y())));
        QCOMPARE(menu->property("leftPadding").toReal() + menu->property("rightPadding").toReal(),
                 2.0 * menu->property("padding").toReal());
    }

    void testScaleCrispRenderingAndDialogClamp() {
        ZaloClient client;
        ThemeManager themeMgr;
        themeMgr.setInterfaceScalePercent(90);
        const auto restoreScale = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        QQmlEngine engine;
        prepareEngine(engine);

        const QByteArray qml =
            "import QtQuick\n"
            "import QtQuick\n"
            "import Zalos\n"
            "Window {\n"
            "    id: win\n"
            "    width: 300\n"
            "    height: 420\n"
            "    visible: true\n"
            "    ZIcon {\n"
            "        id: icon\n"
            "        objectName: 'testIcon'\n"
            "        name: 'chat'\n"
            "        size: 20\n"
            "    }\n"
            "    ZAvatar {\n"
            "        id: av\n"
            "        objectName: 'testAvatar'\n"
            "        size: 40\n"
            "        avatarUrl: 'https://example.invalid/a.jpg'\n"
            "        isOnline: true\n"
            "        showStatusDot: true\n"
            "    }\n"
            "    ZRoundedImage {\n"
            "        id: ri\n"
            "        objectName: 'testRounded'\n"
            "        width: 120\n"
            "        height: 80\n"
            "        source: 'https://example.invalid/b.jpg'\n"
            "    }\n"
            "    ZConfirmDialog {\n"
            "        id: dlg\n"
            "        objectName: 'testDlg'\n"
            "        maxWidth: 360\n"
            "        title: 'Fixture'\n"
            "    }\n"
            "}\n";
        QQmlComponent comp(&engine);
        comp.setData(qml, QUrl(QStringLiteral("qrc:/Zalos/TestScaleCrisp.qml")));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
        std::unique_ptr<QObject> root(comp.create());
        QVERIFY(root != nullptr);

        auto* iconItem = root->findChild<IconItem*>(QStringLiteral("testIcon"));
        auto* avItem = root->findChild<AvatarItem*>(QStringLiteral("testAvatar"));
        auto* riItem = root->findChild<QQuickItem*>(QStringLiteral("testRounded"));
        QVERIFY(iconItem && avItem && riItem);
        QVERIFY(!avItem->isLoadSlow());
        QVERIFY(!avItem->showsFallback());
        QCOMPARE(riItem->property("loadSlow").toBool(), false);

        auto findImageBySource = [](QQuickItem* rootItem, const QString& needle) -> QQuickItem* {
            std::function<QQuickItem*(QQuickItem*)> walk = [&](QQuickItem* node) -> QQuickItem* {
                if (!node) return nullptr;
                if (node->inherits("QQuickImage")
                    && node->property("source").toUrl().toString().contains(needle)) {
                    return node;
                }
                for (QQuickItem* ch : node->childItems()) {
                    if (QQuickItem* hit = walk(ch)) return hit;
                }
                return nullptr;
            };
            return walk(rootItem);
        };

        QQuickItem* riImg = findImageBySource(riItem, QStringLiteral("image://media/"));
        QVERIFY(riImg != nullptr);
        QCOMPARE(riItem->property("needsMipmap").toBool(), false);
        QCOMPARE(riImg->property("mipmap").toBool(), false);
        riItem->setWidth(40);
        QCOMPARE(riItem->property("needsMipmap").toBool(), riItem->property("gpu").toBool());
        QCOMPARE(riImg->property("mipmap").toBool(), riItem->property("gpu").toBool());
        riItem->setWidth(120);
        QCOMPARE(iconItem->scaledSize(), 20);
        QCOMPARE(avItem->requestedPixels(), 40);
        QCOMPARE(iconItem->width(), 20.0);
        QCOMPARE(avItem->width(), 40.0);

        themeMgr.setInterfaceScalePercent(115);
        QTRY_COMPARE(iconItem->width(), 25.0);
        QCOMPARE(avItem->width(), 50.0);
        QCOMPARE(iconItem->scaledSize(), 25);
        QCOMPARE(avItem->requestedPixels(), 50);

        themeMgr.setInterfaceScalePercent(100);
        QTRY_COMPARE(iconItem->width(), 22.0);
        QCOMPARE(avItem->width(), 44.0);
        QCOMPARE(iconItem->scaledSize(), 22);
        QCOMPARE(avItem->requestedPixels(), 44);

        themeMgr.setInterfaceScalePercent(75);
        QTRY_COMPARE(iconItem->width(), 17.0);
        QCOMPARE(avItem->width(), 34.0);

        themeMgr.setInterfaceScalePercent(105);
        QTRY_COMPARE(iconItem->width(), 23.0);
        QCOMPARE(avItem->width(), 46.0);

        themeMgr.setInterfaceScalePercent(125);
        QTRY_COMPARE(iconItem->width(), 27.0);
        QCOMPARE(avItem->width(), 54.0);

        themeMgr.setInterfaceScalePercent(115);
        QObject* dlgScaled = root->findChild<QObject*>(QStringLiteral("testDlg"));
        QVERIFY(dlgScaled != nullptr);
        QTRY_VERIFY(dlgScaled->property("width").toReal() <= 276.0);
        QVERIFY(dlgScaled->property("width").toReal() >= 240.0);
        themeMgr.setInterfaceScalePercent(90);
        QTRY_COMPARE(iconItem->width(), 20.0);

        QVERIFY(avItem->statusDotShown());
        QCOMPARE(avItem->statusDotColor(), themeMgr.successColor());
        avItem->setProperty("isOnline", false);
        QVERIFY(!avItem->statusDotShown());
        avItem->setProperty("showOfflineDot", true);
        QVERIFY(avItem->statusDotShown());
        QCOMPARE(avItem->statusDotColor(), themeMgr.inactiveSubtleColor());
        avItem->setProperty("isOnline", true);
        QVERIFY(avItem->statusDotShown());
        QCOMPARE(avItem->statusDotColor(), themeMgr.successColor());

        Zalos::Core::Platform::IconImageProvider iconProvider;
        for (const int px : {14, 17, 40}) {
            QSize outSize;
            const QImage pacImg = iconProvider.requestImage(QStringLiteral("pacman/%1").arg(px), &outSize, QSize());
            QVERIFY(!pacImg.isNull());
            QVERIFY(outSize.width() >= 8 && outSize.height() >= 8);
            int yellowPx = 0;
            int brownPx = 0;
            for (int y = 0; y < pacImg.height(); ++y) {
                for (int x = 0; x < pacImg.width(); ++x) {
                    const QColor c = pacImg.pixelColor(x, y);
                    if (c.alpha() < 128) continue;
                    if (c.red() > 180 && c.green() > 135 && c.blue() < 100) ++yellowPx;
                    else if (c.red() < 140 && c.green() < 90 && c.blue() < 40) ++brownPx;
                }
            }
            QVERIFY2(yellowPx > px, qPrintable(QStringLiteral("icon/pacman/%1 missing yellow").arg(px)));
            QVERIFY2(brownPx > 0, qPrintable(QStringLiteral("icon/pacman/%1 missing eyes").arg(px)));
        }
        for (const int px : {17, 40}) {
            const QImage coolImg = iconProvider.requestImage(QStringLiteral("cool-laugh/%1").arg(px), nullptr, QSize());
            QVERIFY(!coolImg.isNull());
            int yellowPx = 0;
            int lensPx = 0;
            for (int y = 0; y < coolImg.height(); ++y) {
                for (int x = 0; x < coolImg.width(); ++x) {
                    const QColor c = coolImg.pixelColor(x, y);
                    if (c.alpha() < 128) continue;
                    if (c.red() > 180 && c.green() > 135 && c.blue() < 100) ++yellowPx;
                    else if (c.red() < 70 && c.green() < 70 && c.blue() < 80) ++lensPx;
                }
            }
            QVERIFY2(yellowPx > px, qPrintable(QStringLiteral("icon/cool-laugh/%1 missing face").arg(px)));
            QVERIFY2(lensPx > 0, qPrintable(QStringLiteral("icon/cool-laugh/%1 missing sunglasses").arg(px)));
            for (const Zalos::Core::Models::ZaloIconEmoticon& emoticon : Zalos::Core::Models::kZaloIconEmoticons) {
                const QImage art = iconProvider.requestImage(QStringLiteral("%1/%2").arg(emoticon.icon).arg(px), nullptr, QSize());
                int painted = 0;
                for (int y = 0; y < art.height(); ++y) {
                    for (int x = 0; x < art.width(); ++x) painted += art.pixelColor(x, y).alpha() > 128 ? 1 : 0;
                }
                QVERIFY2(painted > art.width() * art.height() / 2, emoticon.code);
            }
        }

        for (const QSize& dotTarget : {QSize(14, 14), QSize(19, 19)}) {
            QSize outSize;
            const QImage dotImg = iconProvider.requestImage(
                QStringLiteral("dot/%2322262B/%236ACD8B/733"), &outSize, dotTarget);
            QCOMPARE(outSize, dotTarget);
            QVERIFY(dotImg.pixelColor(dotTarget.width() / 2, dotTarget.height() / 2).green() > 150);
            for (int y = 0; y < dotImg.height(); ++y) {
                for (int x = 0; x < dotImg.width(); ++x) {
                    const QRgb a = dotImg.pixel(x, y);
                    const QRgb b = dotImg.pixel(dotImg.width() - 1 - x, y);
                    const QRgb c = dotImg.pixel(x, dotImg.height() - 1 - y);
                    QVERIFY(qAbs(qRed(a) - qRed(b)) <= 2 && qAbs(qGreen(a) - qGreen(b)) <= 2
                            && qAbs(qBlue(a) - qBlue(b)) <= 2 && qAbs(qAlpha(a) - qAlpha(b)) <= 2);
                    QVERIFY(qAbs(qRed(a) - qRed(c)) <= 2 && qAbs(qGreen(a) - qGreen(c)) <= 2
                            && qAbs(qBlue(a) - qBlue(c)) <= 2 && qAbs(qAlpha(a) - qAlpha(c)) <= 2);
                }
            }
        }

        for (const QSize& hueTarget : {QSize(26, 26), QSize(220, 14)}) {
            QSize outSize;
            const QImage hueImg = iconProvider.requestImage(QStringLiteral("hue"), &outSize, hueTarget);
            QCOMPARE(outSize, hueTarget);
            QCOMPARE(hueImg.pixelColor(0, 0).alpha(), 0);
            QCOMPARE(hueImg.pixelColor(hueTarget.width() / 2, hueTarget.height() / 2).alpha(), 255);
            int softEdgePixels = 0;
            for (int y = 0; y < hueImg.height(); ++y) {
                for (int x = 0; x < hueImg.width(); ++x) {
                    const int alpha = qAlpha(hueImg.pixel(x, y));
                    if (alpha > 0 && alpha < 255) ++softEdgePixels;
                }
            }
            QVERIFY(softEdgePixels >= hueTarget.height());
        }

        QSvgRenderer pacmanSvg(QStringLiteral(":/Zalos/assets/emoticons/pacman.svg"));
        QVERIFY(pacmanSvg.isValid());
        for (const int px : {18, 44, 66}) {
            QImage rendered(px, px, QImage::Format_ARGB32_Premultiplied);
            rendered.fill(Qt::transparent);
            {
                QPainter p(&rendered);
                pacmanSvg.render(&p, QRectF(0, 0, px, px));
            }
            int yellowPx = 0;
            int brownPx = 0;
            for (int y = 0; y < px; ++y) {
                for (int x = 0; x < px; ++x) {
                    const QColor c = rendered.pixelColor(x, y);
                    if (c.alpha() < 128) continue;
                    if (c.red() > 180 && c.green() > 140 && c.blue() < 100) ++yellowPx;
                    else if (c.red() < 140 && c.green() < 90 && c.blue() < 40) ++brownPx;
                }
            }
            QVERIFY2(yellowPx > px, qPrintable(QStringLiteral("pacman.svg missing yellow body at %1px").arg(px)));
            QVERIFY2(brownPx > 0, qPrintable(QStringLiteral("pacman.svg missing brown eyes at %1px").arg(px)));
        }

        const QString emojiFamily = Zalos::Core::Platform::ThemeManager::registerEmojiFallbackFont();
        QVERIFY(!emojiFamily.isEmpty());
        auto measureEmojiHeight = [&](int px, qreal dpr) -> int {
            QFont ef(emojiFamily);
            ef.setPixelSize(px);
            QImage img(int(140 * dpr), int(140 * dpr), QImage::Format_ARGB32_Premultiplied);
            img.setDevicePixelRatio(dpr);
            img.fill(Qt::transparent);
            {
                QPainter p(&img);
                p.setFont(ef);
                p.drawText(10, 100, QString::fromUtf8("😄"));
            }
            int minY = img.height();
            int maxY = -1;
            for (int y = 0; y < img.height(); ++y) {
                const QRgb* row = reinterpret_cast<const QRgb*>(img.constScanLine(y));
                for (int x = 0; x < img.width(); ++x) {
                    if (qAlpha(row[x]) > 5) {
                        minY = qMin(minY, y);
                        maxY = qMax(maxY, y);
                    }
                }
            }
            return maxY >= minY ? (maxY - minY + 1) : 0;
        };
        for (const int px : {16, 19, 23, 32, 36, 44}) {
            const int h10 = measureEmojiHeight(px, 1.0);
            const int h15 = measureEmojiHeight(px, 1.5);
            QVERIFY2(h15 > h10, qPrintable(QStringLiteral("Emoji px=%1 did not scale at 1.5x (%2 -> %3)")
                                               .arg(px).arg(h10).arg(h15)));
        }

        QObject* dlg = root->findChild<QObject*>(QStringLiteral("testDlg"));
        QVERIFY(dlg != nullptr);
        QVERIFY(dlg->property("width").toReal() <= 276.0);
        QVERIFY(dlg->property("width").toReal() >= 240.0);
    }

    void testOwnEmoticonsMatchEmojiSize() {
        Zalos::Core::Platform::ThemeManager::registerEmojiFallbackFont();
        QQmlEngine engine;
        engine.addImageProvider(QStringLiteral("icon"), new Zalos::Core::Platform::IconImageProvider);
        QQmlComponent component(&engine);
        component.setData("import QtQuick\n"
                          "Window { width: 420; height: 90; color: '#232152'; property alias html: label.text;"
                          " property alias textPx: label.font.pixelSize; property alias family: label.font.family\n"
                          "  Text { id: label; x: 10; y: 10; textFormat: Text.RichText;"
                          " color: 'white'; renderType: Text.NativeRendering } }", QUrl());
        std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(object.get());
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->setProperty("family", Zalos::Core::Platform::ThemeManager::fallbackUiFamily());
        struct Case {
            QString html;
            int textPx;
            int faces;
        };
        QVector<Case> cases;
        for (const qreal scale : {0.8, 1.0, 1.2, 1.5}) {
            cases.append({MessageModel::linkify(QStringLiteral(":d :v :| :)) :o :+ :( --b"), scale), qRound(14 * scale), 8});
            MessageModel jumbo;
            jumbo.setUiScale(scale);
            jumbo.loadConversation(QStringLiteral("fixture"));
            MessageItem item;
            item.id = QStringLiteral("1");
            item.text = QStringLiteral(":d :v :))");
            item.ts = 1700000000000LL;
            jumbo.mergeMessages(QStringLiteral("fixture"), {item});
            const QModelIndex row = jumbo.index(0);
            cases.append({jumbo.data(row, MessageModel::RichTextRole).toString(),
                          jumbo.data(row, MessageModel::JumboEmojiSizeRole).toInt(), 3});
        }
        for (const Case& sample : std::as_const(cases)) {
            window->setProperty("textPx", sample.textPx);
            window->setProperty("html", sample.html);
            QTest::qWait(100);
            const QImage shot = window->grabWindow();
            QVector<QRect> faces;
            bool inside = false;
            for (int x = 0; x < shot.width(); ++x) {
                int top = -1;
                int bottom = -1;
                for (int y = 0; y < shot.height(); ++y) {
                    const QColor c = shot.pixelColor(x, y);
                    if (c.red() < 200 || c.green() < 150 || c.blue() > 130) continue;
                    if (top < 0) top = y;
                    bottom = y;
                }
                if (top < 0) {
                    inside = false;
                    continue;
                }
                const QRect column(QPoint(x, top), QPoint(x, bottom));
                if (inside) faces.last() = faces.last().united(column);
                else faces.append(column);
                inside = true;
            }
            QCOMPARE(faces.size(), sample.faces);
            for (const QRect& face : std::as_const(faces)) {
                const QString detail = QStringLiteral("text %1 x %2 top %3 height %4, expected top %5 height %6")
                                           .arg(sample.textPx).arg(face.x()).arg(face.top()).arg(face.height())
                                           .arg(faces.first().top()).arg(faces.first().height());
                QVERIFY2(qAbs(face.top() - faces.first().top()) <= 1, qPrintable(detail));
                QVERIFY2(qAbs(face.height() - faces.first().height()) <= 1, qPrintable(detail));
            }
        }
    }

    void testServerSettingsParsing() {
        ZaloClient client;
        QSignalSpy spy(client.serverSettings(), &ServerSettings::serverSettingsChanged);

        const QJsonObject nested{
            {"setting", QJsonObject{
                {"show_online_status", 0},
                {"display_seen_status", false},
                {"receive_message", 2},
                {"accept_stranger_call", 2},
                {"display_on_recommend_friend", "0"},
                {"add_friend_via_phone", "false"},
                {"add_friend_via_qr", 0},
                {"add_friend_via_group", 1},
            }},
            {"setting2", QJsonObject{
                {"add_friend_via_qr", 1},
            }},
        };
        client.serverSettings()->applyServerSettings(nested);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(client.serverSettings()->showOnlineStatus(), false);
        QCOMPARE(client.serverSettings()->displaySeenStatus(), false);
        QCOMPARE(client.serverSettings()->receiveStrangerMessage(), false);
        QCOMPARE(client.serverSettings()->acceptStrangerCall(), false);
        QCOMPARE(client.serverSettings()->displayOnRecommendFriend(), false);
        QCOMPARE(client.serverSettings()->addFriendViaPhone(), false);
        QCOMPARE(client.serverSettings()->addFriendViaQr(), false);
        QCOMPARE(client.serverSettings()->addFriendViaGroup(), true);

        client.serverSettings()->applyServerSettings(QJsonObject{{"setting", QJsonObject{{"accept_stranger_call", 4}}}});
        QCOMPARE(client.serverSettings()->acceptStrangerCall(), true);
        client.serverSettings()->applyServerSettings(QJsonObject{{"setting", QJsonObject{{"accept_stranger_call", 3}}}});
        QCOMPARE(client.serverSettings()->acceptStrangerCall(), true);
        client.serverSettings()->applyServerSettings(QJsonObject{{"setting", QJsonObject{{"accept_stranger_call", 0}}}});
        QCOMPARE(client.serverSettings()->acceptStrangerCall(), false);

        client.serverSettings()->applyServerSettings(QJsonObject{
            {"setting", QStringLiteral("{\"show_online_status\":1,\"receive_message\":\"1\"}")}
        });
        QCOMPARE(client.serverSettings()->showOnlineStatus(), true);
        QCOMPARE(client.serverSettings()->receiveStrangerMessage(), true);

        client.serverSettings()->applyServerSettings(QJsonObject{{"display_seen_status", true}});
        QCOMPARE(client.serverSettings()->displaySeenStatus(), true);

        QNetworkAccessManager nam;
        SessionCookieJar jar;
        ZaloSession session(&nam, &jar);
        session.setLoginInfoForTesting(QJsonObject{
            {"zpw_service_map_v3", QJsonObject{
                {"chat", QJsonArray{QStringLiteral("https://tt-chat3-wpa.chat.zalo.me")}},
            }}
        });
        QCOMPARE(session.serviceUrls(QStringLiteral("settings")),
                 QStringList{QStringLiteral("https://wpa.chat.zalo.me")});
    }

    void testCustomWindowFrameIsOptIn() {
        const bool saved = WindowFrame::customFrameEnabled();
        for (const bool custom : {false, true}) {
            WindowFrame::setCustomFrameEnabled(custom);
            ZaloClient client;
            ThemeManager themeMgr;
            themeMgr.setInterfaceScalePercent(90);
            const auto restoreScale = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
            SystemTrayController trayCtrl;
            QCOMPARE(client.settings()->customWindowFrameActive(), custom);
            client.setLoggedInForTesting(true);
            client.setMyUidForTesting(QStringLiteral("u-me"));
            QQmlApplicationEngine engine;
            auto* window = openMainWindow(engine, QSize(900, 640));
            QVERIFY(window != nullptr);
            QTest::qWait(200);
            QCOMPARE(bool(window->flags() & Qt::FramelessWindowHint), custom);
            QQuickItem* titleBar = findVisible(window->contentItem(), QStringLiteral("windowTitleBar"));
            QCOMPARE(titleBar != nullptr, custom);
            QCOMPARE(findVisible(window->contentItem(), QStringLiteral("windowResizeFrame")) != nullptr, custom);
            if (custom) {
                QCOMPARE(titleBar->height(), 36.0);
                auto* appContent = window->findChild<QQuickItem*>(QStringLiteral("mainShellLoader"));
                if (!appContent || !appContent->isVisible()) appContent = window->findChild<QQuickItem*>(QStringLiteral("loginLoader"));
                QVERIFY(appContent != nullptr);
                QVERIFY(appContent->mapToScene(QPointF(0, 0)).y() >= 36.0);
                for (const QString& name : {QStringLiteral("titleBarMinimize"), QStringLiteral("titleBarMaximize"), QStringLiteral("titleBarClose")}) {
                    QQuickItem* button = findVisible(titleBar, name);
                    QVERIFY2(button, qPrintable(name));
                    QCOMPARE(button->width(), 24.0);
                    QCOMPARE(button->height(), 24.0);
                }
                QQuickItem* icon = findVisible(titleBar, QStringLiteral("windowTitleIcon"));
                QVERIFY(icon != nullptr);
                QCOMPARE(icon->x(), 10.0);
                QQuickItem* title = findVisible(titleBar, QStringLiteral("windowTitleText"));
                QVERIFY(title != nullptr);
                QVERIFY(qAbs(title->x() + title->width() / 2 - titleBar->width() / 2) <= 1.0);
                QVERIFY(title != nullptr);
                QCOMPARE(title->property("font").value<QFont>().pixelSize(), Zalos::Core::Paint::ScenePaint::textPx(Zalos::Core::Platform::TextRole::Body));
                const int savedMode = themeMgr.themeMode();
                for (const int mode : {0, 1}) {
                    themeMgr.setThemeMode(mode);
                    QTest::qWait(150);
                    window->grabWindow().save(mode == 0 ? QStringLiteral(ZALOS_BUILD_DIR "/ui_custom_frame_light.png")
                                                        : QStringLiteral(ZALOS_BUILD_DIR "/ui_custom_frame_dark.png"));
                }
                themeMgr.setThemeMode(savedMode);
            }
        }
        WindowFrame::setCustomFrameEnabled(saved);
    }

    void testGtkSettingsParsing() {
        using Zalos::Core::Platform::ThemeManager;
        QVERIFY(ThemeManager::isGtkDesktop(QStringLiteral("GNOME")));
        QVERIFY(ThemeManager::isGtkDesktop(QStringLiteral("ubuntu:GNOME")));
        QVERIFY(ThemeManager::isGtkDesktop(QStringLiteral("XFCE")));
        QVERIFY(ThemeManager::isGtkDesktop(QStringLiteral("X-Cinnamon")));
        QVERIFY(ThemeManager::isGtkDesktop(QStringLiteral("MATE")));
        QVERIFY(ThemeManager::isGtkDesktop(QStringLiteral("Budgie:GNOME")));
        QVERIFY(ThemeManager::isGtkDesktop(QStringLiteral("Pantheon")));
        QVERIFY(!ThemeManager::isGtkDesktop(QStringLiteral("KDE")));
        QVERIFY(!ThemeManager::isGtkDesktop(QString()));

        const QByteArray ini =
            "[Settings]\n"
            "gtk-decoration-layout = 'appmenu:close'\n";
        QCOMPARE(ThemeManager::gtkDecorationLayoutFromSettingsIni(ini), QStringLiteral("appmenu:close"));
        ThemeManager tm;
        tm.setThemeMode(ThemeManager::SystemTheme);
        tm.setGtkEnvironmentForTesting(true);
        for (const bool dark : {false, true}) {
            tm.setDarkMode(dark);
            QVERIFY(ThemeManager::contrastRatio(tm.textColor(), tm.surfaceColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.secondaryTextColor(), tm.surfaceColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.placeholderColor(), tm.surfaceColor()) >= 4.5);
            QVERIFY(ThemeManager::contrastRatio(tm.inactiveSubtleColor(), tm.surfaceColor()) >= 3.0);
            QVERIFY(tm.surfaceColor() != tm.chatBackgroundColor());
            QVERIFY(tm.chatBubbleTheir() != tm.chatBackgroundColor());
            QVERIFY(tm.linkColor() != QColor(QStringLiteral("#0000ff")));
            QVERIFY(tm.uiLinkColor() != QColor(QStringLiteral("#0000ff")));
        }
        tm.setDarkMode(true);
        QCOMPARE(tm.chatBackgroundColor(), QColor(QStringLiteral("#1D1D20")));
        QVERIFY(ThemeManager::oklabLightness(tm.surfaceColor()) - ThemeManager::oklabLightness(tm.chatBackgroundColor()) >= 0.05);
        tm.setDarkMode(false);
        QCOMPARE(tm.surfaceColor(), QColor(QStringLiteral("#FAFAFB")));

        QVERIFY(tm.linkColor() != QColor(QStringLiteral("#0000ff")));
        QVERIFY(tm.uiLinkColor() != QColor(QStringLiteral("#0000ff")));
        QCOMPARE(tm.cardBackgroundColor(), QColor(QStringLiteral("#FFFFFF")));
        tm.setDarkMode(true);
        QCOMPARE(tm.cardBackgroundColor(), QColor(QStringLiteral("#333337")));
        tm.setDarkMode(false);
        QVERIFY(ThemeManager::oklabLightness(tm.inactiveDisabledColor()) > 0.15);
        QVERIFY(ThemeManager::contrastRatio(tm.textColor(), tm.surfaceColor()) >= 4.5);
        QVERIFY(ThemeManager::contrastRatio(tm.secondaryTextColor(), tm.surfaceColor()) >= 4.5);
        QVERIFY(ThemeManager::contrastRatio(tm.placeholderColor(), tm.surfaceColor()) >= 4.5);
        QVERIFY(ThemeManager::contrastRatio(tm.inactiveSubtleColor(), tm.surfaceColor()) >= 3.0);

    }

    void testWindowFrameDecorationAndButtonLayout() {
        using Zalos::Core::Platform::ThemeManager;
        QCOMPARE(WindowFrame::waylandDecorationFor("", true, QStringLiteral("ubuntu:GNOME"), true, false),
                 QByteArray("adwaita"));
        QCOMPARE(WindowFrame::waylandDecorationFor("bradient", true, QStringLiteral("GNOME"), true, false),
                 QByteArray("bradient"));
        QCOMPARE(WindowFrame::waylandDecorationFor("", true, QStringLiteral("KDE"), true, false),
                 QByteArray());
        QCOMPARE(WindowFrame::waylandDecorationFor("", false, QStringLiteral("GNOME"), true, false),
                 QByteArray());
        QCOMPARE(WindowFrame::waylandDecorationFor("", true, QStringLiteral("GNOME"), false, false),
                 QByteArray());
        QCOMPARE(WindowFrame::waylandDecorationFor("", true, QStringLiteral("GNOME"), true, true),
                 QByteArray());

        const auto gnomeDefault = ThemeManager::parseWindowButtonLayout(QStringLiteral("appmenu:close"));
        QVERIFY(gnomeDefault.left.isEmpty());
        QCOMPARE(gnomeDefault.right, QStringList({QStringLiteral("close")}));

        const auto leftAll = ThemeManager::parseWindowButtonLayout(QStringLiteral("close,minimize,maximize:"));
        QCOMPARE(leftAll.left, QStringList({QStringLiteral("close"), QStringLiteral("minimize"), QStringLiteral("maximize")}));
        QVERIFY(leftAll.right.isEmpty());

        const auto dupes = ThemeManager::parseWindowButtonLayout(QStringLiteral("close,close:minimize,close"));
        QCOMPARE(dupes.left, QStringList({QStringLiteral("close")}));
        QCOMPARE(dupes.right, QStringList({QStringLiteral("minimize")}));

        const auto fallback = ThemeManager::parseWindowButtonLayout(QStringLiteral("appmenu:"));
        QVERIFY(fallback.left.isEmpty());
        QCOMPARE(fallback.right, QStringList({QStringLiteral("minimize"), QStringLiteral("maximize"), QStringLiteral("close")}));

        const bool savedFrame = WindowFrame::customFrameEnabled();
        WindowFrame::setCustomFrameEnabled(true);
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QQmlApplicationEngine engine;
        prepareEngine(engine);
        engine.addImageProvider("screenshot", new Zalos::Core::Platform::ScreenshotPreviewProvider);
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(900, 640);
        QTest::qWait(150);

        QQuickItem* titleBar = findVisible(window->contentItem(), QStringLiteral("windowTitleBar"));
        QVERIFY(titleBar != nullptr);

        themeMgr.setWindowButtonLayoutForTesting(QStringLiteral(":close"));
        QTest::qWait(80);
        QVERIFY(findVisible(titleBar, QStringLiteral("titleBarClose")) != nullptr);
        QVERIFY(findVisible(titleBar, QStringLiteral("titleBarMinimize")) == nullptr);
        QVERIFY(findVisible(titleBar, QStringLiteral("titleBarMaximize")) == nullptr);

        themeMgr.setWindowButtonLayoutForTesting(QStringLiteral("close,minimize,maximize:"));
        QTest::qWait(80);
        QQuickItem* title = findVisible(titleBar, QStringLiteral("windowTitleText"));
        QQuickItem* icon = findVisible(titleBar, QStringLiteral("windowTitleIcon"));
        QQuickItem* closeBtn = findVisible(titleBar, QStringLiteral("titleBarClose"));
        QVERIFY(title && icon && closeBtn);
        QVERIFY(closeBtn->mapToItem(titleBar, QPointF(0, 0)).x() < title->x());
        QVERIFY(icon->x() > title->x());

        WindowFrame::setCustomFrameEnabled(savedFrame);
    }

    void testLayoutsStayInsideWithWideFont() {
        const QString key = QStringLiteral("appearance/fontFamily");
        QSettings settings;
        const QVariant previous = settings.value(key);
        settings.setValue(key, QStringLiteral("DejaVu Sans"));
        QScopeGuard restore([&settings, key, previous]() {
            if (previous.isValid()) settings.setValue(key, previous);
            else settings.remove(key);
        });

        ThemeManager probe;
        QCOMPARE(probe.systemFontFamily(), QStringLiteral("DejaVu Sans"));

        auditTextFit({QSize(480, 800), QSize(360, 640), QSize(360, 420)});
        testChatHeaderStaysInsideBarAcrossRepeatedZoom();
        testSidebarTabsAndFiltersFitAtLowZoom();
        testTypeFilterMenuRowsFitWithoutElision();
    }

    void testChatHeaderStaysInsideBarAcrossRepeatedZoom() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(90);
        const auto restoreScale = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QJsonArray members;
        for (int i = 1; i <= 9; ++i) {
            const QString uid = QStringLiteral("u-hdr%1").arg(i);
            client.setUserForTesting(uid, QStringLiteral("Fixture Member %1").arg(i), QString());
            members.append(uid + QStringLiteral("_0"));
        }
        client.applyGroupInfoForTesting(QJsonObject{{"g-hdr", QJsonObject{
            {"name", QStringLiteral("Fixture Header Group")},
            {"totalMember", 9}, {"memVerList", members}, {"creatorId", "u-me"}}}});
        client.selectConversation(QStringLiteral("g-hdr"), QStringLiteral("Fixture Header Group"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 1040, 1000);

        QQuickItem* bar = nullptr;
        QQuickItem* avatar = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT(([&]() {
            bar = window->findChild<QQuickItem*>(QStringLiteral("chatHeaderBar"));
            avatar = window->findChild<QQuickItem*>(QStringLiteral("chatHeaderAvatar"));
            return bar != nullptr && avatar != nullptr && bar->isVisible();
        }()), 2000);

        QStringList report;
        const QList<int> sequence{100, 110, 125, 150, 125, 110, 100, 90, 75, 90, 100, 150, 75, 100};
        for (const int pct : sequence) {
            themeMgr.setInterfaceScalePercent(pct);
            QTest::qWait(120);
            const qreal barH = bar->height();
            const QString where = QStringLiteral("scale=%1 bar=%2").arg(pct).arg(barH);
            const QRectF avatarRect(avatar->mapToItem(bar, QPointF(0, 0)), QSizeF(avatar->width(), avatar->height()));
            if (avatarRect.top() < -0.5 || avatarRect.bottom() > barH + 0.5)
                report << QStringLiteral("%1 avatar %2..%3").arg(where).arg(avatarRect.top()).arg(avatarRect.bottom());
            std::function<void(QQuickItem*)> visit = [&](QQuickItem* item) {
                if (!item->isVisible()) return;
                if (item->inherits("QQuickText") && !item->property("text").toString().isEmpty()) {
                    const QRectF r(item->mapToItem(bar, QPointF(0, 0)), QSizeF(item->width(), item->height()));
                    if (r.top() < -0.5 || r.bottom() > barH + 0.5)
                        report << QStringLiteral("%1 text '%2' %3..%4").arg(where, item->property("text").toString().left(30))
                                      .arg(r.top()).arg(r.bottom());
                }
                for (QQuickItem* child : item->childItems()) visit(child);
            };
            visit(bar);
        }
        themeMgr.setInterfaceScalePercent(100);
        QVERIFY2(report.isEmpty(), qPrintable(report.join(QLatin1Char('\n'))));
    }

    void testSidebarTabsAndFiltersFitAtLowZoom() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 1040, 1000);

        std::function<QQuickItem*(QQuickItem*, const std::function<bool(QQuickItem*)>&)> findFirst =
            [&](QQuickItem* node, const std::function<bool(QQuickItem*)>& pred) -> QQuickItem* {
                if (!node) return nullptr;
                if (pred(node)) return node;
                for (QQuickItem* child : node->childItems())
                    if (QQuickItem* hit = findFirst(child, pred)) return hit;
                return nullptr;
            };
        const QStringList titles{QStringLiteral("Ưu tiên"), QStringLiteral("Chưa đọc"), QStringLiteral("Khác"), QStringLiteral("Nhắn tôi")};
        const QStringList englishTitles{QStringLiteral("Priority"), QStringLiteral("Unread"), QStringLiteral("Other"), QStringLiteral("Direct")};

        QStringList report;
        for (const int pct : {75, 90, 100, 110, 125, 150}) {
            themeMgr.setInterfaceScalePercent(pct);
            QTest::qWait(150);
            const QString where = QStringLiteral("scale=%1").arg(pct);
            auto* labelBtn = window->findChild<QQuickItem*>(QStringLiteral("labelFilterButton"));
            auto* typeBtn = window->findChild<QQuickItem*>(QStringLiteral("typeFilterButton"));
            if (!labelBtn || !typeBtn) {
                report << where + QStringLiteral(" filter buttons missing");
                continue;
            }
            QQuickItem* strip = nullptr;
            double firstFontPx = 0;
            for (int i = 0; i < titles.size(); ++i) {
                const QString& title = titles.at(i);
                QQuickItem* tab = findFirst(window->contentItem(), [&](QQuickItem* n) {
                    if (!n->isVisible()) return false;
                    const QString t = n->property("title").toString();
                    return t == title || t == englishTitles.at(i);
                });
                if (!tab) {
                    report << QStringLiteral("%1 tab '%2' missing").arg(where, title);
                    continue;
                }
                QQuickItem* p = tab->parentItem();
                while (p && !p->property("contentWidth").isValid()) p = p->parentItem();
                if (!strip) strip = p;
                if (p != strip) report << QStringLiteral("%1 tab '%2' not in tab strip").arg(where, title);
                const double fontPx = tab->property("fontPx").toDouble();
                if (i == 0) firstFontPx = fontPx;
                else if (qAbs(fontPx - firstFontPx) > 0.01)
                    report << QStringLiteral("%1 tab '%2' font %3 differs from %4").arg(where, title).arg(fontPx).arg(firstFontPx);
            }

            const QRectF labelRect(labelBtn->mapToItem(typeBtn->parentItem(), QPointF(0, 0)), QSizeF(labelBtn->width(), labelBtn->height()));
            const QRectF typeRect(typeBtn->mapToItem(typeBtn->parentItem(), QPointF(0, 0)), QSizeF(typeBtn->width(), typeBtn->height()));
            if (typeRect.right() > typeBtn->parentItem()->width() + 0.5 || typeRect.left() < -0.5)
                report << QStringLiteral("%1 type filter %2..%3 outside row").arg(where).arg(typeRect.left()).arg(typeRect.right());
            if (labelRect.left() < -0.5 || labelRect.right() > typeRect.left() + 0.5)
                report << QStringLiteral("%1 label filter %2..%3 overlaps type filter %4")
                              .arg(where).arg(labelRect.left()).arg(labelRect.right()).arg(typeRect.left());
            if (strip) {
                const QPointF stripOrigin = strip->mapToItem(typeBtn->parentItem(), QPointF(0, 0));
                const QRectF stripRect(stripOrigin, QSizeF(strip->width(), strip->height()));
                const bool sameRow = labelRect.top() < stripRect.bottom() && labelRect.bottom() > stripRect.top()
                                     && typeRect.top() < stripRect.bottom() && typeRect.bottom() > stripRect.top();
                if (!sameRow)
                    report << QStringLiteral("%1 filter buttons wrapped below the tab strip").arg(where);
                if (stripRect.right() > labelRect.left() + 0.5)
                    report << QStringLiteral("%1 tab strip right %2 overlaps label filter %3")
                                  .arg(where).arg(stripRect.right()).arg(labelRect.left());
            }
        }
        themeMgr.setInterfaceScalePercent(100);
        QVERIFY2(report.isEmpty(), qPrintable(report.join(QLatin1Char('\n'))));
    }

    void testHoverMenusKeepContentWhenPointerEnters() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.labels()->applyServer(QJsonObject{{"version", 1}, {"labelData", QJsonArray{
            QJsonObject{{"id", 1}, {"text", "Công việc"}, {"color", "#D91B1B"}, {"offset", 0}, {"conversations", QJsonArray{}}}}}});
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 1040, 1000);
        client.selectConversation("u-gallery", "Fixture Gallery", "");
        QTest::qWait(150);

        std::function<QQuickItem*(QQuickItem*, const QString&)> itemNamed = [&](QQuickItem* item, const QString& name) -> QQuickItem* {
            if (!item) return nullptr;
            if (item->objectName() == name && item->isVisible()) return item;
            for (QQuickItem* c : item->childItems()) {
                if (QQuickItem* f = itemNamed(c, name)) return f;
            }
            return nullptr;
        };
        std::function<QQuickItem*(QQuickItem*)> firstRow = [&](QQuickItem* item) -> QQuickItem* {
            if (!item) return nullptr;
            if (item->property("label").isValid() && item->isVisible() && item->width() > 0 && item->height() > 0) return item;
            for (QQuickItem* c : item->childItems()) {
                if (QQuickItem* f = firstRow(c)) return f;
            }
            return nullptr;
        };
        auto centerOf = [&](QQuickItem* item) {
            return item->mapToScene(QPointF(item->width() / 2.0, item->height() / 2.0)).toPoint();
        };
        auto moveInto = [&](QQuickItem* from, QQuickItem* to) {
            const QPointF a = from->mapToScene(QPointF(from->width() / 2.0, from->height() / 2.0));
            const QPointF b = to->mapToScene(QPointF(to->width() / 2.0, to->height() / 2.0));
            const int steps = 20;
            for (int i = 1; i <= steps; ++i) {
                QTest::mouseMove(window, (a + (b - a) * i / steps).toPoint());
                QTest::qWait(12);
            }
        };

        struct Case { QString trigger; QString menu; };
        const QList<Case> cases{
            {QStringLiteral("labelFilterButton"), QStringLiteral("typeFilterMenu")},
            {QStringLiteral("typeFilterButton"), QStringLiteral("typeFilterMenu")},
        };
        for (const Case& c : cases) {
            QTest::mouseMove(window, QPoint(1, 1));
            QTest::qWait(400);
            QQuickItem* trigger = itemNamed(window->contentItem(), c.trigger);
            QVERIFY2(trigger != nullptr, qPrintable(c.trigger));
            QTest::mouseMove(window, centerOf(trigger));
            QObject* menu = nullptr;
            QTRY_VERIFY2_WITH_TIMEOUT((menu = window->findChild<QObject*>(c.menu)) != nullptr, qPrintable(c.menu), 2000);
            QSignalSpy opened(menu, SIGNAL(openedChanged()));
            QTRY_VERIFY2_WITH_TIMEOUT(menu->property("opened").toBool(), qPrintable(c.menu + " did not open on hover"), 2000);
            QQuickItem* row = nullptr;
            QTRY_VERIFY_WITH_TIMEOUT((row = firstRow(qobject_cast<QQuickItem*>(menu->property("contentItem").value<QObject*>()))) != nullptr, 2000);
            QPointer<QQuickItem> rowPtr(row);
            const int openedBefore = opened.count();
            moveInto(trigger, row);
            QTest::qWait(300);
            QVERIFY2(menu->property("opened").toBool(), qPrintable(c.menu + " closed while pointer moved in"));
            QVERIFY2(opened.count() == openedBefore, qPrintable(QStringLiteral("%1 reopened: openedChanged %2 -> %3").arg(c.menu).arg(openedBefore).arg(opened.count())));
            QVERIFY2(rowPtr != nullptr, qPrintable(c.menu + " rows were recreated while pointer moved in"));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centerOf(row));
            QTest::qWait(200);
            QVERIFY2(rowPtr != nullptr, qPrintable(c.menu + " rows were recreated on click"));
            QMetaObject::invokeMethod(menu, "close");
            QTest::qWait(60);
        }
        QTest::mouseMove(window, QPoint(1, 1));
        QTest::qWait(300);
    }

    void testFilterMenuFollowsZoomWhileOpen() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.labels()->applyServer(QJsonObject{{"version", 1}, {"labelData", QJsonArray{
            QJsonObject{{"id", 1}, {"text", "Công việc"}, {"color", "#D91B1B"}, {"offset", 0}, {"conversations", QJsonArray{}}}}}});
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 1040, 1000);
        QTest::qWait(150);

        std::function<QQuickItem*(QQuickItem*, const QString&)> itemNamed = [&](QQuickItem* item, const QString& name) -> QQuickItem* {
            if (!item) return nullptr;
            if (item->objectName() == name && item->isVisible()) return item;
            for (QQuickItem* c : item->childItems()) {
                if (QQuickItem* f = itemNamed(c, name)) return f;
            }
            return nullptr;
        };
        QQuickItem* button = itemNamed(window->contentItem(), QStringLiteral("typeFilterButton"));
        QVERIFY(button != nullptr);
        QVERIFY2(!window->findChild<QObject*>(QStringLiteral("typeFilterMenu")), "the filter menu must be built only when it opens");

        const QPoint center = button->mapToScene(QPointF(button->width() / 2.0, button->height() / 2.0)).toPoint();
        QTest::mouseMove(window, QPoint(1, 1));
        QTest::qWait(300);
        QTest::mouseMove(window, center);
        QObject* menu = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((menu = window->findChild<QObject*>(QStringLiteral("typeFilterMenu"))) != nullptr, 2000);
        QTRY_VERIFY_WITH_TIMEOUT(menu->property("opened").toBool(), 2000);
        QTest::qWait(60);

        for (const int pct : {150, 100, 125}) {
        themeMgr.setInterfaceScalePercent(pct);
        QTest::qWait(300);
        QTest::mouseMove(window, button->mapToScene(QPointF(button->width() / 2.0, button->height() / 2.0)).toPoint());
        QTest::qWait(300);
        QVERIFY2(menu->property("opened").toBool(), "menu closed when zoom changed");

        auto* popup = menu->property("contentItem").value<QQuickItem*>();
        QVERIFY(popup != nullptr);
        const QPointF buttonBottomLeft = button->mapToScene(QPointF(0, button->height()));
        const QPointF buttonBottomRight = button->mapToScene(QPointF(button->width(), button->height()));
        const QPointF contentTopLeft = popup->mapToScene(QPointF(0, 0));
        const double menuLeft = contentTopLeft.x() - menu->property("leftPadding").toDouble();
        const double menuRight = menuLeft + menu->property("width").toDouble();
        const double menuTop = contentTopLeft.y() - menu->property("topPadding").toDouble();
        const double gapTop = menuTop - buttonBottomLeft.y();
        QVERIFY2(gapTop > -1.0 && gapTop < 25.0, qPrintable(QStringLiteral("menu not below button at %1%: gap %2").arg(pct).arg(gapTop)));
        QVERIFY2(qAbs(menuRight - buttonBottomRight.x()) < 2.0, qPrintable(QStringLiteral("menu not right-aligned to button at %1%: menuRight %2 buttonRight %3 menuLeft %4").arg(pct).arg(menuRight).arg(buttonBottomRight.x()).arg(menuLeft)));
        }

        QMetaObject::invokeMethod(menu, "close");
        QTest::qWait(60);
        themeMgr.setInterfaceScalePercent(100);
        QTest::qWait(120);
    }

    void testEmojiSearchPlaceholderStaysInsidePickerAcrossScales() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 1040, 1000);
        client.selectConversation("u-gallery", "Fixture Gallery", "");
        QTest::qWait(150);
        QObject* chatArea = window->findChild<QObject*>("chatArea");
        QVERIFY(chatArea != nullptr);
        const QString placeholder = QStringLiteral("Tìm biểu tượng");

        for (const int pct : {100, 150}) {
            themeMgr.setInterfaceScalePercent(pct);
            QTest::qWait(120);
            QVERIFY(QMetaObject::invokeMethod(chatArea, "openEmojiPicker", Q_ARG(int, 0)));
            QTRY_VERIFY_WITH_TIMEOUT(chatArea->property("emojiPickerOpen").toBool(), 2000);
            QQuickItem* field = nullptr;
            std::function<void(QQuickItem*)> findField = [&](QQuickItem* item) {
                if (field || !item) return;
                const QString ph = item->property("placeholderText").toString();
                if ((ph.startsWith(placeholder) || ph.startsWith(QStringLiteral("Search emoji"))) && item->isVisible()) {
                    field = item;
                    return;
                }
                for (QQuickItem* c : item->childItems()) findField(c);
            };
            QTRY_VERIFY_WITH_TIMEOUT((findField(window->contentItem()), field != nullptr), 2000);
            if (auto* inner = field->property("input").value<QQuickItem*>()) field = inner;
            QQuickItem* picker = field;
            while (picker && !picker->property("tab").isValid()) picker = picker->parentItem();
            QVERIFY(picker != nullptr);
            QQuickItem* text = nullptr;
            for (QQuickItem* c : field->childItems()) {
                const QString ct = c->property("text").toString();
                if (c->inherits("QQuickText") && (ct.startsWith(placeholder) || ct.startsWith(QStringLiteral("Search emoji")))) text = c;
            }
            QVERIFY(text != nullptr);
            const double textRight = text->mapToScene(QPointF(text->width(), 0)).x();
            const double pickerRight = picker->mapToScene(QPointF(picker->width(), 0)).x();
            const double fieldRight = field->mapToScene(QPointF(field->width(), 0)).x();
            QVERIFY2(textRight <= pickerRight + 0.5,
                     qPrintable(QStringLiteral("scale=%1 textRight=%2 pickerRight=%3 textW=%4 fieldW=%5 fieldX=%6 pickerW=%7 pickerX=%8 avail=%9").arg(pct).arg(textRight).arg(pickerRight).arg(text->width()).arg(field->width()).arg(field->mapToScene(QPointF(0,0)).x()).arg(picker->width()).arg(picker->mapToScene(QPointF(0,0)).x()).arg(field->property("availableWidth").toDouble())));
            QVERIFY2(textRight <= fieldRight + 0.5,
                     qPrintable(QStringLiteral("scale=%1 textRight=%2 fieldRight=%3").arg(pct).arg(textRight).arg(fieldRight)));
            chatArea->setProperty("emojiPickerOpen", false);
            QTest::qWait(60);
        }
        themeMgr.setInterfaceScalePercent(100);
    }

    void testLabelFilterMenuFitsLongLabelsAcrossScales() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.labels()->applyServer(QJsonObject{{"version", 1}, {"labelData", QJsonArray{
            QJsonObject{{"id", 1}, {"text", "Nhãn rất dài để kiểm tra menu lọc không bị cắt chữ ở mọi mức zoom"}, {"color", "#D91B1B"}, {"offset", 0}, {"conversations", QJsonArray{}}}}}});

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 1040, 1000);
        QObject* sidebar = window->findChild<QObject*>(QStringLiteral("sidebar"));
        QVERIFY(sidebar != nullptr);

        for (const int pct : {100, 125, 150}) {
            themeMgr.setInterfaceScalePercent(pct);
            QTest::qWait(120);
            QVERIFY(QMetaObject::invokeMethod(sidebar, "openFilterMenu", Q_ARG(QString, QStringLiteral("label"))));
            QObject* menuObj = window->findChild<QObject*>(QStringLiteral("typeFilterMenu"));
            QVERIFY(menuObj != nullptr);
            QTest::qWait(120);
            auto* popup = menuObj->property("contentItem").value<QQuickItem*>();
            QVERIFY(popup != nullptr);
            QStringList report;
            std::function<void(QQuickItem*)> visit = [&](QQuickItem* item) {
                if (!item->isVisible()) return;
                if (item->inherits("QQuickText") && !item->property("text").toString().isEmpty()) {
                    const QString text = item->property("text").toString();
                    if (item->property("truncated").toBool())
                        report << QStringLiteral("scale=%1 elided '%2'").arg(pct).arg(text.left(30));
                    if (item->property("contentWidth").toDouble() > item->width() + 0.5)
                        report << QStringLiteral("scale=%1 overflow '%2'").arg(pct).arg(text.left(30));
                }
                for (QQuickItem* child : item->childItems()) visit(child);
            };
            visit(popup);
            QMetaObject::invokeMethod(menuObj, "close");
            QTest::qWait(60);
            QVERIFY2(report.isEmpty(), qPrintable(report.join(QLatin1Char('\n'))));
        }
        sidebar->setProperty("filterMode", QStringLiteral("type"));
        themeMgr.setInterfaceScalePercent(100);
    }

    void testConfirmDialogsAreBuiltWhenOpened() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 1040, 1000);
        QObject* rail = window->findChild<QObject*>(QStringLiteral("navigationRail"));
        QObject* sidebar = window->findChild<QObject*>(QStringLiteral("sidebar"));
        QVERIFY(rail != nullptr && sidebar != nullptr);
        const auto dialog = [&](const char* name) { return window->findChild<QObject*>(QLatin1String(name)); };
        const auto centered = [&](QObject* popup) {
            const auto* body = popup->property("contentItem").value<QQuickItem*>();
            if (!body || !body->isVisible() || body->width() < 200) return false;
            const QPointF middle = body->mapToScene(QPointF(body->width() / 2.0, body->height() / 2.0));
            return qAbs(middle.x() - window->width() / 2.0) < 2.0 && qAbs(middle.y() - window->height() / 2.0) < 2.0;
        };

        QVERIFY(dialog("logoutConfirmDialog") == nullptr);
        QVERIFY(QMetaObject::invokeMethod(rail, "logoutRequested"));
        QObject* logout = dialog("logoutConfirmDialog");
        QVERIFY(logout != nullptr);
        QTRY_VERIFY(logout->property("opened").toBool() && centered(logout));
        QObject* clearMedia = dialog("clearMediaOnLogoutCheck");
        QVERIFY(clearMedia != nullptr);
        clearMedia->setProperty("checked", true);
        QMetaObject::invokeMethod(logout, "close");
        QTRY_VERIFY(!logout->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(rail, "logoutRequested"));
        QTRY_VERIFY(logout->property("opened").toBool());
        QVERIFY2(!clearMedia->property("checked").toBool(), "deleting saved files must be chosen again every time");
        QMetaObject::invokeMethod(logout, "close");
        QTRY_VERIFY(!logout->property("visible").toBool());
        QVERIFY(client.isLoggedIn());

        QVERIFY(dialog("markAllReadDialog") == nullptr);
        QVERIFY(QMetaObject::invokeMethod(sidebar, "openFilterMenu", Q_ARG(QString, QStringLiteral("type"))));
        QObject* markAllRow = findVisible(window->contentItem(), QStringLiteral("markAllReadRow"));
        QVERIFY(markAllRow != nullptr);
        QVERIFY(QMetaObject::invokeMethod(markAllRow, "trigger"));
        QObject* markAll = dialog("markAllReadDialog");
        QVERIFY(markAll != nullptr);
        QTRY_VERIFY(markAll->property("opened").toBool() && centered(markAll));
        QMetaObject::invokeMethod(markAll, "close");
    }

    void testConfirmRunsItsActionOnlyWhenAccepted() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);

        Platform::ConfirmService* confirm = client.ui()->confirm();
        const auto dialog = [&](const QString& name) { return window->findChild<QObject*>(name); };
        const auto ask = [&](const QString& name, int& runs) {
            confirm->ask({.name = name, .title = QStringLiteral("Fixture title"), .message = {}, .okText = QStringLiteral("Go")}, [&runs] { ++runs; });
        };
        int runs = 0;
        ask(QStringLiteral("fixtureConfirm"), runs);
        QPointer<QObject> open = dialog(QStringLiteral("fixtureConfirm"));
        QVERIFY(open != nullptr);
        QTRY_VERIFY(open->property("opened").toBool());
        QCOMPARE(open->property("title").toString(), QStringLiteral("Fixture title"));
        QVERIFY(open->property("danger").toBool());
        QMetaObject::invokeMethod(open, "reject");
        QTRY_VERIFY(open.isNull());
        QCOMPARE(runs, 0);

        ask(QStringLiteral("fixtureConfirm"), runs);
        open = dialog(QStringLiteral("fixtureConfirm"));
        QVERIFY(open != nullptr);
        QMetaObject::invokeMethod(open, "accept");
        QCOMPARE(runs, 1);
        confirm->accept();
        QCOMPARE(runs, 1);
        QTRY_VERIFY(open.isNull());

        int replaced = 0;
        ask(QStringLiteral("firstConfirm"), replaced);
        ask(QStringLiteral("secondConfirm"), runs);
        QTRY_VERIFY(dialog(QStringLiteral("secondConfirm")) && dialog(QStringLiteral("secondConfirm"))->property("opened").toBool());
        QMetaObject::invokeMethod(dialog(QStringLiteral("secondConfirm")), "accept");
        QCOMPARE(replaced, 0);
        QCOMPARE(runs, 2);

        ask(QStringLiteral("droppedConfirm"), runs);
        client.ui()->reset();
        QTRY_VERIFY(dialog(QStringLiteral("droppedConfirm")) == nullptr);
        confirm->accept();
        QCOMPARE(runs, 2);
    }

    void testSubmenusGoAwayWithTheirRow() {
        struct Menu final : Views::ActionMenuModel {
            void fill(Views::MenuRows& rows) override {
                rows.submenu(QStringLiteral("more"), "", QStringLiteral("More"), QStringLiteral("moreMenu"), 0,
                             [](Views::MenuRows& children) { children.add(QStringLiteral("child"), "", QStringLiteral("Child"), {}); });
            }
        };
        ZaloClient client;
        Menu menu;
        menu.refresh();
        QQmlEngine engine;
        QQmlComponent file(&engine);
        file.setData("import QtQuick\nItem { property Component submenu: Component { Item { property var row; property var owner; property var actions } } }",
                     QUrl());
        const std::unique_ptr<QObject> scene(file.create());
        QVERIFY2(scene != nullptr, qPrintable(file.errorString()));
        auto* component = scene->property("submenu").value<QQmlComponent*>();
        QVERIFY(component != nullptr);
        QPointer<QObject> model;
        for (int round = 0; round < 3; ++round) {
            auto row = std::make_unique<QQuickItem>();
            QObject* submenu = menu.createSubmenu(0, component, row.get(), row.get());
            QVERIFY(submenu != nullptr);
            model = submenu->property("actions").value<QObject*>();
            QVERIFY(model != nullptr);
            QCOMPARE(qobject_cast<Views::ActionMenuModel*>(model.data())->rowCount(), 1);
            row.reset();
            QVERIFY(model.isNull());
        }
        QVERIFY(menu.findChildren<Views::ActionMenuModel*>().isEmpty());
        menu.refresh();
    }

    void testMenusNameEveryRowInBothLanguages() {
        ZaloClient client;
        ThemeManager themeMgr;
        client.labels()->applyServer(QJsonObject{{"version", 1}, {"labelData", QJsonArray{
            QJsonObject{{"id", 1}, {"text", "Fixture label"}, {"color", "#D91B1B"}, {"offset", 0}, {"conversations", QJsonArray{}}}}}});
        const auto entries = [](const Views::ActionMenuModel& menu) {
            QList<Platform::MenuEntry> list;
            for (int row = 0; row < menu.rowCount(); ++row) list << menu.index(row).data(menu.roleNames().key("entry")).value<Platform::MenuEntry>();
            return list;
        };
        const auto check = [&](const Views::ActionMenuModel& menu, int number) {
            QList<Platform::MenuEntry> shown[2];
            for (const int english : {0, 1}) {
                client.setAppLanguage(english ? QStringLiteral("en") : QStringLiteral("vi"));
                shown[english] = entries(menu);
            }
            QVERIFY2(!shown[0].isEmpty() && shown[0].size() == shown[1].size(), qPrintable(QString::number(number)));
            QSet<QString> names;
            int translated = 0;
            for (qsizetype row = 0; row < shown[0].size(); ++row) {
                const Platform::MenuEntry& entry = shown[0].at(row);
                names.insert(entry.name);
                QVERIFY2(!entry.label.isEmpty() || entry.kind == Platform::MenuEntry::Kind::Divider, qPrintable(entry.name));
                translated += entry.label != shown[1].at(row).label;
            }
            QCOMPARE(names.size(), shown[0].size());
            QVERIFY2(translated > 0, qPrintable(QString::number(number)));
            QVERIFY(shown[0].constLast().kind != Platform::MenuEntry::Kind::Divider);
        };
        using Shell = Views::ShellMenuModel;
        for (const auto kind : {Shell::Account, Shell::Screenshot, Shell::Business, Shell::AddFriend, Shell::LabelFolder, Shell::LabelFilter, Shell::TypeFilter}) {
            Shell menu;
            menu.setLabelId(1);
            menu.setMenu(kind);
            check(menu, kind);
        }
        using Chat = Views::ChatMenuModel;
        const QString group = QStringLiteral("g-menu-own");
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.applyGroupInfoForTesting(QJsonObject{{group, QJsonObject{{"name", "Fixture Menu Group"}, {"totalMember", 2}, {"creatorId", "u-me"},
                                                                       {"memVerList", QJsonArray{"u-me_0", "u-peer_0"}}}}});
        for (const auto kind : {Chat::HeaderMore, Chat::ReportReasons, Chat::Member}) {
            Chat menu;
            menu.setTargetId(group);
            menu.setMenu(kind);
            check(menu, kind);
            if (kind == Chat::Member) QCOMPARE(menu.rowCount(), 4);
        }
        Views::PinMenuModel pinned;
        pinned.setTopic(QVariantMap{{"id", "t-1"}});
        QCOMPARE(pinned.rowCount(), 1);
        pinned.setTopic(QVariantMap{{"id", "t-1"}, {"msgId", "m-1"}, {"cliMsgId", "c-1"}, {"title", "Fixture pin"}});
        QCOMPARE(pinned.rowCount(), 3);
        pinned.setTopicIndex(2);
        QCOMPARE(pinned.rowCount(), 4);
        check(pinned, 0);
        QSignalSpy jumped(&pinned, &Views::PinMenuModel::jumpRequested);
        pinned.trigger(0);
        QCOMPARE(jumped.size(), 1);
        QCOMPARE(jumped.first(), QVariantList({"m-1", "c-1"}));
        for (const auto kind : {Views::ConversationMenuModel::Conversation, Views::ConversationMenuModel::Bulk}) {
            Views::ConversationMenuModel menu;
            menu.setMenu(kind);
            check(menu, kind);
        }
    }

    void testNamedListsFollowTheLanguage() {
        ZaloClient client;
        for (const char* name : {"settings", "business", "formatTools", "textColors", "fontSizes", "drawingColors"}) {
            Views::PageList list;
            list.setName(QLatin1String(name));
            const auto column = [&list](const char* role) {
                QStringList values;
                for (int row = 0; row < list.rowCount(); ++row) values << list.index(row).data(list.roleNames().key(role)).toString();
                return values;
            };
            client.setAppLanguage(QStringLiteral("vi"));
            const QStringList vietnamese = column("label");
            const QStringList keys = column("key");
            client.setAppLanguage(QStringLiteral("en"));
            const QStringList english = column("label");
            QVERIFY2(!vietnamese.isEmpty(), name);
            QCOMPARE(QSet<QString>(keys.cbegin(), keys.cend()).size(), keys.size());
            for (qsizetype row = 0; row < keys.size(); ++row) {
                QVERIFY2(!vietnamese.at(row).isEmpty() && !english.at(row).isEmpty() && vietnamese.at(row) != english.at(row), qPrintable(keys.at(row)));
            }
        }
        Views::PageList swatches;
        swatches.setName(QStringLiteral("drawingColors"));
        QCOMPARE(swatches.currentKey(), QStringLiteral("#FFFFFF"));
        QCOMPARE(swatches.currentTitle(), QStringLiteral("White"));
        swatches.openKey(QStringLiteral("#2B2B2B"));
        QCOMPARE(swatches.currentTitle(), QStringLiteral("Dark grey"));
        client.setAppLanguage(QStringLiteral("vi"));
        QCOMPARE(swatches.currentTitle(), QString::fromUtf8("Đen xám"));
    }

    void testReminderRepeatTextsFollowTheLanguage() {
        ZaloClient client;
        client.setAppLanguage(QStringLiteral("vi"));
        Views::ReminderDetailView detail;
        QCOMPARE(detail.repeatText(), QString());
        QCOMPARE(detail.repeatNames(), QStringList({QStringLiteral("Không lặp"), QStringLiteral("Hàng ngày"), QStringLiteral("Hàng tuần"), QStringLiteral("Hàng tháng")}));
        detail.apply({{"id", "rem-1"}, {"repeat", 2}});
        QCOMPARE(detail.repeatText(), QStringLiteral("Hàng tuần"));
        QSignalSpy renamed(&detail, &Views::ReminderDetailView::repeatTextsChanged);
        client.setAppLanguage(QStringLiteral("en"));
        QCOMPARE(renamed.size(), 1);
        QCOMPARE(detail.repeatText(), QStringLiteral("Weekly"));
        QCOMPARE(detail.repeatNames().first(), QStringLiteral("No repeat"));
        detail.apply({{"id", "rem-1"}, {"repeat", 9}});
        QCOMPARE(detail.repeatText(), QString());
        client.setAppLanguage(QStringLiteral("vi"));
    }

    void testFormatButtonsLightUpWithTheText() {
        ZaloClient client;
        ThemeManager themeMgr;
        QTextDocument doc;
        doc.setPlainText(QStringLiteral("fixture words"));
        client.composer()->attachDocument(&doc);
        const auto detach = qScopeGuard([&client] { client.composer()->attachDocument(nullptr); });
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent component(&engine);
        component.setData(R"(
import QtQuick
import Zalos
Window {
    width: 600; height: 80; visible: true
    ComposerFormatToolbar { width: 600; height: 34; active: true; undoShortcut: "Ctrl+Z"; redoShortcut: "" }
})", QUrl());
        QScopedPointer<QQuickWindow> window(qobject_cast<QQuickWindow*>(component.create()));
        QVERIFY2(window, qPrintable(component.errorString()));
        const auto button = [&window](const QString& key) {
            std::function<QQuickItem*(QQuickItem*)> find = [&](QQuickItem* node) -> QQuickItem* {
                if (node->property("key").toString() == key) return node;
                for (QQuickItem* child : node->childItems()) {
                    if (QQuickItem* hit = find(child)) return hit;
                }
                return nullptr;
            };
            return find(window->contentItem());
        };
        const auto lit = [&button](const char* key) { return button(QLatin1String(key))->property("on").toBool(); };
        QTRY_VERIFY(button(QStringLiteral("b")) != nullptr && button(QStringLiteral("clear")) != nullptr);
        for (const char* key : {"b", "i", "size", "color", "lst_1", "ind_inc", "undo"}) QVERIFY2(!lit(key), key);
        QVERIFY(client.composer()->perform(QStringLiteral("b"), 0, 7));
        client.composer()->refresh(0, 7);
        QCOMPARE(lit("b"), true);
        QCOMPARE(lit("i"), false);
        QVERIFY(client.composer()->perform(QStringLiteral("f_18"), 0, 7));
        client.composer()->refresh(0, 7);
        QCOMPARE(lit("size"), true);
        QVERIFY(client.composer()->perform(QStringLiteral("lst_2"), 0, 7));
        client.composer()->refresh(0, 7);
        QCOMPARE(lit("lst_2"), true);
        QCOMPARE(lit("lst_1"), false);
        QVERIFY(button(QStringLiteral("undo"))->property("tooltip").toString().endsWith(QStringLiteral(" (Ctrl+Z)")));
        QVERIFY(!button(QStringLiteral("redo"))->property("tooltip").toString().contains(QLatin1Char('(')));
    }

    void testCloudItemMenuFollowsItsTargets() {
        ZaloClient client;
        ThemeManager themeMgr;
        client.setAppLanguage(QStringLiteral("en"));
        client.apiClient()->session()->setLoginInfoForTesting(QJsonObject{{"send2me_id", "u-docs"}});
        auto* cloud = client.cloudItems();
        cloud->prepareMenu(QStringLiteral("m-1"));
        Views::ShellMenuModel menu;
        menu.setMenu(Views::ShellMenuModel::CloudItem);
        const auto entry = [&menu](int row) { return menu.index(row).data(menu.roleNames().key("entry")).value<Platform::MenuEntry>(); };
        const auto names = [&] {
            QStringList list;
            for (int row = 0; row < menu.rowCount(); ++row) list << entry(row).name;
            return list;
        };
        const QString forward = QStringLiteral("cloudMenuForward");
        const QString open = QStringLiteral("cloudMenuOpenMessage");
        const QString select = QStringLiteral("cloudMenuSelect");
        const QString remove = QStringLiteral("cloudMenuDelete");
        QCOMPARE(names(), QStringList({forward, open, select, remove}));
        QVERIFY(!entry(0).enabled);
        QVERIFY(entry(3).enabled && entry(3).danger);
        client.openMyCloud();
        QCOMPARE(client.currentConversationId(), QStringLiteral("u-docs"));
        QVERIFY(entry(0).enabled);

        QSignalSpy opened(&menu, &Views::ShellMenuModel::messageRequested);
        menu.trigger(1);
        QCOMPARE(opened.count(), 1);
        QCOMPARE(opened.at(0).at(0).toString(), QStringLiteral("m-1"));
        menu.trigger(2);
        QCOMPARE(cloud->selectedIds(), QStringList{QStringLiteral("m-1")});
        QCOMPARE(names(), QStringList({forward, open, remove}));

        cloud->toggleSelected(QStringLiteral("m-2"));
        cloud->prepareMenu(QStringLiteral("m-2"));
        QCOMPARE(names(), QStringList({forward, remove}));
        QCOMPARE(entry(0).label, QStringLiteral("Forward 2 messages"));
        client.setAppLanguage(QStringLiteral("vi"));
        QCOMPARE(entry(1).label, QStringLiteral("Xóa 2 mục"));
    }

    void testCloudPageTextsFollowTheLanguage() {
        ZaloClient client;
        ThemeManager themeMgr;
        client.setAppLanguage(QStringLiteral("en"));
        Views::CloudPage page;
        const auto label = [&page](int row) { return page.index(row).data(page.roleNames().key("label")).toString(); };
        QCOMPARE(page.rowCount(), int(client.cloudItems()->tabCounts().size()));
        QCOMPARE(label(0), QStringLiteral("All (0)"));
        QCOMPARE(page.sorts().size(), qsizetype(5));
        QCOMPARE(page.emptyTitle(), QStringLiteral("My Documents is empty"));
        QCOMPARE(page.emptyAction(), QStringLiteral("Open My Documents chat"));
        QSignalSpy reset(&page, &QAbstractItemModel::modelReset);
        QSignalSpy language(&page, &Views::CloudPage::languageChanged);
        client.setAppLanguage(QStringLiteral("vi"));
        QCOMPARE(label(0), QStringLiteral("Tất cả (0)"));
        QCOMPARE(page.sorts().constFirst(), QStringLiteral("Mới nhất"));
        QCOMPARE(language.count(), 1);
        QCOMPARE(reset.count(), 0);
    }

    void testGroupSettingRowsReadRightsInverted() {
        ZaloClient client;
        ThemeManager themeMgr;
        client.setAppLanguage(QStringLiteral("en"));
        const QString group = QStringLiteral("g-setting-rows");
        Views::GroupSettingRows rights;
        Views::GroupSettingRows modes;
        modes.setPart(Views::GroupSettingRows::GroupModes);
        QCOMPARE(rights.rowCount() + modes.rowCount(), 0);
        const auto value = [](const Views::GroupSettingRows& rows, int row, const char* role) { return rows.index(row).data(rows.roleNames().key(role)); };

        auto* admin = client.groupAdmin();
        admin->openManage(group);
        admin->rememberSettings(group, QJsonObject{{"blockName", 1}, {"lockSendMsg", 0}, {"joinAppr", 1}, {"signAdminMsg", 0}});
        QCOMPARE(rights.rowCount(), 5);
        QCOMPARE(modes.rowCount(), 3);
        QCOMPARE(value(rights, 0, "label").toString(), QStringLiteral("Change the group name and photo"));
        QVERIFY(!value(rights, 0, "picked").toBool() && value(rights, 4, "picked").toBool());
        QVERIFY(value(modes, 0, "picked").toBool() && !value(modes, 1, "picked").toBool());

        QSignalSpy reset(&rights, &QAbstractItemModel::modelReset);
        admin->rememberSettings(group, QJsonObject{{"blockName", 0}, {"lockSendMsg", 1}, {"joinAppr", 0}});
        QVERIFY(value(rights, 0, "picked").toBool() && !value(rights, 4, "picked").toBool());
        QVERIFY(!value(modes, 0, "picked").toBool());
        client.setAppLanguage(QStringLiteral("vi"));
        QCOMPARE(value(rights, 4, "label").toString(), QStringLiteral("Gửi tin nhắn"));
        admin->rememberGroupMeta(group, 2, 0, 100);
        QCOMPARE(rights.rowCount(), 6);
        QCOMPARE(reset.count(), 0);
    }

    void testEverySettingIsNamedAndFollowsItsValue() {
        ZaloClient client;
        ThemeManager themeMgr;
        const QStringList names = Network::SettingEntry::names();
        QCOMPARE(QSet<QString>(names.cbegin(), names.cend()).size(), names.size());
        for (const QString& name : names) {
            client.setAppLanguage(QStringLiteral("vi"));
            Network::SettingEntry entry;
            entry.setName(name);
            const QString title = entry.title();
            client.setAppLanguage(QStringLiteral("en"));
            QVERIFY2(!title.isEmpty() && !entry.title().isEmpty() && title != entry.title(), qPrintable(name));
            const QString before = entry.value();
            QVERIFY2(!before.isEmpty(), qPrintable(name));
            if (name == QLatin1String("autostartToggle")) continue;
            QSignalSpy changed(&entry, &Network::SettingEntry::changed);
            if (entry.rowCount() == 0) {
                entry.setOn(!entry.on());
                if (entry.value() == before) continue;
                QVERIFY2(changed.count() > 0, qPrintable(name));
                entry.setOn(!entry.on());
                QCOMPARE(entry.value(), before);
                continue;
            }
            QStringList values;
            for (int row = 0; row < entry.rowCount(); ++row) values << entry.index(row).data(entry.roleNames().key("value")).toString();
            QVERIFY2(values.contains(before), qPrintable(name));
            for (const QString& value : std::as_const(values)) {
                entry.setValue(value);
                QCOMPARE(entry.value(), value);
            }
            entry.setValue(before);
            QCOMPARE(entry.value(), before);
        }
    }

    void testEveryConfirmActionAsksInBothLanguages() {
        ZaloClient client;
        ThemeManager themeMgr;
        Views::ConfirmActions actions;
        Views::MessageSelection messages;
        Views::ConversationSelection conversations;
        Models::PollVoteDraft draft;
        const QString id = QStringLiteral("fixture-1");
        const std::function<void()> calls[] = {
            [&] { actions.deleteForEveryone(id); }, [&] { actions.deleteSelectedMessages(&messages); },
            [&] { actions.recallSelectedMessages(&messages); },
            [&] { actions.deleteCloudItems({id}); }, [&] { actions.deleteConversation(id); },
            [&] { actions.deleteConversations({id}, &conversations); }, [&] { actions.markAllRead(); },
            [&] { actions.reportMessage(id); }, [&] { actions.reportUser(id); }, [&] { actions.blockUser(id); },
            [&] { actions.unfriend(id); }, [&] { actions.deleteAvatar(id); }, [&] { actions.translateMessage(id, id); },
            [&] { actions.removeReminder(id); }, [&] { actions.removeLabel(1, id); }, [&] { actions.removeBankAccount(1, false); },
            [&] { actions.upgradeGroup(id); }, [&] { actions.disbandGroup(id); },
            [&] { actions.transferGroupOwner(id, id, id); }, [&] { actions.removeGroupMember(id, id, id); },
            [&] { actions.blockGroupMember(id, id, id); }, [&] { actions.deleteQuickMessage(1); }, [&] { actions.lockPoll(1); }, [&] { actions.leavePoll(&draft); },
            [&] { actions.deleteCatalog(id); }, [&] { actions.deleteProduct(id, id); }, [&] { actions.deleteSelectedProducts(); },
            [&] { actions.deleteAutoReply(1); }, [&] { actions.clearMediaArchive(); }};
        const Platform::ConfirmService* confirm = client.ui()->confirm();
        QSet<QString> names;
        QSignalSpy asked(confirm, &Platform::ConfirmService::requested);
        for (const auto& call : calls) {
            client.setAppLanguage(QStringLiteral("vi"));
            call();
            const QString title = confirm->title();
            const QString okText = confirm->okText();
            QVERIFY(!confirm->name().isEmpty() && !title.isEmpty() && !okText.isEmpty());
            client.setAppLanguage(QStringLiteral("en"));
            call();
            QVERIFY2(confirm->title() != title && confirm->okText() != okText, qPrintable(confirm->name()));
            QVERIFY2(!confirm->title().contains(QLatin1Char('%')) && !confirm->message().contains(QLatin1Char('%')), qPrintable(confirm->name()));
            names.insert(confirm->name());
        }
        QCOMPARE(asked.size(), qsizetype(std::size(calls) * 2));
        QCOMPARE(names.size(), qsizetype(std::size(calls)));
        client.ui()->confirm()->dismiss();
    }

    void testSizesAndWindowStateComeFromOnePlace() {
        ZaloClient client;
        ThemeManager themeMgr;
        const auto restore = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent component(&engine);
        component.setData(R"(
import QtQuick
import Zalos
Window {
    id: window
    width: 400; height: 300; visible: false
    readonly property var tokens: [Theme.dp2, Theme.dp5, Theme.dp8, Theme.dp14, Theme.dp28, Theme.dp96, Theme.menuGap, Theme.fontCaption]
    readonly property var computed: [Theme.dp(2), Theme.dp(5), Theme.dp(8), Theme.dp(14), Theme.dp(28), Theme.dp(96), Theme.dp(10), Math.max(10, Math.round(12 * Theme.uiScale))]
    readonly property bool showing: UiWindow.showing
    Component.onCompleted: UiWindow.window = window
})", QUrl());
        QScopedPointer<QQuickWindow> window(qobject_cast<QQuickWindow*>(component.create()));
        QVERIFY2(window, qPrintable(component.errorString()));
        QVariantList previous;
        for (const int scale : {100, 125, 150, 85}) {
            themeMgr.setInterfaceScalePercent(scale);
            const QVariantList tokens = window->property("tokens").value<QJSValue>().toVariant().toList();
            QCOMPARE(tokens.size(), 8);
            QCOMPARE(tokens, window->property("computed").value<QJSValue>().toVariant().toList());
            QVERIFY(tokens != previous);
            previous = tokens;
        }
        QVERIFY(!window->property("showing").toBool());
        window->show();
        QTRY_VERIFY(window->property("showing").toBool());
        window->showMinimized();
        QTRY_VERIFY(!window->property("showing").toBool());
        window->showNormal();
        QTRY_VERIFY(window->property("showing").toBool());
    }

    void testDrawnControlsTellScreenReadersWhatTheyAre() {
        ZaloClient client;
        ThemeManager themeMgr;
        const auto restore = qScopeGuard([] { QAccessible::setActive(false); });
        QAccessible::setActive(false);
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent component(&engine);
        component.setData(R"(
import QtQuick
import Zalos
Window {
    width: 400; height: 300; visible: true
    ZButton { objectName: "button"; text: "Fixture save"; property int hits: 0; onClicked: hits++ }
    ZIconButton { objectName: "icon"; iconName: "search"; tooltip: "Fixture find" }
    ZIconButton { objectName: "named"; iconName: "search"; tooltip: "Fixture find"; Accessible.name: "Fixture own name" }
    ZSwitch { objectName: "switch"; checked: true; Accessible.name: "Fixture switch"; property int hits: 0; onToggled: hits++ }
    ZCheckBox { objectName: "check"; text: "Fixture check" }
    ZRadio { objectName: "radio" }
    ZMenuRow { objectName: "row"; label: "Fixture row"; property int hits: 0; onTriggered: hits++ }
    LayerTab { objectName: "tab"; title: "Fixture tab" }
})", QUrl());
        QScopedPointer<QObject> window(component.create());
        QVERIFY2(window, qPrintable(component.errorString()));
        const auto item = [&](const char* name) { return window->findChild<QQuickItem*>(QLatin1String(name)); };
        const auto state = [&](const char* name) { return QAccessible::queryAccessibleInterface(item(name)); };
        const auto attachedCount = [&](const char* name) {
            int count = 0;
            for (const QObject* child : item(name)->children()) count += child->inherits("QQuickAccessibleAttached") ? 1 : 0;
            return count;
        };
        QCOMPARE(attachedCount("button"), 0);

        QAccessible::setActive(true);
        const std::tuple<const char*, QAccessible::Role, QString> expected[] = {
            {"button", QAccessible::Button, QStringLiteral("Fixture save")}, {"icon", QAccessible::Button, QStringLiteral("Fixture find")},
            {"named", QAccessible::Button, QStringLiteral("Fixture own name")}, {"switch", QAccessible::CheckBox, QStringLiteral("Fixture switch")},
            {"check", QAccessible::CheckBox, QStringLiteral("Fixture check")}, {"radio", QAccessible::RadioButton, QString()},
            {"row", QAccessible::MenuItem, QStringLiteral("Fixture row")}, {"tab", QAccessible::PageTab, QStringLiteral("Fixture tab")}};
        for (const auto& [name, role, text] : expected) {
            QAccessibleInterface* face = state(name);
            QVERIFY2(face, name);
            QCOMPARE(face->role(), role);
            QCOMPARE(face->text(QAccessible::Name), text);
        }
        QVERIFY(state("switch")->state().checked);
        item("switch")->setProperty("checked", false);
        QVERIFY(!state("switch")->state().checked);
        item("button")->setProperty("text", QStringLiteral("Fixture send"));
        QCOMPARE(state("button")->text(QAccessible::Name), QStringLiteral("Fixture send"));

        const auto act = [&](const char* name, const QString& action) { state(name)->actionInterface()->doAction(action); };
        act("button", QAccessibleActionInterface::pressAction());
        act("row", QAccessibleActionInterface::pressAction());
        act("switch", QAccessibleActionInterface::toggleAction());
        for (const char* name : {"button", "row", "switch"}) QCOMPARE(item(name)->property("hits").toInt(), 1);
    }

    void testDisabledControlsFadeAndTooltipsFollowTheButton() {
        ZaloClient client;
        ThemeManager themeMgr;
        Platform::TooltipController tips;
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent component(&engine);
        component.setData(R"(
import QtQuick
import Zalos
Window {
    width: 300; height: 200; visible: true
    ZButton { objectName: "button"; y: 100; text: "Fixture"; variant: "danger" }
    ZMenuRow { objectName: "row"; y: 140; label: "Fixture" }
    ZIconButton { objectName: "icon"; iconName: "search"; tooltip: "Fixture find"; tooltipDelay: 120 }
})", QUrl());
        QScopedPointer<QObject> object(component.create());
        QVERIFY2(object, qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(object.data());
        QVERIFY(QTest::qWaitForWindowExposed(window));
        const auto item = [&](const char* name) { return window->findChild<QQuickItem*>(QLatin1String(name)); };
        for (const auto& [name, faded] : {std::pair{"button", 0.5}, std::pair{"row", 0.45}}) {
            QCOMPARE(item(name)->opacity(), 1.0);
            item(name)->setEnabled(false);
            QCOMPARE(item(name)->opacity(), faded);
            item(name)->setEnabled(true);
            QCOMPARE(item(name)->opacity(), 1.0);
        }

        QQuickItem* icon = item("icon");
        QTest::mouseMove(window, QPoint(280, 190));
        QTest::mouseMove(window, icon->mapToScene(QPointF(8, 8)).toPoint());
        QTRY_COMPARE(tips.target(), icon);
        QCOMPARE(tips.text(), QStringLiteral("Fixture find"));
        QCOMPARE(tips.delay(), 120);
        icon->setProperty("tooltip", QStringLiteral("Fixture stop"));
        QCOMPARE(tips.text(), QStringLiteral("Fixture stop"));
        icon->setProperty("tooltip", QString());
        QVERIFY(tips.target() == nullptr);
        icon->setProperty("tooltip", QStringLiteral("Fixture find"));
        QCOMPARE(tips.target(), icon);
        delete icon;
        QVERIFY(tips.target() == nullptr && tips.text().isEmpty());
    }

    void testTypeFilterMenuRowsFitWithoutElision() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 1040, 1000);
        QObject* sidebar = window->findChild<QObject*>(QStringLiteral("sidebar"));
        QVERIFY(sidebar != nullptr);

        for (const int pct : {100, 125, 150}) {
            themeMgr.setInterfaceScalePercent(pct);
            QTest::qWait(120);
            QVERIFY(QMetaObject::invokeMethod(sidebar, "openFilterMenu", Q_ARG(QString, QStringLiteral("type"))));
            QObject* menuObj = window->findChild<QObject*>(QStringLiteral("typeFilterMenu"));
            QVERIFY(menuObj != nullptr);
            QTest::qWait(120);
            auto* popup = menuObj->property("contentItem").value<QQuickItem*>();
            QVERIFY(popup != nullptr);
            QStringList report;
            std::function<void(QQuickItem*)> visit = [&](QQuickItem* item) {
                if (!item->isVisible()) return;
                if (item->inherits("QQuickText") && !item->property("text").toString().isEmpty()) {
                    const QString text = item->property("text").toString();
                    if (item->property("truncated").toBool())
                        report << QStringLiteral("scale=%1 elided '%2'").arg(pct).arg(text.left(30));
                    if (item->property("contentWidth").toDouble() > item->width() + 0.5)
                        report << QStringLiteral("scale=%1 overflow '%2'").arg(pct).arg(text.left(30));
                }
                for (QQuickItem* child : item->childItems()) visit(child);
            };
            visit(popup);
            QMetaObject::invokeMethod(menuObj, "close");
            QTest::qWait(60);
            QVERIFY2(report.isEmpty(), qPrintable(report.join(QLatin1Char('\n'))));
        }
        themeMgr.setInterfaceScalePercent(100);
    }

    void testTextFitsAcrossScalesAndDesktopSizes() {
        auditTextFit({QSize(1440, 900), QSize(1280, 800), QSize(1100, 760)}, false);
    }

    void testTextFitsAcrossScalesAndCompactSizes() {
        auditTextFit({QSize(480, 800), QSize(360, 640), QSize(360, 420)}, true);
    }

private:
    static bool isTextRoleSize(int px, qreal scale) {
        using Zalos::Core::Platform::TextRole;
        for (const TextRole role : {TextRole::Badge, TextRole::Caption, TextRole::Compact, TextRole::Body, TextRole::Title, TextRole::Headline,
                                    TextRole::Display, TextRole::EmojiPicker, TextRole::EmojiStrike})
            if (Zalos::Core::Platform::scaledTextPx(role, scale) == px) return true;
        return false;
    }

    void auditTextFit(const QList<QSize>& sizes, bool includeLogin = true) {
        TestSupport::FastAnimations fastAnimations;
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting("u-me");
        client.setUserForTesting("u-fit", "Fixture Fit", "");
        auto* session = client.apiClient()->session();
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const QJsonArray msgs{
            QJsonObject{{"msgId", "7101"}, {"cliMsgId", "7101"}, {"uidFrom", "u-fit"}, {"idTo", "u-me"},
                        {"msgType", "webchat"}, {"content", QStringLiteral("Fixture message one")},
                        {"ts", QString::number(now - 120000)}},
            QJsonObject{{"msgId", "7102"}, {"cliMsgId", "7102"}, {"uidFrom", "0"}, {"idTo", "u-fit"},
                        {"msgType", "webchat"}, {"content", QStringLiteral("Fixture message two")},
                        {"ts", QString::number(now - 60000)}},
            QJsonObject{{"msgId", "7103"}, {"cliMsgId", "7103"}, {"uidFrom", "u-fit"}, {"idTo", "u-me"},
                        {"msgType", "webchat"}, {"content", QStringLiteral("Fixture long message: lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua, ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat.")},
                        {"ts", QString::number(now - 60000)}}};
        emit session->messagesReceived(msgs, false, true);
        client.applyGroupInfoForTesting(QJsonObject{{"g-fit", QJsonObject{
            {"name", QString::fromUtf8("Nhóm thử nghiệm có tên rất dài để kiểm tra cách hiển thị trên mọi cỡ màn hình")},
            {"totalMember", 7}, {"memVerList", QJsonArray{"u-me_0", "u-fit_0"}}, {"creatorId", "u-me"}}}});
        emit session->messagesReceived(QJsonArray{
            QJsonObject{{"msgId", "7201"}, {"cliMsgId", "7201"}, {"uidFrom", "u-fit"}, {"idTo", "g-fit"},
                        {"msgType", "webchat"}, {"content", QStringLiteral("Fixture group message")},
                        {"ts", QString::number(now - 30000)}}}, true, true);

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine);
        QVERIFY(window != nullptr);

        QStringList report;
        auto audit = [&](const QString& screen, int pct, const QSize& size, bool checkOverlap = true) {
            TestSupport::waitForUiSettled(window, 150);
            struct Label {
                QQuickItem* item;
                QRectF rect;
                QString text;
            };
            QList<Label> labels;
            const QString where = QStringLiteral("%1 @%2 %3x%4").arg(screen).arg(pct).arg(size.width()).arg(size.height());
            std::function<void(QQuickItem*)> visit = [&](QQuickItem* item) {
                if (!item->isVisible() || item->width() <= 0 || item->height() <= 0) return;
                if (item->inherits("QQuickText")) {
                    const QString content = item->property("text").toString();
                    if (!content.isEmpty()) {
                        const QPointF p = item->mapToItem(window->contentItem(), QPointF(0, 0));
                        const QRectF rect(p, QSizeF(item->width(), item->height()));
                        labels << Label{item, rect, content};
                        const QFont font = item->property("font").value<QFont>();
                        static const QSet<QString> miniatures{QStringLiteral("SettingsChatPreview"), QStringLiteral("SettingsChatTab")};
                        const bool miniature = std::any_of(miniatures.cbegin(), miniatures.cend(), [item](const QString& owner) {
                            for (QQuickItem* up = item; up; up = up->parentItem())
                                if (QString::fromLatin1(up->metaObject()->className()).startsWith(owner)) return true;
                            return false;
                        });
                        if (!miniature && !isTextRoleSize(font.pixelSize(), ThemeManager::scaleFactorForPercent(pct)))
                            report << QStringLiteral("%1 [size] %2 is drawn at %3 px").arg(where, content.left(60)).arg(font.pixelSize());
                        if (font.weight() != QFont::Normal && font.weight() != QFont::Medium && font.weight() != QFont::DemiBold)
                            report << QStringLiteral("%1 [weight] %2 has weight %3").arg(where, content.left(60)).arg(font.weight());
                        if ((font.styleStrategy() & QFont::NoSubpixelAntialias) || font.hintingPreference() != QFont::PreferDefaultHinting)
                            report << QStringLiteral("%1 [smoothing] %2").arg(where, content.left(60));
                        if (font.family() != themeMgr.systemFontFamily() && font.family() != themeMgr.emojiFontFamily())
                            report << QStringLiteral("%1 [family] %2 uses %3").arg(where, content.left(60), font.family());
                        QString kind;
                        const bool fixtureName = content.contains(QStringLiteral("Nhóm thử nghiệm"))
                            || content.contains(QStringLiteral("Fixture long message"))
                            || content.contains(QStringLiteral("Fixture group message"));
                        const bool inputPlaceholder = item->parentItem() && item->parentItem()->inherits("QQuickTextInput");
                        if (item->property("truncated").toBool()) {
                            if (!fixtureName) kind = QStringLiteral("elided");
                        } else if (item->property("contentWidth").toDouble() > item->width() + 0.5)
                            kind = QStringLiteral("overflow");
                        else if (!inputPlaceholder && item->property("contentHeight").toDouble() > item->height() + 0.5)
                            kind = QStringLiteral("clipped");
                        if (!kind.isEmpty())
                            report << QStringLiteral("%1 [%2] %3 (%4x%5 at %6,%7)").arg(where, kind, content.left(60))
                                          .arg(rect.width(), 0, 'f', 0).arg(rect.height(), 0, 'f', 0)
                                          .arg(rect.x(), 0, 'f', 0).arg(rect.y(), 0, 'f', 0);
                    }
                }
                for (QQuickItem* child : item->childItems()) visit(child);
            };
            visit(window->contentItem());
            const QRectF windowRect(0, 0, window->width(), window->height());
            auto clipper = [](QQuickItem* item) -> QQuickItem* {
                for (QQuickItem* p = item->parentItem(); p; p = p->parentItem())
                    if (p->clip() || p->inherits("QQuickFlickable")) return p;
                return nullptr;
            };
            for (const Label& label : labels) {
                const QString name = label.text.left(60);
                if (label.rect.right() > windowRect.right() + 0.5 || label.rect.left() < -0.5)
                    report << QStringLiteral("%1 [outside-window] %2").arg(where, name);
                if (QQuickItem* clip = clipper(label.item)) {
                    if (clip->inherits("QQuickFlickable") && clip->property("contentWidth").toDouble() > clip->width() + 1)
                        continue;
                    const QRectF clipRect(clip->mapToItem(window->contentItem(), QPointF(0, 0)),
                                          QSizeF(clip->width(), clip->height()));
                    if (label.rect.right() > clipRect.right() + 1 || label.rect.left() < clipRect.left() - 1)
                        report << QStringLiteral("%1 [outside-clip-x] %2").arg(where, name);
                    continue;
                }
                QQuickItem* box = label.item->parentItem();
                while (box && !(box->inherits("QQuickRectangle") && box->isVisible() && box->width() > 0 && box->height() > 0))
                    box = box->parentItem();
                if (!box) continue;
                const QRectF boxRect(box->mapToItem(window->contentItem(), QPointF(0, 0)), QSizeF(box->width(), box->height()));
                if (!boxRect.adjusted(-1, -1, 1, 1).contains(label.rect))
                    report << QStringLiteral("%1 [outside-box] %2").arg(where, name);
            }
            auto within = [](QQuickItem* ancestor, QQuickItem* item) {
                for (QQuickItem* p = item; p; p = p->parentItem())
                    if (p == ancestor) return true;
                return false;
            };
            auto painted = [](QQuickItem* item) {
                if (item->inherits("QQuickText") || item->inherits("QQuickImage")) return true;
                return item->inherits("QQuickRectangle") && item->property("color").value<QColor>().alphaF() >= 0.99;
            };
            std::function<void(QQuickItem*, QPointF, QList<QQuickItem*>&)> collect =
                [&](QQuickItem* parent, QPointF point, QList<QQuickItem*>& out) {
                    const QList<QQuickItem*> kids = parent->childItems();
                    for (int k = kids.size() - 1; k >= 0; --k) {
                        QQuickItem* child = kids.at(k);
                        if (!child->isVisible()) continue;
                        const QPointF local = child->mapFromItem(parent, point);
                        collect(child, local, out);
                        if (painted(child) && child->contains(local)) out << child;
                    }
                };
            auto coveredBelow = [&](QQuickItem* label, const QList<QQuickItem*>& stack) {
                for (QQuickItem* item : stack) {
                    if (item == label) return false;
                    if (item->inherits("QQuickRectangle") && painted(item) && !within(label, item)) return true;
                }
                return false;
            };
            for (int i = 0; checkOverlap && i < labels.size(); ++i) {
                for (int j = i + 1; j < labels.size(); ++j) {
                    if (within(labels[i].item, labels[j].item) || within(labels[j].item, labels[i].item)) continue;
                    const QRectF common = labels[i].rect.intersected(labels[j].rect);
                    if (common.width() * common.height() < 16.0) continue;
                    QList<QQuickItem*> stack;
                    collect(window->contentItem(), common.center(), stack);
                    if (!stack.contains(labels[i].item) || !stack.contains(labels[j].item)) continue;
                    if (coveredBelow(labels[i].item, stack) || coveredBelow(labels[j].item, stack)) continue;
                    if (stack.first()->objectName() == QLatin1String("noticeText")) continue;
                    const QRegularExpression timeLabel(QStringLiteral("^\\d{2}:\\d{2}"));
                    if (timeLabel.match(labels[i].text).hasMatch() || timeLabel.match(labels[j].text).hasMatch()) continue;
                    report << QStringLiteral("%1 [overlap] %2 <-> %3").arg(where, labels[i].text.left(40),
                                                                          labels[j].text.left(40));
                }
            }
            if ((pct == 125 || pct == 150) && qEnvironmentVariableIntValue("ZALOS_SAVE_FIT_SCREENSHOTS") > 0)
                window->grabWindow().save(QString(ZALOS_BUILD_DIR "/fit_%1_%2x%3_%4.png")
                                              .arg(screen).arg(size.width()).arg(size.height()).arg(pct));
        };

        for (const QSize& size : sizes) {
            window->resize(size);
            QTRY_COMPARE_WITH_TIMEOUT(window->width(), size.width(), 1000);
            QTRY_COMPARE_WITH_TIMEOUT(window->height(), size.height(), 1000);
            for (const int pct : {100, 125, 150}) {
                themeMgr.setInterfaceScalePercent(pct);
                client.ui()->setShowSettingsModal(false);
                client.ui()->setShowConversationInfo(false);
                client.openWelcomeScreen();
                audit(QStringLiteral("welcome"), pct, size);
                if (QQuickItem* welcome = window->findChild<QQuickItem*>(QStringLiteral("welcomeArea"))) {
                    for (QObject* child : welcome->children()) {
                        if (child->inherits("QQmlTimer")) child->setProperty("running", false);
                    }
                    const int savedSlide = welcome->property("currentSlide").toInt();
                    for (int slide = 0; slide < welcome->property("totalSlides").toInt(); ++slide) {
                        welcome->setProperty("currentSlide", slide);
                        TestSupport::waitForUiSettled(window, 50);
                        QQuickItem* art = window->findChild<QQuickItem*>(QStringLiteral("welcomeIllustration"));
                        QVERIFY(art != nullptr);
                        auto* drawn = art->findChild<Paint::WelcomeArtItem*>();
                        QVERIFY(drawn != nullptr);
                        QCOMPARE(drawn->slide(), slide);
                        if (const int outside = drawn->overflowCountForTesting(); outside > 0)
                            report << QStringLiteral("welcome slide %1 @%2 %3x%4 [outside-card] %5")
                                          .arg(slide).arg(pct).arg(size.width()).arg(size.height()).arg(outside);
                    }
                    welcome->setProperty("currentSlide", savedSlide);
                }
                client.setCurrentNavigationTab(QStringLiteral("contacts"));
                audit(QStringLiteral("contacts"), pct, size);
                client.setCurrentNavigationTab(QStringLiteral("messages"));
                client.selectConversation("u-fit", "Fixture Fit", "");
                audit(QStringLiteral("chat"), pct, size);
                if (QObject* sidebar = window->findChild<QObject*>(QStringLiteral("sidebar"))) {
                    QVERIFY(QMetaObject::invokeMethod(sidebar, "openFilterMenu", Q_ARG(QString, QStringLiteral("label"))));
                    QObject* typeMenu = window->findChild<QObject*>(QStringLiteral("typeFilterMenu"));
                    QVERIFY(typeMenu != nullptr);
                    audit(QStringLiteral("label-menu"), pct, size);
                    QMetaObject::invokeMethod(typeMenu, "close");
                }
                client.selectConversation("g-fit", QString::fromUtf8("Nhóm thử nghiệm có tên rất dài để kiểm tra cách hiển thị trên mọi cỡ màn hình"), "");
                audit(QStringLiteral("group-chat"), pct, size);
                client.ui()->setShowConversationInfo(true);
                audit(QStringLiteral("group-info"), pct, size);
                client.ui()->setShowConversationInfo(false);
                client.setCurrentNavigationTab(QStringLiteral("kiki"));
                audit(QStringLiteral("kiki"), pct, size);
                client.setCurrentNavigationTab(QStringLiteral("messages"));
                client.selectConversation("u-fit", "Fixture Fit", "");
                client.ui()->setShowConversationInfo(true);
                audit(QStringLiteral("chat-info"), pct, size);
                client.ui()->setShowConversationInfo(false);
                for (const char* tab : {"general", "appearance", "navigation", "chat", "notifications", "privacy",
                                        "security", "data", "cache", "about"}) {
                    const bool restoreLabelFolders = QLatin1String(tab) == QLatin1String("navigation");
                    if (restoreLabelFolders) client.settings()->setShowLabelFolders(true);
                    client.openSettings(QString::fromLatin1(tab));
                    audit(QStringLiteral("settings-%1").arg(QString::fromLatin1(tab)), pct, size, false);
                    if (QLatin1String(tab) == QLatin1String("data")) {
                        QQuickItem* openBackup = window->findChild<QQuickItem*>(QStringLiteral("openBackupButton"));
                        QVERIFY(openBackup != nullptr);
                        QMetaObject::invokeMethod(openBackup, "clicked");
                        QObject* backup = window->findChild<QObject*>(QStringLiteral("backupDialog"));
                        QVERIFY(backup != nullptr);
                        auto* plan = backup->property("plan").value<QObject*>();
                        QVERIFY(plan != nullptr);
                        for (const int step : {1, 2, 3}) {
                            QMetaObject::invokeMethod(plan, step == 1 ? "restart" : "advance");
                            QCOMPARE(plan->property("step").toInt(), step);
                            audit(QStringLiteral("backup-step-%1").arg(step), pct, size, false);
                        }
                        QMetaObject::invokeMethod(backup, "close");
                    }
                    if (restoreLabelFolders) client.settings()->setShowLabelFolders(false);
                }
                client.ui()->setShowSettingsModal(false);
            }
        }
        if (includeLogin) {
            client.setLoggedInForTesting(false);
            TestSupport::waitForUiSettled(window, 250);
            for (const QSize size : {QSize(1280, 800), QSize(360, 640)}) {
                window->resize(size);
                for (const int pct : {100, 125, 150}) {
                    themeMgr.setInterfaceScalePercent(pct);
                    audit(QStringLiteral("login"), pct, size);
                }
            }
        }
        themeMgr.setInterfaceScalePercent(100);

        QFile out(QString(ZALOS_BUILD_DIR "/text_fit_report.txt"));
        if (out.open(QIODevice::WriteOnly | QIODevice::Text)) out.write(report.join('\n').toUtf8());
        QVERIFY2(report.isEmpty(), qPrintable(QStringLiteral("%1 clipped text item(s):\n%2")
                                                 .arg(report.size()).arg(report.join('\n'))));
    }

private slots:
    void testPaneShortcutDefaults() {
        using Zalos::Core::Platform::ShortcutMap;

        const auto defaults = ShortcutMap::defaults();
        QCOMPARE(defaults.value(QStringLiteral("chat.nextPane")), QStringList{QStringLiteral("F6")});
        QCOMPARE(defaults.value(QStringLiteral("chat.previousPane")), QStringList{QStringLiteral("Shift+F6")});
    }

    void testInterfaceScaleShortcutsAndWheelZoom() {
        using Zalos::Core::Platform::ShortcutMap;
        using Zalos::Core::Platform::WheelZoom;

        const auto defaults = ShortcutMap::defaults();
        QCOMPARE(defaults.value(QStringLiteral("app.zoomIn")), (QStringList{QStringLiteral("Ctrl++"), QStringLiteral("Ctrl+=")}));
        QCOMPARE(defaults.value(QStringLiteral("app.zoomOut")), QStringList{QStringLiteral("Ctrl+-")});
        QCOMPARE(defaults.value(QStringLiteral("app.zoomReset")), QStringList{QStringLiteral("Ctrl+0")});
        QCOMPARE(defaults.value(QStringLiteral("edit.redo")), QStringList{QStringLiteral("Ctrl+Shift+Z")});
        QCOMPARE(defaults.value(QStringLiteral("edit.selectAll")), QStringList{QStringLiteral("Ctrl+A")});

        {
            struct Target : QObject {
                int passthroughCount = 0;
                bool event(QEvent* e) override {
                    if (e->type() == QEvent::Wheel) {
                        ++passthroughCount;
                        e->accept();
                        return true;
                    }
                    return QObject::event(e);
                }
            } target;
            WheelZoom filter;
            QSignalSpy stepSpy(&filter, &WheelZoom::zoomStep);
            target.installEventFilter(&filter);

            auto sendWheel = [&](Qt::KeyboardModifiers mods, QPoint pixel, QPoint angle, Qt::ScrollPhase phase) {
                QWheelEvent e(QPointF(20, 20), QPointF(20, 20), pixel, angle, Qt::NoButton, mods, phase, false);
                e.setAccepted(false);
                QCoreApplication::sendEvent(&target, &e);
                return e.isAccepted();
            };

            QVERIFY(sendWheel(Qt::NoModifier, {}, {0, 120}, Qt::NoScrollPhase));
            QCOMPARE(target.passthroughCount, 1);
            QCOMPARE(stepSpy.count(), 0);

            QVERIFY(sendWheel(Qt::ControlModifier, {}, {0, 120}, Qt::NoScrollPhase));
            QCOMPARE(target.passthroughCount, 1);
            QCOMPARE(stepSpy.count(), 1);
            QCOMPARE(stepSpy.last().at(0).toInt(), 1);

            QVERIFY(sendWheel(Qt::ControlModifier, {}, {0, -120}, Qt::NoScrollPhase));
            QCOMPARE(stepSpy.count(), 2);
            QCOMPARE(stepSpy.last().at(0).toInt(), -1);

            sendWheel(Qt::ControlModifier, {}, {}, Qt::ScrollBegin);
            QVERIFY(sendWheel(Qt::ControlModifier, {0, -25}, {0, -25}, Qt::ScrollUpdate));
            QCOMPARE(stepSpy.count(), 2);
            QVERIFY(sendWheel(Qt::ControlModifier, {0, -100}, {0, -100}, Qt::ScrollUpdate));
            QCOMPARE(stepSpy.count(), 3);
            QCOMPARE(stepSpy.last().at(0).toInt(), -1);
            QVERIFY(sendWheel(Qt::ControlModifier, {0, -140}, {0, -140}, Qt::ScrollUpdate));
            QCOMPARE(stepSpy.count(), 3);
            QVERIFY(sendWheel(Qt::ControlModifier, {0, -140}, {0, -140}, Qt::ScrollMomentum));
            QCOMPARE(stepSpy.count(), 3);

            QTest::qWait(WheelZoom::kCooldownMs + 25);
            QVERIFY(sendWheel(Qt::ControlModifier, {0, 45}, {}, Qt::ScrollUpdate));
            QCOMPARE(stepSpy.count(), 4);
            QCOMPARE(stepSpy.last().at(0).toInt(), 1);

            target.setProperty("wheelZoomSuppressed", true);
            QVERIFY(sendWheel(Qt::ControlModifier, {}, {0, 120}, Qt::NoScrollPhase));
            QCOMPARE(target.passthroughCount, 2);
            QCOMPARE(stepSpy.count(), 4);
        }

        QSettings().remove(QStringLiteral("appearance/interfaceScale"));
        auto cleanup = qScopeGuard([]() {
            QSettings().remove(QStringLiteral("appearance/interfaceScale"));
        });

        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.settings()->setInterfaceScale(100);
        client.setLoggedInForTesting(true);

        for (int expected = 105; expected <= 150; expected += 5) {
            QCOMPARE(client.settings()->stepInterfaceScale(1), expected);
        }
        QCOMPARE(client.settings()->stepInterfaceScale(1), 150);
        for (int expected = 145; expected >= 75; expected -= 5) {
            QCOMPARE(client.settings()->stepInterfaceScale(-1), expected);
        }
        QCOMPARE(client.settings()->stepInterfaceScale(-1), 75);
        QCOMPARE(client.settings()->resetInterfaceScale(), 100);

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        window->requestActivate();
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 1040, 1000);

        WheelZoom wheelZoom;
        QObject::connect(&wheelZoom, &WheelZoom::zoomStep, &client, &ZaloClient::interfaceZoomRequested);
        window->installEventFilter(&wheelZoom);

        auto* noticeBox = window->findChild<QQuickItem*>(QStringLiteral("noticeBox"));
        auto* noticeText = window->findChild<QQuickItem*>(QStringLiteral("noticeText"));
        QVERIFY(noticeBox != nullptr && noticeText != nullptr);

        QWheelEvent zoomInWheel(QPointF(200, 200), QPointF(200, 200), {}, {0, 120},
                                Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &zoomInWheel);
        QCOMPARE(client.settings()->interfaceScale(), 105);
        QCOMPARE(themeMgr.effectiveInterfaceScale(), 105);
        QTRY_VERIFY_WITH_TIMEOUT(noticeBox->isVisible(), 1000);
        QVERIFY(noticeText->property("text").toString().contains(QStringLiteral("105%")));

        QTest::keyClick(window, Qt::Key_Equal, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(client.settings()->interfaceScale(), 110, 1000);
        QCOMPARE(themeMgr.effectiveInterfaceScale(), 110);
        QVERIFY(noticeText->property("text").toString().contains(QStringLiteral("110%")));

        QTest::keyClick(window, Qt::Key_Minus, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(client.settings()->interfaceScale(), 105, 1000);
        QCOMPARE(themeMgr.effectiveInterfaceScale(), 105);

        QTest::keyClick(window, Qt::Key_0, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(client.settings()->interfaceScale(), 100, 1000);
        QCOMPARE(themeMgr.effectiveInterfaceScale(), 100);
        QVERIFY(noticeText->property("text").toString().contains(QStringLiteral("100%")));

        client.openSettings(QStringLiteral("appearance"));
        auto findByObj = [](QQuickItem* rootItem, const QString& name) -> QQuickItem* {
            std::function<QQuickItem*(QQuickItem*)> walk = [&](QQuickItem* node) -> QQuickItem* {
                if (!node) return nullptr;
                if (node->objectName() == name) return node;
                for (QQuickItem* ch : node->childItems()) {
                    if (QQuickItem* hit = walk(ch)) return hit;
                }
                return nullptr;
            };
            return walk(rootItem);
        };
        QQuickItem* scaleSlider = nullptr;
        QQuickItem* scaleRow = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((scaleSlider = findByObj(window->contentItem(), QStringLiteral("interfaceScaleSlider"))) != nullptr
                                 && (scaleRow = findByObj(window->contentItem(), QStringLiteral("interfaceScaleRow"))) != nullptr,
                                 2000);
        scaleSlider->forceActiveFocus();
        QTRY_VERIFY_WITH_TIMEOUT(scaleSlider->hasActiveFocus(), 1000);
        QTest::keyClick(window, Qt::Key_Up);
        QTRY_COMPARE_WITH_TIMEOUT(client.settings()->interfaceScale(), 105, 1000);
        QTest::keyClick(window, Qt::Key_Down);
        QTRY_COMPARE_WITH_TIMEOUT(client.settings()->interfaceScale(), 100, 1000);
        client.ui()->closeSettings();

        QVERIFY(client.appLock()->setPasscode(QString(), QStringLiteral("4321")));
        client.appLock()->lock();
        QTRY_VERIFY_WITH_TIMEOUT(window->property("wheelZoomSuppressed").toBool(), 1000);
        QWheelEvent suppressedWheel(QPointF(200, 200), QPointF(200, 200), {}, {0, 120},
                                    Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &suppressedWheel);
        QCOMPARE(client.settings()->interfaceScale(), 100);
        QVERIFY(client.appLock()->unlock(QStringLiteral("4321")));
        QVERIFY(client.appLock()->removePasscode(QStringLiteral("4321")));

        client.settings()->setInterfaceScale(100);
    }


    void testIconButtonHoverColorKeepsItsHue() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        ZaloClient client;
        ThemeManager themeMgr;
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.setData(R"(
import QtQuick
import Zalos
Item {
    width: 400; height: 100
    ZIconButton { objectName: "plain"; x: 20; y: 20; iconName: "search" }
    ZIconButton { objectName: "tinted"; x: 80; y: 20; iconName: "search"; hoverColor: Qt.rgba(1, 1, 1, 46 / 255); fadeDuration: 100 }
    ZIconButton { objectName: "filled"; x: 140; y: 20; iconName: "search"; color: Qt.rgba(229 / 255, 56 / 255, 59 / 255, 1); hoverColor: Qt.rgba(1, 71 / 255, 74 / 255, 1) }
    ZIconButton { objectName: "muted"; x: 200; y: 20; iconName: "search"; color: Qt.rgba(0, 104 / 255, 1, 1); hoverColor: Qt.rgba(1, 1, 1, 46 / 255); hoverMuted: true }
    ZIconButton { objectName: "current"; x: 260; y: 20; iconName: "search"; color: "transparent"; hoverColor: Qt.rgba(1, 1, 1, 0.2); mutedColor: Qt.rgba(229 / 255, 56 / 255, 59 / 255, 1); fadeDuration: 100 }
}
)", QUrl(QStringLiteral("qrc:/qt/qml/Zalos/src/qml/IconButtonHover.qml")));
        std::unique_ptr<QObject> object(comp.create());
        QVERIFY2(object, qPrintable(comp.errorString()));
        auto* root = qobject_cast<QQuickItem*>(object.get());
        QVERIFY(root);
        QQuickWindow window;
        window.resize(400, 100);
        root->setParentItem(window.contentItem());
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        const auto item = [root](const char* name) { return root->findChild<QQuickItem*>(QLatin1String(name)); };
        const auto fill = [&](const char* name) { return item(name)->property("color").value<QColor>().rgba(); };
        const auto center = [&](const char* name) {
            return item(name)->mapToScene(QPointF(item(name)->width() / 2, item(name)->height() / 2)).toPoint();
        };
        const auto hover = [&](const char* name) {
            QTest::mouseMove(&window, center(name));
            return QTest::qWaitFor([&] { return item(name)->property("hovered").toBool(); }, 1000);
        };
        QTest::mouseMove(&window, QPoint(390, 90));

        QCOMPARE(fill("plain"), themeMgr.hoverClearColor().rgba());
        QCOMPARE(fill("tinted"), qRgba(255, 255, 255, 0));
        QCOMPARE(fill("filled"), qRgb(0xE5, 0x38, 0x3B));
        QCOMPARE(fill("muted"), qRgb(0x00, 0x68, 0xFF));

        QVERIFY(hover("plain"));
        QCOMPARE(fill("plain"), themeMgr.hoverColor().rgba());
        QTest::mousePress(&window, Qt::LeftButton, {}, center("plain"));
        QCOMPARE(fill("plain"), themeMgr.selectedColor().rgba());
        QTest::mouseRelease(&window, Qt::LeftButton, {}, center("plain"));

        QVERIFY(hover("tinted"));
        QTRY_COMPARE_WITH_TIMEOUT(fill("tinted"), qRgba(255, 255, 255, 0x2E), 1000);
        QVERIFY(hover("filled"));
        QCOMPARE(fill("filled"), qRgb(0xFF, 0x47, 0x4A));
        QTRY_COMPARE_WITH_TIMEOUT(fill("tinted"), qRgba(255, 255, 255, 0), 1000);

        QVERIFY(hover("muted"));
        QCOMPARE(fill("muted"), qRgb(0x00, 0x68, 0xFF));
        QVERIFY(item("muted")->setProperty("hoverMuted", false));
        QCOMPARE(fill("muted"), qRgba(255, 255, 255, 0x2E));

        QTest::mouseMove(&window, QPoint(390, 90));
        const auto edge = [&] {
            const QImage grab = window.grabWindow();
            const QPointF spot = item("current")->mapToScene(QPointF(4, item("current")->height() / 2)) * grab.devicePixelRatio();
            return grab.pixel(spot.toPoint());
        };
        const QRgb bare = edge();
        QVERIFY(item("current")->setProperty("hoverMuted", true));
        QTRY_COMPARE_WITH_TIMEOUT(edge(), qRgb(0xE5, 0x38, 0x3B), 1000);
        QVERIFY(item("current")->setProperty("hoverMuted", false));
        QTRY_COMPARE_WITH_TIMEOUT(edge(), bare, 1000);

        themeMgr.setThemeMode(ThemeManager::ZaloDark);
        QCOMPARE(themeMgr.railIdleIconColor().rgb(), themeMgr.railForegroundColor().rgb());
        QCOMPARE(themeMgr.railIdleIconColor().alpha(), 191);
        themeMgr.setThemeMode(ThemeManager::ZaloLight);
        QCOMPARE(themeMgr.railIdleIconColor(), themeMgr.railForegroundColor());
    }

    void testChipButtonsLookAndKeepFocus() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        ZaloClient client;
        ThemeManager themeMgr;
        const auto restore = qScopeGuard([&themeMgr] {
            themeMgr.setInterfaceScalePercent(100);
            themeMgr.setThemeMode(ThemeManager::ZaloLight);
        });
        themeMgr.setInterfaceScalePercent(90);
        themeMgr.setThemeMode(ThemeManager::ZaloLight);
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.setData(R"(
import QtQuick
import Zalos
Item {
    id: page
    width: 400; height: 100
    property int clicks: 0
    ZButton { objectName: "first"; x: 10; y: 50; text: "A" }
    ZButton { objectName: "chip"; x: 10; y: 10; variant: "chip"; text: "A"; onClicked: page.clicks += 1 }
    ZButton { objectName: "flat"; x: 80; y: 10; variant: "chipFlat"; text: "A" }
    ZButton { objectName: "accent"; x: 150; y: 10; variant: "chipAccent"; text: "A" }
    ZButton { objectName: "picked"; x: 220; y: 10; variant: "chip"; active: true; text: "A" }
    ZButton { objectName: "last"; x: 110; y: 50; text: "A" }
}
)", QUrl(QStringLiteral("qrc:/qt/qml/Zalos/src/qml/ChipButtons.qml")));
        std::unique_ptr<QObject> object(comp.create());
        QVERIFY2(object, qPrintable(comp.errorString()));
        auto* root = qobject_cast<QQuickItem*>(object.get());
        QVERIFY(root);
        QQuickWindow window;
        window.resize(400, 100);
        root->setParentItem(window.contentItem());
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        const auto button = [root](const char* name) { return root->findChild<ButtonItem*>(QLatin1String(name)); };
        const auto center = [&](const char* name) {
            return button(name)->mapToScene(QPointF(button(name)->width() / 2, button(name)->height() / 2)).toPoint();
        };
        const auto shown = [&](const char* name, const QColor& wanted) {
            const QImage shot = window.grabWindow();
            const qreal ratio = shot.width() / qreal(window.width());
            const QColor got = shot.pixelColor((button(name)->mapToScene(QPointF(6, button(name)->height() / 2)) * ratio).toPoint());
            return qAbs(got.red() - wanted.red()) <= 2 && qAbs(got.green() - wanted.green()) <= 2 && qAbs(got.blue() - wanted.blue()) <= 2;
        };
        QTest::mouseMove(&window, QPoint(390, 90));

        for (const char* name : {"chip", "flat", "accent", "picked"}) {
            QCOMPARE(button(name)->height(), 28.0);
            QVERIFY2(button(name)->width() > 20.0 && button(name)->width() < 72.0, name);
            QVERIFY(!button(name)->activeFocusOnTab());
        }
        QCOMPARE(button("first")->height(), 34.0);
        QCOMPARE(button("first")->width(), 72.0);
        for (const int mode : {int(ThemeManager::ZaloLight), int(ThemeManager::ZaloDark)}) {
            themeMgr.setThemeMode(mode);
            QCOMPARE(button("chip")->colors().fill, themeMgr.inputFillColor());
            QCOMPARE(button("chip")->colors().hover, themeMgr.inputFillHoverColor());
            QCOMPARE(button("chip")->colors().text, themeMgr.textColor());
            QCOMPARE(button("flat")->colors().fill, themeMgr.hoverColor());
            QCOMPARE(button("flat")->colors().hover, themeMgr.hoverColor());
            QCOMPARE(button("flat")->colors().text, themeMgr.textColor());
            QCOMPARE(button("accent")->colors().fill, themeMgr.inputFillColor());
            QCOMPARE(button("accent")->colors().text, themeMgr.accentTonalTextColor());
            QCOMPARE(button("picked")->colors().fill, themeMgr.accentTonalColor());
            QCOMPARE(button("picked")->colors().hover, themeMgr.accentTonalColor());
            QCOMPARE(button("picked")->colors().text, themeMgr.accentTonalTextColor());
            QTRY_VERIFY(shown("chip", themeMgr.inputFillColor()));
            QVERIFY(shown("picked", themeMgr.accentTonalColor()));
        }

        button("first")->forceActiveFocus(Qt::TabFocusReason);
        QTest::mouseClick(&window, Qt::LeftButton, {}, center("chip"));
        QCOMPARE(root->property("clicks").toInt(), 1);
        QVERIFY(button("first")->hasActiveFocus());
        QTest::mouseMove(&window, center("chip"));
        QTRY_VERIFY(button("chip")->hovered());
        QTRY_VERIFY(shown("chip", themeMgr.inputFillHoverColor()));
        QTest::keyClick(&window, Qt::Key_Tab);
        QVERIFY(button("last")->hasActiveFocus());

        button("chip")->setVariant(QStringLiteral("secondary"));
        QVERIFY(button("chip")->activeFocusOnTab());
        QCOMPARE(button("chip")->implicitHeight(), 34.0);
    }

    void testOverlayButtonsLookAndKeepFocus() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        ZaloClient client;
        ThemeManager themeMgr;
        const auto restore = qScopeGuard([&themeMgr] {
            themeMgr.setInterfaceScalePercent(100);
            themeMgr.setThemeMode(ThemeManager::ZaloLight);
        });
        themeMgr.setInterfaceScalePercent(90);
        themeMgr.setThemeMode(ThemeManager::ZaloLight);
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.setData(R"(
import QtQuick
import Zalos
Item {
    width: 500; height: 60
    ZIconButton { objectName: "plain"; iconName: "close" }
    ZIconButton { objectName: "glass"; x: 40; overlayStyle: true; iconName: "close" }
    ZIconButton { objectName: "tinted"; x: 80; overlayStyle: true; iconName: "close"; iconColor: Qt.rgba(1, 0, 0, 1); hoverColor: Qt.rgba(0, 1, 0, 1) }
    ZButton { objectName: "overlay"; x: 120; variant: "overlay"; iconName: "pip"; text: "A" }
    ZButton { objectName: "light"; x: 200; variant: "overlayLight"; iconName: "pip"; text: "A" }
    ZButton { objectName: "flat"; x: 280; variant: "overlayFlat"; text: "A" }
    ZButton { objectName: "picked"; x: 360; variant: "overlayFlat"; active: true; text: "A" }
}
)", QUrl(QStringLiteral("qrc:/qt/qml/Zalos/src/qml/OverlayButtons.qml")));
        std::unique_ptr<QObject> root(comp.create());
        QVERIFY2(root, qPrintable(comp.errorString()));
        const auto icon = [&root](const char* name) { return root->findChild<IconButtonItem*>(QLatin1String(name)); };
        const auto label = [&root](const char* name) { return root->findChild<ButtonItem*>(QLatin1String(name)); };

        QVERIFY(icon("plain")->activeFocusOnTab());
        QVERIFY(!icon("plain")->hoverColor().isValid());
        QVERIFY(!icon("glass")->activeFocusOnTab());
        QCOMPARE(icon("glass")->iconColor(), QColor(Qt::white));
        QCOMPARE(icon("glass")->hoverColor(), QColor(255, 255, 255, 46));
        QCOMPARE(icon("glass")->pressedScale(), 1.0);
        QCOMPARE(icon("tinted")->iconColor(), QColor(Qt::red));
        QCOMPARE(icon("tinted")->hoverColor(), QColor(0, 255, 0));

        QVERIFY(label("overlay")->activeFocusOnTab());
        QVERIFY(label("light")->activeFocusOnTab());
        QVERIFY(!label("flat")->activeFocusOnTab());
        QCOMPARE(label("overlay")->height(), 34.0);
        QCOMPARE(label("flat")->height(), 36.0);
        for (const int mode : {int(ThemeManager::ZaloLight), int(ThemeManager::ZaloDark)}) {
            themeMgr.setThemeMode(mode);
            QCOMPARE(label("overlay")->colors().fill, QColor(255, 255, 255, 41));
            QCOMPARE(label("overlay")->colors().hover, QColor(255, 255, 255, 69));
            QCOMPARE(label("overlay")->colors().text, QColor(Qt::white));
            QCOMPARE(label("light")->colors().fill, themeMgr.controlFillColor());
            QCOMPARE(label("light")->colors().text, themeMgr.textColor());
            QCOMPARE(label("flat")->colors().fill.alpha(), 0);
            QCOMPARE(label("flat")->colors().hover, QColor(255, 255, 255, 46));
            QCOMPARE(label("picked")->colors().fill, themeMgr.accentColor());
            QCOMPARE(label("picked")->colors().hover, themeMgr.accentColor());
        }
    }

    void testIconButtonLooksIdleAgainAfterAPress() {
        ZaloClient client;
        ThemeManager themeMgr;
        themeMgr.setInterfaceScalePercent(100);
        themeMgr.setThemeMode(ThemeManager::ZaloLight);
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.setData(R"(
import QtQuick
import Zalos
Item {
    width: 200; height: 80
    PinMoreButton { objectName: "more"; x: 40; y: 20 }
    ZButton { objectName: "other"; x: 100; y: 20; variant: "overlayLight"; text: "A" }
}
)", QUrl(QStringLiteral("qrc:/qt/qml/Zalos/src/qml/PressedButton.qml")));
        std::unique_ptr<QObject> object(comp.create());
        QVERIFY2(object, qPrintable(comp.errorString()));
        auto* root = qobject_cast<QQuickItem*>(object.get());
        QVERIFY(root);
        QQuickWindow window;
        window.resize(200, 80);
        root->setParentItem(window.contentItem());
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        auto* more = root->findChild<IconButtonItem*>(QStringLiteral("more"));
        auto* other = root->findChild<ButtonItem*>(QStringLiteral("other"));
        const QPoint center = more->mapToScene(QPointF(more->width() / 2, more->height() / 2)).toPoint();
        QTest::mouseMove(&window, QPoint(190, 5));
        QTest::qWait(300);
        const QImage idle = window.grabWindow();

        QTest::mousePress(&window, Qt::LeftButton, {}, center);
        QTest::qWait(150);
        QVERIFY(window.grabWindow() != idle);
        QTest::mouseRelease(&window, Qt::LeftButton, {}, center);
        QTest::mouseMove(&window, QPoint(190, 5));
        QTRY_VERIFY(!more->hovered());
        QTRY_COMPARE_WITH_TIMEOUT(window.grabWindow(), idle, 2000);

        for (QQuickItem* button : {static_cast<QQuickItem*>(more), static_cast<QQuickItem*>(other)}) {
            button->forceActiveFocus(Qt::TabFocusReason);
            QTRY_VERIFY_WITH_TIMEOUT(window.grabWindow() != idle, 1000);
            button->setFocus(false);
            QTRY_COMPARE_WITH_TIMEOUT(window.grabWindow(), idle, 1000);
        }
    }

    void testAlbumKeepsItsTilesWhenItGrowsOrResizes() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        ZaloClient client;
        ThemeManager themeMgr;
        themeMgr.setInterfaceScalePercent(90);
        const auto restoreScale = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.setData(R"(
import QtQuick
import Zalos
Item {
    id: host
    width: 700; height: 600
    property var entries: []
    property real room: 420
    MediaRunView { id: view; source: host.entries }
    ChatMediaRunGrid { objectName: "grid"; run: view; maxBubble: host.room; listWidth: 700; bubbleRight: false; inViewport: true }
}
)", QUrl(QStringLiteral("qrc:/qt/qml/Zalos/src/qml/AlbumGrid.qml")));
        std::unique_ptr<QObject> object(comp.create());
        QVERIFY2(object, qPrintable(comp.errorString()));
        auto* root = qobject_cast<QQuickItem*>(object.get());
        QVERIFY(root);
        const auto entries = [](int count) {
            QVariantList out;
            for (int i = 0; i < count; ++i) {
                out.append(QVariantMap{{"msgId", QString::number(7000 + i)}, {"messageType", "image"},
                                       {"mediaUrl", QStringLiteral("https://media.example.invalid/%1.jpg").arg(i)}});
            }
            return out;
        };
        const auto tiles = [root] {
            QList<QQuickItem*> out;
            findVisual(root, QStringLiteral("mediaRunTile"), out);
            return out;
        };
        root->setProperty("entries", entries(3));
        const QList<QQuickItem*> first = tiles();
        QCOMPARE(first.size(), 3);
        auto* grid = root->findChild<QQuickItem*>(QStringLiteral("grid"));
        QVERIFY(grid != nullptr && grid->implicitWidth() > 300);

        root->setProperty("room", 300);
        QCOMPARE(tiles(), first);
        QVERIFY(grid->implicitWidth() > 0 && grid->implicitWidth() <= 301);

        root->setProperty("entries", entries(4));
        const QList<QQuickItem*> grown = tiles();
        QCOMPARE(grown.size(), 4);
        for (QQuickItem* tile : first) QVERIFY(grown.contains(tile));
        for (QQuickItem* a : grown) {
            for (QQuickItem* b : grown) {
                if (a == b) continue;
                QVERIFY(!QRectF(a->position(), a->size()).intersects(QRectF(b->position(), b->size())));
            }
        }

        root->setProperty("entries", entries(2));
        QTRY_COMPARE(tiles().size(), 2);
        root->setProperty("entries", QVariantList{});
        QTRY_VERIFY(tiles().isEmpty());
    }

    void testChatNoticeBarsFollowTheirState() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        ZaloClient client;
        ThemeManager themeMgr;
        const auto restore = qScopeGuard([&client, &themeMgr] {
            themeMgr.setInterfaceScalePercent(100);
            client.settings()->setAntiPeeking(false);
        });
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(90);
        client.setAppLanguage(QStringLiteral("vi"));
        client.settings()->setAntiPeeking(false);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.applyGroupInfoForTesting(QJsonObject{
            {"g-wait", QJsonObject{{"name", "Fixture Waiting Group"}, {"totalMember", 2}, {"creatorId", "u-me"},
                                   {"memVerList", QJsonArray{"u-me_0", "u-peer_0"}},
                                   {"pendingApprove", QJsonObject{{"time", 1700000000}, {"uids", QJsonArray{"u-pa", "u-pb"}}}}}},
            {"g-lock", QJsonObject{{"name", "Fixture Locked Group"}, {"totalMember", 3}, {"creatorId", "u-owner"},
                                   {"setting", QJsonObject{{"lockSendMsg", 1}}}}},
            {"g-gone", QJsonObject{{"name", "Fixture Left Group"}, {"totalMember", 3}, {"creatorId", "u-owner"}}}});
        for (const char* id : {"u-plain", "u-blocked", "g-wait", "g-lock", "g-gone"})
            client.conversationModel()->addConversation({.id = QString::fromLatin1(id), .name = "Fixture", .lastMessage = "fixture", .timestampStr = "10:00"});
        client.handleGroupControlForTesting(QStringLiteral("remove_member"), QJsonObject{
            {"groupId", "g-gone"}, {"sourceId", "u-owner"},
            {"updateMembers", QJsonArray{QJsonObject{{"id", "u-me"}, {"dName", "Fixture Me"}}}}});
        QVERIFY(client.blockList()->note(QStringLiteral("u-blocked"), true));
        client.selectConversation(QStringLiteral("u-plain"), QStringLiteral("Fixture"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        TestSupport::waitForUiSettled(window, 600);

        const auto named = [window](const char* name) { return findVisualChild(window->contentItem(), QLatin1String(name)); };
        const auto top = [](QQuickItem* item) { return item->mapToScene(QPointF(0, 0)).y(); };
        const auto bottom = [](QQuickItem* item) { return item->mapToScene(QPointF(0, item->height())).y(); };
        const auto action = [](QQuickItem* bar, const QString& text) {
            QQuickItem* hit = nullptr;
            std::function<void(QQuickItem*)> walk = [&](QQuickItem* item) {
                if (item->isVisible() && item->property("text").toString() == text) hit = item;
                for (QQuickItem* child : item->childItems()) walk(child);
            };
            walk(bar);
            return hit;
        };
        const auto open = [&client, window](const char* id) {
            client.selectConversation(QString::fromLatin1(id), QStringLiteral("Fixture"), QString());
            TestSupport::waitForUiSettled(window, 600);
        };
        const auto onlyBar = [&named](const char* wanted) {
            for (const char* name : {"antiPeekingBar", "pendingJoinBanner", "blockedBanner", "composerLockBar"})
                if ((named(name) != nullptr) != (qstrcmp(name, wanted) == 0)) return false;
            return true;
        };

        QTRY_VERIFY(named("messageList") != nullptr && named("composerBox") != nullptr && named("chatHeaderBar") != nullptr);
        QQuickItem* const list = named("messageList");
        QQuickItem* const composer = named("composerBox");
        const qreal headerEnd = bottom(named("chatHeaderBar"));
        QTRY_VERIFY(onlyBar(""));
        QTRY_COMPARE(top(list), headerEnd);
        QTRY_COMPARE(bottom(list), top(composer));

        client.settings()->setAntiPeeking(true);
        QTRY_VERIFY(onlyBar("antiPeekingBar"));
        QTRY_COMPARE(top(list), headerEnd + 32.0);
        QCOMPARE(top(named("antiPeekingBar")), headerEnd);
        QCOMPARE(named("antiPeekingBar")->width(), list->width());
        QQuickItem* turnOff = action(named("antiPeekingBar"), QStringLiteral("Tắt"));
        QVERIFY(turnOff != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, {}, turnOff->mapToScene(QPointF(turnOff->width() / 2, turnOff->height() / 2)).toPoint());
        QVERIFY(!client.settings()->antiPeeking());
        QTRY_VERIFY(onlyBar(""));
        QTRY_COMPARE(top(list), headerEnd);

        open("g-wait");
        QTRY_VERIFY(onlyBar("pendingJoinBanner"));
        QTRY_COMPARE(top(list), headerEnd + 36.0);
        QVERIFY(action(named("pendingJoinBanner"), QStringLiteral("2 người đang chờ phê duyệt")) != nullptr);
        QVERIFY(named("pendingJoinReviewLink") != nullptr && named("pendingJoinReviewLink")->isVisible());

        open("u-blocked");
        QTRY_VERIFY(onlyBar("blockedBanner"));
        QTRY_COMPARE(top(list), headerEnd);
        QTRY_COMPARE(named("blockedBanner")->height(), 34.0 + 16.0);
        QTRY_COMPARE(bottom(named("blockedBanner")), top(composer));
        QCOMPARE(top(named("blockedBanner")), bottom(list));
        QVERIFY(action(named("blockedBanner"), QStringLiteral("Bỏ chặn")) != nullptr);
        QVERIFY(composer->isVisible());

        open("g-lock");
        QTRY_VERIFY(onlyBar("composerLockBar"));
        QTRY_COMPARE(named("composerLockBar")->height(), 64.0);
        QTRY_COMPARE(top(named("composerLockBar")), bottom(list));
        QVERIFY(action(named("composerLockBar"), client.composerLockReason()) != nullptr);
        QVERIFY(action(named("composerLockBar"), QStringLiteral("Xóa trò chuyện")) == nullptr);
        QVERIFY(!composer->isVisible());

        open("g-gone");
        QTRY_VERIFY(onlyBar("composerLockBar"));
        QTRY_VERIFY(action(named("composerLockBar"), QStringLiteral("Xóa trò chuyện")) != nullptr);

        open("u-plain");
        QTRY_VERIFY(onlyBar(""));
        QTRY_VERIFY(composer->isVisible());
        QTRY_COMPARE(top(list), headerEnd);
        QTRY_COMPARE(bottom(list), top(composer));
    }

    void testDrawnControlsAnswerMouseAndKeyboard() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        ZaloClient client;
        ThemeManager themeMgr;
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.setData(R"(
import QtQuick
import Zalos
Item {
    width: 400; height: 400
    property var log: []
    function note(what) { log = log.concat([what]); }
    ZIconButton { objectName: "icon"; x: 20; y: 20; iconName: "search"; onClicked: parent.note("icon") }
    ZButton { objectName: "button"; x: 80; y: 20; text: "Lưu"; onClicked: parent.note("button") }
    ZSwitch { objectName: "switch"; x: 20; y: 80; onToggled: function(value) { checked = value; parent.note("switch " + value); } }
    ZCheckBox { objectName: "check"; x: 80; y: 80; text: "Chọn"; onToggled: function(value) { checked = value; parent.note("check " + value); } }
    ZRadio { objectName: "radio"; x: 200; y: 80; onClicked: parent.note("radio") }
    ZPickRow { objectName: "pick"; x: 20; y: 140; width: 300; name: "Người mẫu"; onToggled: parent.note("pick") }
    PersonRowItem { objectName: "person"; x: 20; y: 200; width: 300; height: 50; title: "Người mẫu"; avatarOpens: true
        onClicked: parent.note("person"); onAvatarClicked: parent.note("avatar") }
    PersonRowItem { objectName: "hit"; x: 20; y: 330; width: 300; height: 40; title: "Người mẫu"; hasContextMenu: true
        onClicked: parent.note("hit"); onContextRequested: function(x: real, y: real): void { parent.note("menu " + x + " " + y); } }
    SettingsToggleRow { objectName: "setting"; x: 20; y: 270; width: 360; title: "Tiêu đề"; onToggled: function(value) { parent.note("setting " + value); } }
}
)", QUrl(QStringLiteral("qrc:/qt/qml/Zalos/src/qml/DrawnControls.qml")));
        std::unique_ptr<QObject> object(comp.create());
        QVERIFY2(object, qPrintable(comp.errorString()));
        auto* root = qobject_cast<QQuickItem*>(object.get());
        QQuickWindow window;
        window.resize(400, 400);
        root->setParentItem(window.contentItem());
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        const auto item = [root](const char* name) { return root->findChild<QQuickItem*>(QLatin1String(name)); };
        const auto center = [&](const char* name) {
            return item(name)->mapToScene(QPointF(item(name)->width() / 2, item(name)->height() / 2)).toPoint();
        };
        const auto takeLog = [root] {
            const QStringList lines = root->property("log").toStringList();
            root->setProperty("log", QVariantList());
            return lines;
        };

        const QList<std::pair<const char*, QStringList>> answers{
            {"icon", {QStringLiteral("icon")}}, {"button", {QStringLiteral("button")}}, {"switch", {QStringLiteral("switch true")}},
            {"check", {QStringLiteral("check true")}}, {"radio", {QStringLiteral("radio")}}, {"pick", {QStringLiteral("pick")}},
            {"person", {QStringLiteral("person")}}, {"hit", {QStringLiteral("hit")}}, {"setting", {}}};
        for (const auto& [name, expected] : answers) {
            QTest::mouseClick(&window, Qt::LeftButton, {}, center(name));
            QCOMPARE(takeLog(), expected);
        }
        QTest::mouseClick(&window, Qt::LeftButton, {}, item("person")->mapToScene(QPointF(10, 25)).toPoint());
        QCOMPARE(takeLog(), QStringList{QStringLiteral("avatar")});
        QTest::mouseClick(&window, Qt::RightButton, {}, center("person"));
        QVERIFY(takeLog().isEmpty());
        QTest::mouseClick(&window, Qt::RightButton, {}, center("hit"));
        QCOMPARE(takeLog(), QStringList{QStringLiteral("menu 150 20")});
        QTest::mouseClick(&window, Qt::LeftButton, {}, item("setting")->mapToScene(QPointF(330, 24)).toPoint());
        QCOMPARE(takeLog(), QStringList{QStringLiteral("setting true")});

        for (const char* name : {"icon", "button"}) {
            const QString answer = QLatin1String(name);
            QTest::mouseDClick(&window, Qt::LeftButton, {}, center(name));
            QCOMPARE(takeLog(), (QStringList{answer, answer}));
            QTest::mousePress(&window, Qt::LeftButton, {}, center(name));
            QVERIFY(item(name)->property("pressed").toBool());
            QTest::mouseRelease(&window, Qt::LeftButton, {}, QPoint(380, 380));
            QVERIFY(!item(name)->property("pressed").toBool());
            QVERIFY(takeLog().isEmpty());
            QTest::mouseClick(&window, Qt::RightButton, {}, center(name));
            QVERIFY(takeLog().isEmpty());
            QTest::mouseMove(&window, center(name));
            QTRY_VERIFY(item(name)->property("hovered").toBool());
            item(name)->setEnabled(false);
            QVERIFY(!item(name)->property("hovered").toBool());
            QTest::mouseClick(&window, Qt::LeftButton, {}, center(name));
            QVERIFY(takeLog().isEmpty());
            item(name)->setEnabled(true);
        }

        item("icon")->forceActiveFocus(Qt::TabFocusReason);
        const QList<std::pair<const char*, QString>> stops{{"icon", QStringLiteral("icon")}, {"button", QStringLiteral("button")},
                                                           {"switch", QStringLiteral("switch false")}, {"check", QStringLiteral("check false")}};
        for (const auto& [name, answer] : stops) {
            QVERIFY2(item(name)->hasActiveFocus(), name);
            QTest::keyClick(&window, Qt::Key_Space);
            QCOMPARE(takeLog(), QStringList{answer});
            QTest::keyClick(&window, Qt::Key_Return);
            QCOMPARE(takeLog().size(), 1);
            QTest::keyClick(&window, Qt::Key_A);
            QVERIFY(takeLog().isEmpty());
            QTest::keyClick(&window, Qt::Key_Tab);
        }
    }

    void testMenuRowsCloseTheirMenuBeforeActing() {
        ZaloClient client;
        ThemeManager themeMgr;
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.setData(R"(
import QtQuick
import QtQuick.Layouts
import Zalos
Item {
    id: scene
    width: 640; height: 480
    property string log: ""
    function openAll(): void { mainMenu.open(); subMenu.open(); }
    ZHoverMenu {
        id: mainMenu
        objectName: "mainMenu"
        closeOnLeave: false
        ZMenuRow { objectName: "plainRow"; label: "Fixture"; onTriggered: scene.log += mainMenu.opened ? "open " : "closed " }
        ZMenuRow { objectName: "stayRow"; keepsMenuOpen: true; label: "Fixture"; onTriggered: scene.log += mainMenu.opened ? "open " : "closed " }
    }
    ZSubMenu {
        id: subMenu
        objectName: "subMenu"
        parent: scene
        closeOnLeave: false
        owner: mainMenu
        ZMenuRow { objectName: "subRow"; label: "Fixture"; onTriggered: scene.log += subMenu.opened || mainMenu.opened ? "open " : "closed " }
    }
}
)", QUrl(QStringLiteral("qrc:/qt/qml/Zalos/src/qml/MenuRows.qml")));
        std::unique_ptr<QObject> object(comp.create());
        QVERIFY2(object, qPrintable(comp.errorString()));
        auto* root = qobject_cast<QQuickItem*>(object.get());
        QQuickWindow window;
        window.resize(640, 480);
        root->setParentItem(window.contentItem());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QObject* menu = root->findChild<QObject*>(QStringLiteral("mainMenu"));
        QObject* sub = root->findChild<QObject*>(QStringLiteral("subMenu"));
        QVERIFY(menu && sub);
        const auto trigger = [&](const char* name) {
            QObject* row = root->findChild<QObject*>(QLatin1String(name));
            return row && QMetaObject::invokeMethod(row, "trigger");
        };

        QVERIFY(QMetaObject::invokeMethod(menu, "open"));
        QVERIFY(trigger("stayRow"));
        QVERIFY(menu->property("opened").toBool());
        QVERIFY(trigger("plainRow"));
        QVERIFY(!menu->property("opened").toBool());

        QVERIFY(QMetaObject::invokeMethod(root, "openAll"));
        QVERIFY(menu->property("opened").toBool() && sub->property("opened").toBool());
        QVERIFY(trigger("subRow"));
        QVERIFY(!menu->property("opened").toBool());
        QVERIFY(!sub->property("opened").toBool());
        QCOMPARE(root->property("log").toString(), QStringLiteral("open closed closed "));
    }

    void testSettingsRowPlacesItsControls() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        ZaloClient client;
        ThemeManager themeMgr;
        const auto restore = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        themeMgr.setInterfaceScalePercent(90);
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.setData(R"(
import QtQuick
import Zalos
Item {
    width: 640; height: 640
    SettingsRow { objectName: "row"; width: 480; title: "Tiêu đề mẫu"; subtitle: "Mô tả mẫu đủ dài để xuống dòng khi hàng hẹp lại"
        Rectangle { objectName: "rowControl"; implicitWidth: 200; implicitHeight: 34 } }
    SettingsRow { objectName: "sameText"; y: 200; width: 272; title: "Tiêu đề mẫu"; subtitle: "Mô tả mẫu đủ dài để xuống dòng khi hàng hẹp lại" }
    SettingsRow { objectName: "badge"; y: 320; width: 480; iconName: "timer"; title: "Tiêu đề"
        Rectangle { objectName: "badgeControl"; implicitWidth: 200; implicitHeight: 34 } }
    SettingsRow { objectName: "plain"; y: 440; width: 480; title: "Tiêu đề" }
    SettingsToggleRow { objectName: "toggle"; y: 500; width: 480; title: "Tiêu đề" }
}
)", QUrl(QStringLiteral("qrc:/qt/qml/Zalos/src/qml/SettingsRows.qml")));
        std::unique_ptr<QObject> object(comp.create());
        QVERIFY2(object, qPrintable(comp.errorString()));
        auto* root = qobject_cast<QQuickItem*>(object.get());
        QQuickWindow window;
        window.resize(640, 640);
        root->setParentItem(window.contentItem());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const auto item = [root](const char* name) { return root->findChild<QQuickItem*>(QLatin1String(name)); };
        const auto placed = [&item](const char* control, const char* row) {
            return item(control)->mapRectToItem(item(row), QRectF(0, 0, item(control)->width(), item(control)->height()));
        };

        QQuickItem* row = item("row");
        QTRY_COMPARE(placed("rowControl", "row").right(), 480.0 - 12.0);
        const qreal inlineHeight = row->height();
        QVERIFY(qAbs(placed("rowControl", "row").center().y() - inlineHeight / 2.0) <= 1.0);
        row->setWidth(260);
        QTRY_COMPARE(placed("rowControl", "row").left(), 16.0);
        const qreal textBottom = item("sameText")->height() - 8.0;
        QTRY_VERIFY(placed("rowControl", "row").top() >= textBottom);
        QVERIFY(row->height() > inlineHeight);
        QVERIFY(row->boundingRect().contains(placed("rowControl", "row")));
        row->setWidth(480);
        QTRY_COMPARE(placed("rowControl", "row").right(), 480.0 - 12.0);
        QTRY_COMPARE(row->height(), inlineHeight);

        QTRY_COMPARE(item("badge")->height(), 36.0 + 16.0);
        QCOMPARE(item("plain")->height(), 42.0);
        QCOMPARE(item("toggle")->height(), 42.0);
        TestSupport::waitForUiSettled(&window, 300);
        const QImage shot = window.grabWindow();
        const qreal ratio = shot.width() / qreal(window.width());
        const auto badgeShown = [&](const char* name) {
            const QPointF middle = item(name)->mapToScene(QPointF(0, item(name)->height() / 2.0));
            return shot.pixel((middle + QPointF(26, 12)).toPoint() * ratio) != shot.pixel((middle + QPointF(8, 12)).toPoint() * ratio);
        };
        QVERIFY(badgeShown("badge"));
        QVERIFY(!badgeShown("plain"));
        item("badge")->setWidth(400);
        QTRY_COMPARE(placed("badgeControl", "badge").topLeft(), QPointF(16.0, 8.0 + 36.0 + 12.0));
        QTRY_COMPARE(item("badge")->height(), 36.0 + 12.0 + 34.0 + 16.0);

        row->setWidth(600);
        themeMgr.setInterfaceScalePercent(150);
        QTRY_COMPARE(placed("rowControl", "row").right(), 600.0 - qRound(12.0 * themeMgr.uiScale()));
    }
};

int runUiTests(int argc, char** argv, int shard, int shards) {
    static const QList<QByteArray> heavy{"testSmoothScrollCoversTheSameDistanceAtAnyPace",
                                         "testLayoutsStayInsideWithWideFont",
                                         "testUiGalleryScreenshots",
                                         "testTextFitsAcrossScalesAndDesktopSizes",
                                         "testTextFitsAcrossScalesAndCompactSizes",
                                         "testFadedLayersStayInsideTheirItem"};
    return runShardedSuite<TestSystemUi>(argc, argv, shard, shards, heavy);
}

#include "test_system_ui.moc"
