#include <QTest>
#include <QGuiApplication>
#include <QFont>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QDBusVariant>
#include <QDir>
#include <QMetaProperty>
#include <QQuickWindow>
#include <QScopeGuard>
#include <functional>

#include "core/paint/drawn_item.h"
#include "core/platform/theme_tokens.h"
#include "core/network/zalo_client.h"
#include "core/network/app_preferences.h"
#include "core/platform/sound_preview.h"
#include "core/platform/ui_state.h"
#include "core/offline/offline_store.h"
#include "core/db/sqlite_db.h"
#include "core/platform/theme_manager.h"
#include "core/platform/system_tray.h"
#include "core/crypto/db_cross.h"
#include "core/models/conversation_model.h"
#include "core/models/message_model.h"

using namespace Zalos::Core;
using namespace Zalos::Core::Network;
using namespace Zalos::Core::Platform;
using namespace Zalos::Core::Models;
namespace Db = Zalos::Core::Db;

namespace {

class SavedAppearance {
public:
    SavedAppearance() {
        QSettings settings;
        for (const char* name : {"themeMode", "lightVariant", "darkVariant", "accentPreset", "customAccent",
                                 "cachedAccentColor", "cachedSystemDark"}) {
            const QString key = QStringLiteral("appearance/") + QLatin1String(name);
            m_values.insert(key, settings.value(key));
            settings.remove(key);
        }
    }
    ~SavedAppearance() {
        QSettings settings;
        for (auto it = m_values.cbegin(); it != m_values.cend(); ++it) {
            if (it.value().isValid()) settings.setValue(it.key(), it.value());
            else settings.remove(it.key());
        }
    }
    SavedAppearance(const SavedAppearance&) = delete;
    SavedAppearance& operator=(const SavedAppearance&) = delete;

private:
    QHash<QString, QVariant> m_values;
};

}

class TestE2E : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("Zalos");
        QCoreApplication::setApplicationName("ZalosApp");
        QSettings settings;
        settings.setValue("auth/isLoggedIn", false);
        settings.setValue("auth/userName", "");
        settings.setValue("auth/userPhone", "");
    }

    void cleanupTestCase() {
        QSettings settings;
        settings.setValue("auth/isLoggedIn", false);
        settings.setValue("auth/userName", "");
        settings.setValue("auth/userPhone", "");
    }

    void testThemeManagerModesAndColors() {
        ThemeManager theme;

        theme.setThemeMode(0);
        QCOMPARE(theme.themeMode(), 0);
        QCOMPARE(theme.isDarkMode(), false);
        QCOMPARE(theme.railBackgroundColor(), QColor("#005AE0"));
        QCOMPARE(theme.backgroundColor(), QColor("#F8F9FB"));

        theme.setThemeMode(1);
        QCOMPARE(theme.themeMode(), 1);
        QCOMPARE(theme.isDarkMode(), true);
        QCOMPARE(theme.railBackgroundColor(), QColor("#111317"));
        QCOMPARE(theme.backgroundColor(), QColor("#1F252C"));
        QCOMPARE(theme.chatBubbleMine(), QColor("#1F344D"));

        theme.setThemeMode(2);
        QCOMPARE(theme.themeMode(), 2);
        QVERIFY(theme.accentColor().isValid());
        QVERIFY(theme.backgroundColor().isValid());
        QVERIFY(theme.chatBackgroundColor().isValid());
        QVERIFY(theme.textColor().isValid());
        QVERIFY(theme.railBackgroundColor().isValid());
    }

    void testThemeModeChangeNotifiesOnce() {
        const SavedAppearance savedAppearance;
        ThemeManager theme;
        theme.setThemeMode(ThemeManager::ZaloLight);
        QSignalSpy colors(&theme, &ThemeManager::themeColorsChanged);
        QSignalSpy dark(&theme, &ThemeManager::darkModeChanged);
        const auto paletteFollows = connect(&theme, &ThemeManager::darkModeChanged, &theme, [&theme]() {
            QCOMPARE(QGuiApplication::palette().color(QPalette::Window), theme.backgroundColor());
        });
        QVERIFY(paletteFollows);

        theme.setThemeMode(ThemeManager::ZaloDark);
        QCOMPARE(colors.count(), 1);
        QCOMPARE(dark.count(), 1);
        theme.setThemeMode(ThemeManager::ZaloDark);
        QCOMPARE(colors.count(), 2);
        QCOMPARE(dark.count(), 1);
        theme.setDarkMode(true);
        QCOMPARE(colors.count(), 2);
        theme.setThemeMode(ThemeManager::ZaloLight);
        QCOMPARE(colors.count(), 3);
        QCOMPARE(dark.count(), 2);
    }

    void testThemeVariantsPersistAndStayOutOfSystemTheme() {
        QSettings settings;
        const QVariant savedMode = settings.value("appearance/themeMode");
        const QVariant savedLight = settings.value("appearance/lightVariant");
        const QVariant savedDark = settings.value("appearance/darkVariant");
        settings.remove("appearance/lightVariant");
        settings.setValue("appearance/darkVariant", 9);
        {
            ThemeManager theme;
            QCOMPARE(theme.lightVariant(), int(ThemeManager::LightStandard));
            QCOMPARE(theme.darkVariant(), int(ThemeManager::DarkStandard));

            theme.setThemeMode(ThemeManager::ZaloDark);
            QSignalSpy colors(&theme, &ThemeManager::themeColorsChanged);
            QSignalSpy variants(&theme, &ThemeManager::themeVariantChanged);
            theme.setDarkVariant(ThemeManager::DarkBlack);
            QCOMPARE(variants.count(), 1);
            QCOMPARE(colors.count(), 1);
            QCOMPARE(theme.isDarkMode(), true);
            QCOMPARE(theme.chatBackgroundColor(), QColor("#000000"));
            QCOMPARE(theme.railBackgroundColor(), QColor("#000000"));
            QCOMPARE(QGuiApplication::palette().color(QPalette::Window), theme.backgroundColor());

            theme.setDarkVariant(7);
            theme.setDarkVariant(-1);
            QCOMPARE(theme.darkVariant(), int(ThemeManager::DarkBlack));
            QCOMPARE(variants.count(), 1);

            theme.setLightVariant(ThemeManager::LightSoft);
            QCOMPARE(variants.count(), 2);
            QCOMPARE(colors.count(), 1);
            QCOMPARE(theme.chatBackgroundColor(), QColor("#000000"));

            theme.setThemeMode(ThemeManager::ZaloLight);
            QCOMPARE(theme.isDarkMode(), false);
            QCOMPARE(theme.backgroundColor(), QColor("#FFFDF9"));
            theme.setThemeMode(ThemeManager::ZaloDark);
            QCOMPARE(theme.chatBackgroundColor(), QColor("#000000"));

            QCOMPARE(theme.previewColor(ThemeManager::ZaloLight, ThemeManager::LightStandard, "surface"), QColor("#F8F9FB"));
            QCOMPARE(theme.previewColor(ThemeManager::ZaloDark, ThemeManager::DarkStandard, "chat"), QColor("#0E1115"));
            QCOMPARE(theme.previewColor(ThemeManager::ZaloDark, ThemeManager::DarkBlack, "rail"), QColor("#000000"));
            QVERIFY(!theme.previewColor(ThemeManager::SystemTheme, 0, "chat").isValid());
            QVERIFY(!theme.previewColor(ThemeManager::ZaloDark, 0, "unknown").isValid());

            QPalette light;
            light.setColor(QPalette::Window, QColor("#FFFFFF"));
            light.setColor(QPalette::Base, QColor("#FFFFFF"));
            light.setColor(QPalette::WindowText, QColor("#111111"));
            light.setColor(QPalette::Text, QColor("#111111"));
            theme.setThemeMode(ThemeManager::SystemTheme);
            theme.setSystemPaletteForTesting(light);
            const QColor chatWithVariants = theme.chatBackgroundColor();
            const QColor textWithVariants = theme.textColor();
            const QColor bubbleWithVariants = theme.chatBubbleMine();
            theme.setLightVariant(ThemeManager::LightStandard);
            theme.setDarkVariant(ThemeManager::DarkStandard);
            QCOMPARE(theme.chatBackgroundColor(), chatWithVariants);
            QCOMPARE(theme.textColor(), textWithVariants);
            QCOMPARE(theme.chatBubbleMine(), bubbleWithVariants);
            theme.setLightVariant(ThemeManager::LightHighContrast);
            theme.setDarkVariant(ThemeManager::DarkBlack);
        }
        {
            ThemeManager reloaded;
            QCOMPARE(reloaded.lightVariant(), int(ThemeManager::LightHighContrast));
            QCOMPARE(reloaded.darkVariant(), int(ThemeManager::DarkBlack));
        }
        const auto put = [&settings](const char* key, const QVariant& v) {
            if (v.isValid()) settings.setValue(key, v);
            else settings.remove(key);
        };
        put("appearance/themeMode", savedMode);
        put("appearance/lightVariant", savedLight);
        put("appearance/darkVariant", savedDark);
    }

    void testThemeColorsFollowEveryInput() {
        const SavedAppearance savedAppearance;
        QSettings settings;
        const auto palette = [](const char* window, const char* base, const char* alternate, const char* text, const char* button) {
            QPalette pal;
            pal.setColor(QPalette::Window, QColor(QLatin1String(window)));
            pal.setColor(QPalette::Base, QColor(QLatin1String(base)));
            pal.setColor(QPalette::AlternateBase, QColor(QLatin1String(alternate)));
            pal.setColor(QPalette::WindowText, QColor(QLatin1String(text)));
            pal.setColor(QPalette::Text, QColor(QLatin1String(text)));
            pal.setColor(QPalette::PlaceholderText, QColor(QLatin1String(text)));
            pal.setColor(QPalette::Button, QColor(QLatin1String(button)));
            pal.setColor(QPalette::ButtonText, QColor(QLatin1String(text)));
            pal.setColor(QPalette::Highlight, QColor(QStringLiteral("#3DAEE9")));
            return pal;
        };
        const auto snapshot = [](const ThemeManager& theme) {
            QMap<QString, QColor> colors;
            const QMetaObject* meta = theme.metaObject();
            for (int i = meta->propertyOffset(); i < meta->propertyCount(); ++i) {
                const QMetaProperty property = meta->property(i);
                const QByteArrayView name(property.name());
                if (name.startsWith("lightPreview") || name.startsWith("darkPreview")) continue;
                if (property.metaType() == QMetaType::fromType<QColor>())
                    colors.insert(QString::fromLatin1(property.name()), property.read(&theme).value<QColor>());
            }
            const std::initializer_list<std::pair<const char*, QColor (ThemeManager::*)() const>> drawnOnly{
                {"pinnedHoverColor", &ThemeManager::pinnedHoverColor},
                {"disabledButtonFillColor", &ThemeManager::disabledButtonFillColor},
                {"disabledButtonTextColor", &ThemeManager::disabledButtonTextColor},
                {"secondaryButtonFillColor", &ThemeManager::secondaryButtonFillColor},
                {"secondaryButtonHoverColor", &ThemeManager::secondaryButtonHoverColor},
                {"secondaryButtonBorderColor", &ThemeManager::secondaryButtonBorderColor},
                {"secondaryButtonTextColor", &ThemeManager::secondaryButtonTextColor},
                {"tonalButtonFillColor", &ThemeManager::tonalButtonFillColor},
                {"tonalButtonHoverColor", &ThemeManager::tonalButtonHoverColor},
                {"tonalButtonTextColor", &ThemeManager::tonalButtonTextColor}};
            for (const auto& [name, read] : drawnOnly) colors.insert(QString::fromLatin1(name), (theme.*read)());
            return colors;
        };
        const auto portal = [](ThemeManager& theme, const QString& key, const QVariant& value) {
            theme.onPortalSettingChanged(QStringLiteral("org.freedesktop.appearance"), key, QDBusVariant(value));
        };
        const QString accentKey = QStringLiteral("accent-color");
        const QString schemeKey = QStringLiteral("color-scheme");
        const QPalette dark = palette("#232629", "#1B1E20", "#2F343A", "#EFF0F1", "#31363B");
        QPalette system = palette("#FFFFFF", "#FFFFFF", "#EEEEEE", "#111111", "#F0F0F0");
        QVariantList accent{0.2, 0.4, 0.8};
        bool gtk = false;
        bool systemDark = false;
        {
            ThemeManager theme;
            const auto prime = [&theme, &snapshot]() { snapshot(theme); };
            connect(&theme, &ThemeManager::themeModeChanged, &theme, prime);
            connect(&theme, &ThemeManager::darkModeChanged, &theme, prime);
            connect(&theme, &ThemeManager::themeVariantChanged, &theme, prime);
            connect(&theme, &ThemeManager::accentPresetChanged, &theme, prime);
            connect(&theme, &ThemeManager::systemAccentColorChanged, &theme, prime);
            connect(&theme, &ThemeManager::systemPreviewChanged, &theme, prime);
            const auto applyPalette = [&](const QPalette& next, bool isDark) {
                system = next;
                systemDark = isDark;
                theme.setSystemPaletteForTesting(system);
            };
            const auto applyGtk = [&](bool on) {
                gtk = on;
                theme.setGtkEnvironmentForTesting(on);
            };
            const auto applyAccent = [&](const QVariantList& next) {
                accent = next;
                portal(theme, accentKey, accent);
            };
            const auto applyScheme = [&](bool isDark) {
                systemDark = isDark;
                portal(theme, schemeKey, QVariant(uint(isDark ? 1 : 2)));
            };
            theme.setThemeMode(ThemeManager::SystemTheme);
            applyPalette(system, false);
            applyGtk(false);
            applyAccent(accent);

            struct Step {
                QString name;
                std::function<void()> apply;
                QStringList follows;
            };
            const QPalette warm = palette("#FBF1E0", "#FFFDF5", "#EADFC8", "#3A2A10", "#E8D8B8");
            QPalette edited = warm;
            edited.setColor(QPalette::WindowText, QColor(QStringLiteral("#004020")));
            const QList<Step> steps{
                {QStringLiteral("system palette"), [&]() { applyPalette(warm, false); },
                 {QStringLiteral("surfaceColor"), QStringLiteral("textColor"), QStringLiteral("secondaryTextColor"),
                  QStringLiteral("cardBackgroundColor"), QStringLiteral("chatBackgroundColor")}},
                {QStringLiteral("one palette role"), [&]() { applyPalette(edited, false); }, {QStringLiteral("textColor")}},
                {QStringLiteral("system accent"), [&]() { applyAccent({0.8, 0.2, 0.2}); },
                 {QStringLiteral("accentColor"), QStringLiteral("accentTonalTextColor"), QStringLiteral("railBackgroundColor")}},
                {QStringLiteral("gtk on"), [&]() { applyGtk(true); }, {QStringLiteral("buttonFillColor")}},
                {QStringLiteral("gtk off"), [&]() { applyGtk(false); }, {QStringLiteral("buttonFillColor")}},
                {QStringLiteral("dark palette"), [&]() { applyPalette(dark, true); },
                 {QStringLiteral("textColor"), QStringLiteral("placeholderColor"), QStringLiteral("chatBubbleTheir"),
                  QStringLiteral("inputFillColor"), QStringLiteral("secondaryButtonTextColor")}},
                {QStringLiteral("system scheme"), [&]() { applyScheme(false); },
                 {QStringLiteral("textColor"), QStringLiteral("surfaceColor")}},
                {QStringLiteral("light mode"), [&]() { theme.setThemeMode(ThemeManager::ZaloLight); },
                 {QStringLiteral("accentColor"), QStringLiteral("surfaceColor")}},
                {QStringLiteral("accent preset"), [&]() { theme.setAccentPreset(QStringLiteral("rose")); },
                 {QStringLiteral("accentColor"), QStringLiteral("accentTonalTextColor"), QStringLiteral("railBackgroundColor")}},
                {QStringLiteral("custom accent"), [&]() { theme.setCustomAccent(QStringLiteral("#FFF700")); },
                 {QStringLiteral("accentColor"), QStringLiteral("selectedColor")}},
                {QStringLiteral("custom accent again"), [&]() { theme.setCustomAccent(QStringLiteral("#1B1B5E")); },
                 {QStringLiteral("accentColor"), QStringLiteral("linkColor")}},
                {QStringLiteral("light variant"), [&]() { theme.setLightVariant(ThemeManager::LightAtmosphere); },
                 {QStringLiteral("surfaceColor"), QStringLiteral("inputFillColor")}},
                {QStringLiteral("dark mode"), [&]() { theme.setThemeMode(ThemeManager::ZaloDark); },
                 {QStringLiteral("accentColor"), QStringLiteral("textColor")}},
                {QStringLiteral("dark variant"), [&]() { theme.setDarkVariant(ThemeManager::DarkMidnight); },
                 {QStringLiteral("surfaceColor"), QStringLiteral("cardBackgroundColor")}},
                {QStringLiteral("default accent"), [&]() { theme.setAccentPreset(QStringLiteral("blue")); },
                 {QStringLiteral("accentColor")}},
                {QStringLiteral("system mode"), [&]() { theme.setThemeMode(ThemeManager::SystemTheme); },
                 {QStringLiteral("surfaceColor"), QStringLiteral("textColor")}},
            };
            for (const Step& step : steps) {
                const QMap<QString, QColor> before = snapshot(theme);
                step.apply();
                const QMap<QString, QColor> after = snapshot(theme);
                for (const QString& name : step.follows)
                    QVERIFY2(after.value(name) != before.value(name), qPrintable(step.name + QStringLiteral(": ") + name));

                settings.sync();
                ThemeManager fresh;
                fresh.setSystemPaletteForTesting(system);
                fresh.setGtkEnvironmentForTesting(gtk);
                portal(fresh, accentKey, accent);
                portal(fresh, schemeKey, QVariant(uint(systemDark ? 1 : 2)));
                QCOMPARE(fresh.isDarkMode(), theme.isDarkMode());
                const QMap<QString, QColor> expected = snapshot(fresh);
                for (auto it = expected.cbegin(); it != expected.cend(); ++it)
                    QVERIFY2(after.value(it.key()) == it.value(), qPrintable(step.name + QStringLiteral(": ") + it.key()));
            }
        }
    }

    void testReducedMotionSkipsAnimations() {
        class FadeProbe : public Zalos::Core::Paint::DrawnItem {
        public:
            Zalos::Core::Paint::Tween fade;
            int frames{0};
            void start(qreal target) { run(fade, target, 5000); }

        protected:
            bool animating() const override { return fade.running(); }
            void frame() override { ++frames; }
        };
        QTemporaryDir home;
        QVERIFY(home.isValid());
        QVERIFY(QDir(home.path()).mkpath(QStringLiteral(".config/gtk-3.0")));
        const auto writeAnimations = [&home](const QByteArray& enabled) {
            QFile file(home.filePath(QStringLiteral(".config/gtk-3.0/settings.ini")));
            return file.open(QIODevice::WriteOnly | QIODevice::Truncate)
                   && file.write("[Settings]\ngtk-enable-animations=" + enabled + "\n") > 0;
        };
        const QByteArray realHome = qgetenv("HOME");
        const auto restoreHome = qScopeGuard([&realHome]() { qputenv("HOME", realHome); });
        qputenv("HOME", home.path().toUtf8());
        QVERIFY(writeAnimations("false"));
        {
            const ThemeManager still;
            QTRY_VERIFY(still.reducedMotion());
        }
        QVERIFY(writeAnimations("true"));
        ThemeManager theme;
        QVERIFY(!theme.reducedMotion());
        const Zalos::Core::Platform::ThemeTokens tokens;
        QSignalSpy changes(&tokens, &Zalos::Core::Platform::ThemeTokens::motionChanged);
        QQuickWindow window;
        window.resize(100, 100);
        FadeProbe probe;
        probe.setParentItem(window.contentItem());
        QCOMPARE(tokens.motion(), 1);
        probe.start(1.0);
        QVERIFY(probe.fade.running());
        QVERIFY(probe.fade.value() < 1.0);

        theme.onPortalSettingChanged(QStringLiteral("org.freedesktop.appearance"), QStringLiteral("reduced-motion"), QDBusVariant(1u));
        QVERIFY(theme.reducedMotion());
        QCOMPARE(tokens.motion(), 0);
        QCOMPARE(changes.count(), 1);
        probe.start(0.0);
        QVERIFY(!probe.fade.running());
        QCOMPARE(probe.fade.value(), 0.0);
        const int before = probe.frames;
        QTRY_VERIFY(probe.frames > before);

        theme.onPortalSettingChanged(QStringLiteral("org.freedesktop.appearance"), QStringLiteral("reduced-motion"), QDBusVariant(0u));
        QTRY_VERIFY(!theme.reducedMotion());
        QCOMPARE(tokens.motion(), 1);
    }

    void testThemeColorsFollowDesktopColorFile() {
        const SavedAppearance savedAppearance;
        QTemporaryDir home;
        QVERIFY(home.isValid());
        QVERIFY(QDir(home.path()).mkpath(QStringLiteral(".config")));
        const auto writeColors = [&home](const QByteArray& window, const QByteArray& text) {
            QFile file(home.filePath(QStringLiteral(".config/kdeglobals")));
            return file.open(QIODevice::WriteOnly | QIODevice::Truncate)
                   && file.write("[Colors:Window]\nBackgroundNormal=" + window + "\nForegroundNormal=" + text + "\n") > 0;
        };
        const QByteArray realHome = qgetenv("HOME");
        const auto restoreHome = qScopeGuard([&realHome]() { qputenv("HOME", realHome); });
        qputenv("HOME", home.path().toUtf8());
        QVERIFY(writeColors("250,240,230", "20,20,20"));
        ThemeManager theme;
        theme.setThemeMode(ThemeManager::SystemTheme);
        QCOMPARE(theme.surfaceColor(), QColor(250, 240, 230));
        QCOMPARE(theme.textColor(), QColor(20, 20, 20));

        theme.setThemeMode(ThemeManager::ZaloDark);
        QSignalSpy colors(&theme, &ThemeManager::themeColorsChanged);
        QSignalSpy dark(&theme, &ThemeManager::darkModeChanged);
        theme.setThemeMode(ThemeManager::SystemTheme);
        QCOMPARE(colors.count(), 1);
        QCOMPARE(dark.count(), 1);
        QCOMPARE(theme.isDarkMode(), false);
        QCOMPARE(QGuiApplication::palette().color(QPalette::Window), theme.backgroundColor());

        QVERIFY(writeColors("240,230,250", "0,60,30"));
        QTRY_COMPARE_WITH_TIMEOUT(theme.surfaceColor(), QColor(240, 230, 250), 5000);
        QCOMPARE(theme.textColor(), QColor(0, 60, 30));
    }

    void testSystemFontInheritance() {
        ThemeManager theme;
        QSignalSpy spy(&theme, &ThemeManager::systemFontFamilyChanged);

        QString initialFont = theme.systemFontFamily();
        QVERIFY(!initialFont.isEmpty());

        theme.setSystemFontFamily("Cantarell");
        QCOMPARE(theme.systemFontFamily(), QString("Cantarell"));
        QCOMPARE(QGuiApplication::font().family(), QString("Cantarell"));
        QCOMPARE(spy.count(), 1);

        theme.setSystemFontFamily("Inter");
        QCOMPARE(theme.systemFontFamily(), QString("Inter"));
        QCOMPARE(QGuiApplication::font().family(), QString("Inter"));
        QCOMPARE(spy.count(), 2);
    }

    void testAuthLifecycle() {
        ZaloClient client;
        QCOMPARE(client.isLoggedIn(), false);

        client.clearLoginError();
        QCOMPARE(client.hasLoginError(), false);

        QSignalSpy logoutSpy(&client, &ZaloClient::loginStateChanged);
        client.logout();
        QCOMPARE(client.isLoggedIn(), false);
        QCOMPARE(client.currentConversationId(), QString(""));
        QCOMPARE(client.conversationModel()->rowCount(), 0);
        QCOMPARE(logoutSpy.count(), 1);
    }

    void testConversationNavigation() {
        ZaloClient client;
        auto convModel = client.conversationModel();
        QVERIFY(convModel != nullptr);

        convModel->setCategoryFilter("");
        convModel->addConversation({
            .id = "test-1", .name = "Hỗ trợ khách hàng", .lastMessage = "Xin chào", .timestampStr = "10:00",
            .isOnline = true
        });
        convModel->addConversation({
            .id = "test-2", .name = "Thông báo tiện ích", .lastMessage = "Tin mới", .timestampStr = "09:00",
            .category = "other", .isOnline = true
        });
        QCOMPARE(convModel->rowCount(), 2);

        convModel->setCategoryFilter("priority");
        QCOMPARE(convModel->activeCategory(), QString("priority"));
        int priorityCount = convModel->rowCount();
        QCOMPARE(priorityCount, 1);

        convModel->setCategoryFilter("other");
        QCOMPARE(convModel->activeCategory(), QString("other"));
        int otherCount = convModel->rowCount();
        QCOMPARE(otherCount, 1);

        convModel->setCategoryFilter("");
        QCOMPARE(convModel->activeCategory(), QString(""));
        QCOMPARE(convModel->rowCount(), priorityCount + otherCount);

        convModel->setSearchFilter("Hỗ trợ");
        QCOMPARE(convModel->rowCount(), 1);
        convModel->setSearchFilter("");
    }

    void testChatAndMessageSending() {
        ZaloClient client;
        auto msgModel = client.messageModel();
        QVERIFY(msgModel != nullptr);

        client.selectConversation("cloud-me", "My Documents", "qrc:/Zalos/assets/icons/zalos.svg");
        QCOMPARE(client.currentConversationId(), QString("cloud-me"));
        QCOMPARE(client.currentConversationName(), QString("My Documents"));

        int initialMsgCount = msgModel->rowCount();
        QVERIFY(initialMsgCount >= 0);

        QSignalSpy sendSpy(&client, &ZaloClient::messageSent);
        client.sendMessage("Ghi chú tài liệu cá nhân trên Cloud");
        QCOMPARE(sendSpy.count(), 1);
        QCOMPARE(msgModel->rowCount(), initialMsgCount + 1);

        QModelIndex lastIdx = msgModel->index(initialMsgCount);
        QCOMPARE(msgModel->data(lastIdx, MessageModel::TextRole).toString(),
                 QString("Ghi chú tài liệu cá nhân trên Cloud"));
        QCOMPARE(msgModel->data(lastIdx, MessageModel::IsMineRole).toBool(), true);

        QSignalSpy noticeSpy(&client, &ZaloClient::notice);
        client.sendAttachment("image", "photo.png", "");
        QCOMPARE(noticeSpy.count(), 1);
        QCOMPARE(msgModel->rowCount(), initialMsgCount + 1);

        client.openWelcomeScreen();
        QCOMPARE(client.currentConversationId(), QString(""));
    }

    void testZaPrivacyFeatures() {
        ZaloClient client;

        client.settings()->setBlockTyping(true);
        QCOMPARE(client.settings()->blockTyping(), true);
        client.settings()->setBlockTyping(false);
        QCOMPARE(client.settings()->blockTyping(), false);

        client.settings()->setBlockDelivered(true);
        QCOMPARE(client.settings()->blockDelivered(), true);
        client.settings()->setBlockDelivered(false);
        QCOMPARE(client.settings()->blockDelivered(), false);

        client.settings()->setBlockSeen(true);
        QCOMPARE(client.settings()->blockSeen(), true);
        client.settings()->setBlockSeen(false);
        QCOMPARE(client.settings()->blockSeen(), false);

    }

    void testZaSoundsFeatures() {
        ZaloClient client;

        client.settings()->setSelectedRingtone("ring1");
        QCOMPARE(client.settings()->selectedRingtone(), QString("ring1"));

        client.settings()->setSelectedNotiSound("ding");
        QCOMPARE(client.settings()->selectedNotiSound(), QString("ding"));

        client.soundPreview()->play("ringtone", "ring1");
        QCOMPARE(client.soundPreview()->playing(), true);
        QCOMPARE(client.soundPreview()->sound(), QString("ring1"));

        client.soundPreview()->stop();
        QCOMPARE(client.soundPreview()->playing(), false);
    }

    void testModals() {
        ZaloClient client;

        client.openSettings("appearance");
        QCOMPARE(client.ui()->showSettingsModal(), true);
        QCOMPARE(client.ui()->settingsInitialTab(), QString("appearance"));
        client.ui()->closeSettings();
        QCOMPARE(client.ui()->showSettingsModal(), false);

        client.viewProfile(client.myUid());
        QCOMPARE(client.ui()->showUserProfileModal(), true);
        client.ui()->setShowUserProfileModal(false);
        QCOMPARE(client.ui()->showUserProfileModal(), false);
    }

    void testSystemTraySync() {
        SystemTrayController tray;
        tray.setUnreadCount(5);
        tray.setUnreadCount(99);
        tray.setUnreadCount(100);
        tray.setUnreadCount(150, true);
        tray.setUnreadCount(0);
    }

    void testMergeLegacySnapshotWithoutSeenUidsOrExpireOn() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString legacyPath = tmp.filePath("legacy.db");
        {
            auto db = Db::Database::open(legacyPath, Db::OpenMode::ReadWriteCreate);
            QVERIFY(db.isOpen());
            Db::Query q(db);
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE conversations (id TEXT PRIMARY KEY, name TEXT, last_message TEXT, "
                           "timestamp_str TEXT, unread_count INTEGER DEFAULT 0, is_online INTEGER DEFAULT 0, "
                           "is_pinned INTEGER DEFAULT 0, avatar_url TEXT, category TEXT DEFAULT 'all', "
                           "sender_prefix TEXT DEFAULT '', last_ts INTEGER DEFAULT 0, is_group INTEGER DEFAULT 0, "
                           "is_muted INTEGER DEFAULT 0, member_count INTEGER DEFAULT 0);")));
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE profiles (id TEXT PRIMARY KEY, name TEXT, avatar TEXT, "
                           "is_group INTEGER DEFAULT 0, member_count INTEGER DEFAULT 0, is_friend INTEGER DEFAULT 0);")));
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE read_points (conv_id TEXT PRIMARY KEY, msg_id TEXT NOT NULL);")));
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE reactions (msg_id TEXT NOT NULL, uid TEXT NOT NULL, icon TEXT NOT NULL, "
                           "ts INTEGER DEFAULT 0, PRIMARY KEY (msg_id, uid));")));
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE reaction_events (msg_id TEXT NOT NULL, uid TEXT NOT NULL, icon TEXT NOT NULL, "
                           "event_id TEXT NOT NULL, ts INTEGER DEFAULT 0, PRIMARY KEY (msg_id, event_id));")));
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE unread_reactions (conv_id TEXT NOT NULL, msg_id TEXT NOT NULL, "
                           "event_id TEXT NOT NULL, uid TEXT NOT NULL, icon TEXT NOT NULL, ts INTEGER DEFAULT 0, "
                           "PRIMARY KEY (conv_id, msg_id, event_id));")));
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE messages (id TEXT PRIMARY KEY, conv_id TEXT, sender_name TEXT, text TEXT, "
                           "time_str TEXT, is_mine INTEGER, is_e2ee INTEGER, reaction TEXT, message_type TEXT, "
                           "media_url TEXT, ts INTEGER, sender_id TEXT DEFAULT '', sender_avatar TEXT DEFAULT '', "
                           "status TEXT DEFAULT '', is_recalled INTEGER DEFAULT 0, cli_msg_id TEXT DEFAULT '', "
                           "quote_msg_id TEXT DEFAULT '', quote_sender TEXT DEFAULT '', quote_text TEXT DEFAULT '', "
                           "is_group INTEGER DEFAULT 0, raw BLOB, href TEXT DEFAULT '', file_size INTEGER DEFAULT 0);")));
            QVERIFY(q.exec(QStringLiteral("INSERT INTO conversations (id, name, last_message, timestamp_str, last_ts) "
                           "VALUES ('c-legacy', 'Legacy', 'hi', '10:00', 1000);")));
            QVERIFY(q.exec(QStringLiteral("INSERT INTO profiles (id, name, avatar) VALUES ('c-legacy', 'Legacy', '');")));
            QVERIFY(q.exec(QStringLiteral("INSERT INTO messages (id, conv_id, sender_name, text, time_str, is_mine, is_e2ee, "
                           "reaction, message_type, media_url, ts, sender_id, status) "
                           "VALUES ('m-legacy-1', 'c-legacy', 'Legacy', 'hi', '10:00', 0, 0, '', 'text', '', 1000, 'c-legacy', '');")));
            q.finish();
            db.close();
        }

        Zalos::Core::Offline::ZaloOfflineStore store;
        QVERIFY(store.initializeDatabase(tmp.filePath("live.db")));
        const auto res = store.mergeFromSnapshot(legacyPath);
        QVERIFY2(res.ok, qPrintable(res.error));
        QCOMPARE(res.conversationsAdded, 1);
        QCOMPARE(res.messagesAdded, 1);
        const auto loaded = store.loadMessages("c-legacy");
        QCOMPARE(loaded.size(), 1);
        QCOMPARE(loaded.first().id, QString("m-legacy-1"));
        QCOMPARE(loaded.first().text, QString("hi"));
    }

    void testMergeUnionsSeenUidsAndUpgradesStatus() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        Zalos::Core::Offline::ZaloOfflineStore store;
        QVERIFY(store.initializeDatabase(tmp.filePath("live.db")));

        MessageItem m1;
        m1.id = "m-seen-1";
        m1.senderId = "me";
        m1.text = "hello";
        m1.isMine = true;
        m1.ts = 1000;
        m1.setStatus(u"delivered");
        m1.setSeenUids({"101", "102"});
        QVERIFY(store.saveMessage("g-seen", m1, {}, true));

        m1.setSeenUids({"0", "102", "103"});
        QVERIFY(store.saveMessage("g-seen", m1, {}, true));

        MessageItem m2;
        m2.id = "m-seen-2";
        m2.senderId = "me";
        m2.text = "second";
        m2.isMine = true;
        m2.ts = 2000;
        m2.setStatus(u"sent");
        QVERIFY(store.saveMessage("g-seen", m2, {}, true));

        const QString snapPath = tmp.filePath("snap.db");
        {
            Zalos::Core::Offline::ZaloOfflineStore snap;
            QVERIFY(snap.initializeDatabase(snapPath));
            MessageItem sm1 = m1;
            sm1.setStatus(u"sent");
            sm1.setSeenUids({"104", "101", "0"});
            QVERIFY(snap.saveMessage("g-seen", sm1, {}, true));

            MessageItem sm2 = m2;
            sm2.setStatus(u"seen");
            sm2.setSeenUids({});
            QVERIFY(snap.saveMessage("g-seen", sm2, {}, true));
        }

        const auto res = store.mergeFromSnapshot(snapPath);
        QVERIFY2(res.ok, qPrintable(res.error));

        const auto loaded = store.loadMessages("g-seen");
        QCOMPARE(loaded.size(), 2);
        QCOMPARE(loaded[0].id, QString("m-seen-1"));
        QCOMPARE(loaded[0].seenUids(), QStringList({"101", "102", "103", "104"}));
        QCOMPARE(loaded[0].status(), QString("seen"));
        QCOMPARE(loaded[1].id, QString("m-seen-2"));
        QCOMPARE(loaded[1].status(), QString("seen"));
    }

    void testRecentUnreadReactionsCarryMessageText() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        Zalos::Core::Offline::ZaloOfflineStore store;
        QVERIFY(store.initializeDatabase(tmp.filePath("live.db")));

        MessageItem message;
        message.id = "9001";
        message.senderId = "me";
        message.text = "Fixture reacted text";
        message.isMine = true;
        message.ts = 1000;
        QVERIFY(store.saveMessage("u-react", message, {}, false));
        QVERIFY(store.addUnreadReaction("u-react", "9001", "e-1", "u-peer", "/-heart", 3000));
        QVERIFY(store.addUnreadReaction("u-react", "9002", "e-2", "u-peer", "/-heart", 2000));

        const auto rows = store.recentUnreadReactions(5);
        QCOMPARE(rows.size(), 2);
        QCOMPARE(rows[0].reaction.msgId, QString("9001"));
        QCOMPARE(rows[0].messageText, QString("Fixture reacted text"));
        QCOMPARE(rows[0].reaction.msgTs, qint64(1000));
        QVERIFY(rows[1].messageText.isEmpty());
        QCOMPARE(rows[1].reaction.msgTs, qint64(2000));
    }

    void testMarkDirectSeenUpTo() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        Zalos::Core::Offline::ZaloOfflineStore store;
        QVERIFY(store.initializeDatabase(tmp.filePath("live.db")));

        auto makeMsg = [](const QString& id, qint64 ts, bool mine, const QString& status) {
            MessageItem m;
            m.id = id;
            m.ts = ts;
            m.isMine = mine;
            m.senderId = mine ? QString("me") : QString("peer");
            m.text = id;
            m.setStatus(status);
            return m;
        };
        QVERIFY(store.saveMessage("u-peer", makeMsg("d1", 1000, true, "sent"), {}, false));
        QVERIFY(store.saveMessage("u-peer", makeMsg("d2", 2000, true, "delivered"), {}, false));
        QVERIFY(store.saveMessage("u-peer", makeMsg("d3", 3000, true, "sent"), {}, false));
        QVERIFY(store.saveMessage("u-peer", makeMsg("d4", 1500, false, "delivered"), {}, false));

        QVERIFY(store.markDirectSeenUpTo("u-peer", "d2"));

        const auto loaded = store.loadMessages("u-peer");
        QCOMPARE(loaded.size(), 4);
        QHash<QString, QString> statuses;
        for (const auto& m : loaded) statuses.insert(m.id, m.status());
        QCOMPARE(statuses.value("d1"), QString("seen"));
        QCOMPARE(statuses.value("d2"), QString("seen"));
        QCOMPARE(statuses.value("d3"), QString("sent"));
        QCOMPARE(statuses.value("d4"), QString("delivered"));
    }
};

QTEST_MAIN(TestE2E)
#include "test_e2e.moc"
