#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QHoverEvent>
#include <QImage>
#include <QPainter>
#include <QPalette>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickAsyncImageProvider>
#include <QQuickImageProvider>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGNode>
#include <QSGRendererInterface>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <functional>
#include <memory>
#include <vector>

#include "core/paint/avatar_item.h"
#include "core/paint/emoji_row_item.h"
#include "core/paint/pane_splitter_item.h"
#include "core/paint/person_row_item.h"
#include "core/paint/scene_paint.h"
#include "core/platform/avatar_image_provider.h"
#include "core/platform/icon_image_provider.h"
#include "core/platform/render_settings.h"
#include "core/platform/theme_manager.h"
#include "test_avatar_pixels.h"

using namespace Zalos::Core::Paint;
using namespace Zalos::Core::Platform;

namespace {

class BoxProbe : public QQuickItem {
public:
    BoxProbe(QQuickItem* parent, const QRectF& rect, const ScenePaint::BoxStyle& style)
        : QQuickItem(parent), m_rect(rect), m_style(style) {
        setFlag(ItemHasContents, true);
        setSize(QSizeF(rect.right() + 16.0, rect.bottom() + 16.0));
    }

protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) override {
        delete oldNode;
        auto* root = new QSGNode;
        ScenePaint::addBox(root, window(), m_rect, m_style, ScenePaint::pixelRatio(this));
        return root;
    }

private:
    QRectF m_rect;
    ScenePaint::BoxStyle m_style;
};

class TestAvatarItem : public AvatarItem {
public:
    using AvatarItem::AvatarItem;
    void complete() { componentComplete(); }
    void triggerReleaseResources() { releaseResources(); }
};

class CountingAvatarProvider : public QQuickImageProvider {
public:
    explicit CountingAvatarProvider(std::shared_ptr<QStringList> requests)
        : QQuickImageProvider(QQuickImageProvider::Image), m_requests(std::move(requests)) {}

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override {
        m_requests->append(id);
        QImage image(requestedSize, QImage::Format_ARGB32_Premultiplied);
        image.fill(QColor(0x22, 0x66, 0xCC));
        if (size) *size = image.size();
        return image;
    }

private:
    std::shared_ptr<QStringList> m_requests;
};

QVariantList avatarMembers(const QString& prefix, int count) {
    QVariantList members;
    for (int i = 0; i < count; ++i) {
        members.append(QVariantMap{{QStringLiteral("name"), QStringLiteral("Member %1").arg(i)},
                                   {QStringLiteral("avatar"), QStringLiteral("https://example.invalid/%1-%2.png").arg(prefix).arg(i)}});
    }
    return members;
}

const QColor kPhotoColor(0x22, 0x66, 0xCC);
const QColor kBehindColor(0x8A, 0x2B, 0xE2);

class LatePhoto : public QQuickImageResponse {
public:
    LatePhoto(const QSize& size, int delayMs) : m_size(size) {
        QTimer::singleShot(delayMs, this, &QQuickImageResponse::finished);
    }
    QQuickTextureFactory* textureFactory() const override {
        QImage image(m_size, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(Qt::NoPen);
        painter.setBrush(kPhotoColor);
        painter.drawEllipse(QRectF(QPointF(0.0, 0.0), QSizeF(m_size)));
        return QQuickTextureFactory::textureFactoryForImage(image);
    }

private:
    QSize m_size;
};

class PhotoProvider : public QQuickAsyncImageProvider {
public:
    QQuickImageResponse* requestImageResponse(const QString& id, const QSize& size) override {
        return new LatePhoto(size, id.contains(QStringLiteral("late")) ? 200 : 0);
    }
};

struct AvatarBoard {
    QQuickWindow window;
    QQuickItem stage;
    QHash<QString, TestAvatarItem*> avatars;

    explicit AvatarBoard(QQmlEngine& engine) {
        window.setColor(kBehindColor);
        window.resize(760, 520);
        window.show();
        stage.setParentItem(window.contentItem());
        QQmlEngine::setContextForObject(&stage, engine.rootContext());
        const auto add = [this](const QString& key, const QString& url, int members, const QVariantList& people, bool online) {
            auto* avatar = new TestAvatarItem(&stage);
            const int at = int(avatars.size());
            avatar->setPosition(QPointF(10.0 + 120.0 * (at % 6), 10.0 + 120.0 * (at / 6)));
            avatar->setAvatarSize(at % 2 == 0 ? 44 : 48);
            avatar->setName(QStringLiteral("Fixture Person"));
            avatar->setShowStatusDot(true);
            avatar->setShowOfflineDot(true);
            avatar->setIsOnline(online);
            avatar->setPeople(url, members > 0, members, people);
            avatar->complete();
            avatars.insert(key, avatar);
        };
        const auto url = [](const char* name) { return QStringLiteral("https://example.invalid/%1.png").arg(QLatin1String(name)); };
        const auto nameless = [](int count) {
            QVariantList people;
            for (int i = 0; i < count; ++i) people.append(QVariantMap{{QStringLiteral("name"), QStringLiteral("Member %1").arg(i)}, {QStringLiteral("avatar"), QString()}});
            return people;
        };
        add(QStringLiteral("initials online"), {}, 0, {}, true);
        add(QStringLiteral("initials offline"), {}, 0, {}, false);
        add(QStringLiteral("photo online"), url("quick"), 0, {}, true);
        add(QStringLiteral("photo offline"), url("quick"), 0, {}, false);
        add(QStringLiteral("late photo"), url("late"), 0, {}, true);
        add(QStringLiteral("verified photo"), url("quick"), 0, {}, false);
        avatars.value(QStringLiteral("verified photo"))->setIsVerified(true);
        add(QStringLiteral("verified initials"), {}, 0, {}, false);
        avatars.value(QStringLiteral("verified initials"))->setIsVerified(true);
        add(QStringLiteral("group photo"), url("late"), 9, {}, false);
        add(QStringLiteral("group icon"), {}, 9, {}, false);
        for (const int count : {2, 3, 4}) add(QStringLiteral("group %1").arg(count), {}, count, avatarMembers(QStringLiteral("late"), count), false);
        add(QStringLiteral("group 7"), {}, 7, avatarMembers(QStringLiteral("quick"), 4), false);
        add(QStringLiteral("group initials"), {}, 4, nameless(4), false);
        add(QStringLiteral("group initials 7"), {}, 7, nameless(4), false);
    }

    bool settled() const {
        return std::all_of(avatars.cbegin(), avatars.cend(), [](const TestAvatarItem* avatar) {
            if (avatar->isComposite()) return avatar->readyMembers() == avatar->shownMembers() || avatar->memberAvatars().first().toMap().value(QStringLiteral("avatar")).toString().isEmpty();
            return avatar->avatarUrl().isEmpty() || (avatar->hasImage() && !avatar->placeholderShown());
        });
    }

    QImage shot() {
        QElapsedTimer clock;
        clock.start();
        while (!settled() && clock.elapsed() < 5000) QTest::qWait(10);
        QTest::qWait(60);
        return settled() ? window.grabWindow().convertToFormat(QImage::Format_RGB32) : QImage();
    }
};

int strangePixels(const QImage& shot, const QRect& area, int slack = 3) {
    int strange = 0;
    for (int y = area.top(); y <= area.bottom(); ++y) {
        for (int x = area.left(); x <= area.right(); ++x) {
            const QColor at = shot.pixelColor(x, y);
            const qreal part = qreal(kBehindColor.red() - at.red()) / (kBehindColor.red() - kPhotoColor.red());
            if (!TestSupport::sameColor(at, ScenePaint::blend(kBehindColor, kPhotoColor, part), slack)) ++strange;
        }
    }
    return strange;
}

class MeasuredPersonRow : public PersonRowItem {
public:
    using PersonRowItem::PersonRowItem;
    void complete() { componentComplete(); }
    int measures{0};

protected:
    void measure() override {
        ++measures;
        PersonRowItem::measure();
    }
};

struct WatchedNode : QSGNode {
    explicit WatchedNode(std::shared_ptr<int> deaths) : deaths(std::move(deaths)) {}
    ~WatchedNode() override { ++*deaths; }
    std::shared_ptr<int> deaths;
};

class WatchedEmojiRow : public EmojiRowItem {
public:
    using EmojiRowItem::EmojiRowItem;
    void complete() { componentComplete(); }
    std::shared_ptr<int> rebuilds{std::make_shared<int>(0)};
    QSGNode* firstGlyph{nullptr};
    int marks{0};
    int paints{0};

protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override {
        const int before = *rebuilds;
        QSGNode* root = EmojiRowItem::updatePaintNode(oldNode, data);
        ++paints;
        if (!root) return nullptr;
        if (!oldNode || *rebuilds != before) root->appendChildNode(new WatchedNode(rebuilds));
        firstGlyph = root->firstChild()->nextSibling();
        marks = root->firstChild()->childCount();
        return root;
    }
};

bool writePng(const QString& path, const QColor& color) {
    QImage image(64, 64, QImage::Format_ARGB32_Premultiplied);
    image.fill(color);
    return image.save(path, "PNG");
}

}

class TestScenePaint : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        RenderSettings::disableVulkanProbeForTesting();
        QCoreApplication::setOrganizationName(QStringLiteral("Zalos"));
        QCoreApplication::setApplicationName(QStringLiteral("ZalosApp"));
        ScenePaint::clearCaches();
        AvatarImageProvider::clearMemCache();
        IconImageProvider::clearCaches();
    }

    void cleanup() {
        ScenePaint::clearCaches();
        AvatarImageProvider::clearMemCache();
        IconImageProvider::clearCaches();
    }

    void testSlicedBoxSharesCornerTexture() {
        QQuickWindow win;
        win.resize(480, 360);
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));

        const ScenePaint::BoxStyle style{.fill = QColor(35, 42, 50), .radius = 8.0, .sliceSmall = true};
        const qsizetype expected = (win.rendererInterface()
                                    && win.rendererInterface()->graphicsApi() == QSGRendererInterface::Software)
                                       ? 2
                                       : 1;
        QList<BoxProbe*> probes;
        for (int i = 0; i < 12; ++i) {
            probes.append(new BoxProbe(win.contentItem(), QRectF(0.0, 0.0, 240.0, 120.0), style));
        }
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(ScenePaint::liveTextureCountForTesting(&win), expected);

        while (probes.size() > 6) delete probes.takeLast();
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(ScenePaint::liveTextureCountForTesting(&win), expected);

        qDeleteAll(probes);
        probes.clear();
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(ScenePaint::liveTextureCountForTesting(&win), 0);
    }

    void testAvatarReleasesCpuImageAfterUploadAndReloadsFromDiskCache() {
        const QString url1 = QStringLiteral("https://example.invalid/scene-paint-avatar-1.png");
        const QString url2 = QStringLiteral("https://example.invalid/scene-paint-avatar-2.png");
        const QString cache1 = AvatarImageProvider::cacheDirectory() + QLatin1Char('/') + AvatarImageProvider::cacheKey(QUrl(url1));
        const QString cache2 = AvatarImageProvider::cacheDirectory() + QLatin1Char('/') + AvatarImageProvider::cacheKey(QUrl(url2));
        QVERIFY(writePng(cache1, QColor(0x22, 0x66, 0xCC)));
        QVERIFY(writePng(cache2, QColor(0x22, 0x99, 0x55)));
        const auto cleanupCache = qScopeGuard([&]() {
            QFile::remove(cache1);
            QFile::remove(cache2);
            AvatarImageProvider::clearMemCache();
        });

        ThemeManager theme;
        QQmlEngine engine;
        engine.addImageProvider(QStringLiteral("avatar"), new AvatarImageProvider);
        engine.addImageProvider(QStringLiteral("icon"), new IconImageProvider);

        QQuickWindow win;
        win.resize(240, 240);
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        QQmlEngine::setContextForObject(win.contentItem(), engine.rootContext());

        auto* avatar = new TestAvatarItem(win.contentItem());
        avatar->setAvatarSize(48);
        avatar->setSize(QSizeF(48.0, 48.0));
        avatar->setName(QStringLiteral("Fixture User"));
        avatar->setAvatarUrl(url1);
        avatar->complete();

        QTRY_VERIFY_WITH_TIMEOUT(avatar->hasImage(), 5000);
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(avatar->cpuImageCountForTesting(), 0);
        QVERIFY(avatar->hasImage());
        QVERIFY(ScenePaint::liveTextureCountForTesting(&win) > 0);

        avatar->setIsOnline(true);
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(avatar->cpuImageCountForTesting(), 0);
        QVERIFY(avatar->hasImage());
        QVERIFY(ScenePaint::liveTextureCountForTesting(&win) > 0);

        ScenePaint::clearWindowTexturesForTesting(&win);
        avatar->setIsOnline(false);
        QVERIFY(!win.grabWindow().isNull());
        QCoreApplication::processEvents();
        QTRY_VERIFY_WITH_TIMEOUT(avatar->hasImage(), 5000);
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(avatar->cpuImageCountForTesting(), 0);
        QVERIFY(ScenePaint::liveTextureCountForTesting(&win) > 0);

        emit win.sceneGraphInvalidated();
        QCoreApplication::processEvents();
        QTRY_VERIFY_WITH_TIMEOUT(avatar->hasImage(), 5000);
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(avatar->cpuImageCountForTesting(), 0);
        QVERIFY(ScenePaint::liveTextureCountForTesting(&win) > 0);

        win.hide();
        win.releaseResources();
        if (avatar->hasImage()) avatar->triggerReleaseResources();
        ScenePaint::clearWindowTexturesForTesting(&win);
        AvatarImageProvider::clearMemCache();
        QCOMPARE(avatar->cpuImageCountForTesting(), 0);
        QVERIFY(!avatar->hasImage());
        QCOMPARE(ScenePaint::liveTextureCountForTesting(&win), 0);

        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        QVERIFY(!win.grabWindow().isNull());
        QCoreApplication::processEvents();
        QTRY_VERIFY_WITH_TIMEOUT(avatar->hasImage(), 5000);
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(avatar->cpuImageCountForTesting(), 0);
        QVERIFY(ScenePaint::liveTextureCountForTesting(&win) > 0);

        delete avatar;
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(ScenePaint::liveTextureCountForTesting(&win), 0);

        auto* group = new TestAvatarItem(win.contentItem());
        group->setAvatarSize(48);
        group->setSize(QSizeF(48.0, 48.0));
        group->setIsGroup(true);
        group->setMemberCount(2);
        group->setMemberAvatars({
            QVariantMap{{QStringLiteral("name"), QStringLiteral("Member A")}, {QStringLiteral("avatar"), url1}},
            QVariantMap{{QStringLiteral("name"), QStringLiteral("Member B")}, {QStringLiteral("avatar"), url2}},
        });
        group->complete();

        QTRY_COMPARE_WITH_TIMEOUT(group->readyMembers(), 2, 5000);
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(group->cpuImageCountForTesting(), 0);
        QCOMPARE(group->readyMembers(), 2);
        QVERIFY(ScenePaint::liveTextureCountForTesting(&win) > 0);

        group->setShowStatusDot(true);
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(group->cpuImageCountForTesting(), 0);
        QCOMPARE(group->readyMembers(), 2);

        win.hide();
        win.releaseResources();
        if (group->readyMembers() > 0) group->triggerReleaseResources();
        ScenePaint::clearWindowTexturesForTesting(&win);
        AvatarImageProvider::clearMemCache();
        QCOMPARE(group->cpuImageCountForTesting(), 0);
        QCOMPARE(group->readyMembers(), 0);
        QCOMPARE(ScenePaint::liveTextureCountForTesting(&win), 0);

        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        QVERIFY(!win.grabWindow().isNull());
        QCoreApplication::processEvents();
        QTRY_COMPARE_WITH_TIMEOUT(group->readyMembers(), 2, 5000);
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(group->cpuImageCountForTesting(), 0);
        QVERIFY(ScenePaint::liveTextureCountForTesting(&win) > 0);

        delete group;
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(ScenePaint::liveTextureCountForTesting(&win), 0);
    }

    void testRecycledGroupAvatarRequestsOnlyShownMembers() {
        ThemeManager theme;
        QQmlEngine engine;
        const auto requests = std::make_shared<QStringList>();
        engine.addImageProvider(QStringLiteral("avatar"), new CountingAvatarProvider(requests));

        QQuickWindow win;
        QQmlEngine::setContextForObject(win.contentItem(), engine.rootContext());
        auto* group = new TestAvatarItem(win.contentItem());
        group->setAvatarSize(48);
        group->setPeople(QString(), true, 4, avatarMembers(QStringLiteral("first"), 4));
        group->complete();
        QCOMPARE(group->shownMembers(), 4);
        QCOMPARE(group->readyMembers(), 4);

        requests->clear();
        group->setPeople(QString(), true, 6, avatarMembers(QStringLiteral("second"), 4));
        QCOMPARE(group->shownMembers(), 3);
        QCOMPARE(group->readyMembers(), 3);
        QCOMPARE(requests->size(), 3);
        for (const QString& id : std::as_const(*requests)) QVERIFY2(id.contains(QStringLiteral("second")), qPrintable(id));

        requests->clear();
        group->setPeople(QString(), true, 7, avatarMembers(QStringLiteral("second"), 4));
        QCOMPARE(group->readyMembers(), 3);
        QCOMPARE(requests->size(), 0);

        group->setPeople(QString(), true, 4, avatarMembers(QStringLiteral("second"), 4));
        QCOMPARE(group->readyMembers(), 4);
        QCOMPARE(requests->size(), 1);

        requests->clear();
        group->setMemberCount(6);
        QCOMPARE(group->readyMembers(), 3);
        QCOMPARE(requests->size(), 0);

        group->setPeople(QString(), true, 2, avatarMembers(QStringLiteral("second"), 2));
        QCOMPARE(group->readyMembers(), 2);
        QCOMPARE(requests->size(), 2);
    }

    void testAvatarEdgesShowOnlyWhatIsBehindThem() {
        ThemeManager theme;
        QQmlEngine engine;
        engine.addImageProvider(QStringLiteral("avatar"), new PhotoProvider);
        for (const int mode : {0, 1}) {
            theme.setThemeMode(mode);
            for (const int scale : {100, 125, 150}) {
                theme.setInterfaceScalePercent(scale);
                AvatarBoard board(engine);
                QVERIFY(QTest::qWaitForWindowExposed(&board.window));
                const QImage shot = board.shot();
                QVERIFY(!shot.isNull());
                shot.save(QStringLiteral(ZALOS_BUILD_DIR "/ui_avatar_edges_%1_%2.png").arg(mode).arg(scale));
                for (auto it = board.avatars.cbegin(); it != board.avatars.cend(); ++it) {
                    const AvatarItem* avatar = it.value();
                    const QString where = QStringLiteral("%1, mode %2, scale %3").arg(it.key()).arg(mode).arg(scale);
                    if (avatar->statusDotShown()) {
                        const QString problem = TestSupport::ringProblem(shot, avatar, kBehindColor);
                        QVERIFY2(problem.isEmpty(), qPrintable(where + QStringLiteral(": ") + problem));
                    }
                    const bool photosOnly = avatar->isComposite() ? avatar->memberCount() <= 4 && avatar->readyMembers() == avatar->shownMembers()
                                                                  : avatar->hasImage() && avatar->badgeBox().isEmpty();
                    if (photosOnly) QVERIFY2(strangePixels(shot, TestSupport::avatarPixels(avatar), 2 + TestSupport::pixelSlack(&board.window)) == 0, qPrintable(where));
                }
            }
        }
    }

    void testAvatarsLookFreshAfterEveryLookSwitch() {
        ThemeManager theme;
        QQmlEngine engine;
        engine.addImageProvider(QStringLiteral("avatar"), new PhotoProvider);
        theme.setThemeMode(0);
        theme.setInterfaceScalePercent(100);
        const QStringList families = theme.availableFontFamilies();
        QVERIFY(!families.isEmpty());
        AvatarBoard used(engine);
        QVERIFY(QTest::qWaitForWindowExposed(&used.window));
        QVERIFY(!used.shot().isNull());

        QPalette darkSystem = ThemeManager::adwaitaPalette(true);
        const std::vector<std::pair<const char*, std::function<void()>>> switches{
            {"dark", [&] { theme.setThemeMode(1); }},
            {"light", [&] { theme.setThemeMode(0); }},
            {"font", [&] { theme.setFontChoice(families.first()); }},
            {"black", [&] { theme.setThemeMode(1); theme.setDarkVariant(1); }},
            {"default font", [&] { theme.setFontChoice(QString()); }},
            {"system dark", [&] { theme.setSystemPaletteForTesting(darkSystem); theme.setThemeMode(2); }},
            {"accent", [&] { theme.setAccentPreset(QStringLiteral("emerald")); }},
            {"scale", [&] { theme.setInterfaceScalePercent(125); }},
            {"light again", [&] { theme.setThemeMode(0); theme.setLightVariant(3); }},
            {"hidden", [&] { used.stage.setVisible(false); theme.setThemeMode(1); used.stage.setVisible(true); }},
            {"online", [&] {
                for (TestAvatarItem* avatar : std::as_const(used.avatars)) { avatar->setIsOnline(!avatar->isOnline()); avatar->setIsOnline(!avatar->isOnline()); }
            }},
        };
        for (const auto& [name, change] : switches) {
            change();
            const QImage after = used.shot();
            AvatarBoard fresh(engine);
            QVERIFY(QTest::qWaitForWindowExposed(&fresh.window));
            const QImage expected = fresh.shot();
            QVERIFY(!after.isNull() && !expected.isNull());
            for (auto it = used.avatars.cbegin(); it != used.avatars.cend(); ++it) {
                const QRect area = TestSupport::avatarPixels(it.value());
                const QString problem = TestSupport::lookProblem(after.copy(area), expected.copy(area), TestSupport::pixelSlack(&used.window));
                QVERIFY2(problem.isEmpty(), qPrintable(QLatin1String(name) + QStringLiteral(": ") + it.key() + QStringLiteral(": ") + problem));
            }
        }
        theme.setAccentPreset(QString());
        theme.setDarkVariant(0);
        theme.setLightVariant(0);
        theme.setThemeMode(0);
        theme.setInterfaceScalePercent(100);
    }

    void testStatusDotKeepsThePhotoWhole() {
        ThemeManager theme;
        theme.setThemeMode(0);
        theme.setInterfaceScalePercent(100);
        QQmlEngine engine;
        const auto requests = std::make_shared<QStringList>();
        engine.addImageProvider(QStringLiteral("avatar"), new CountingAvatarProvider(requests));
        QQuickWindow win;
        win.setColor(kBehindColor);
        win.resize(120, 120);
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        QQmlEngine::setContextForObject(win.contentItem(), engine.rootContext());
        auto* avatar = new TestAvatarItem(win.contentItem());
        avatar->setPosition(QPointF(20.0, 20.0));
        avatar->setAvatarSize(48);
        avatar->setShowStatusDot(true);
        avatar->setAvatarUrl(QStringLiteral("https://example.invalid/whole.png"));
        avatar->complete();
        requests->clear();
        const QImage without = win.grabWindow();
        QCOMPARE(strangePixels(without, TestSupport::avatarPixels(avatar)), 0);
        for (int round = 0; round < 3; ++round) {
            avatar->setIsOnline(true);
            QVERIFY2(TestSupport::ringProblem(win.grabWindow(), avatar, kBehindColor).isEmpty(), "ring");
            avatar->setIsOnline(false);
            QVERIFY(win.grabWindow() == without);
            avatar->setIsVerified(true);
            QVERIFY(win.grabWindow() != without);
            avatar->setIsVerified(false);
            QVERIFY(win.grabWindow() == without);
        }
        QCOMPARE(requests->size(), 0);
        QCOMPARE(avatar->cpuImageCountForTesting(), 0);
    }

    void testPaintOnlySettersKeepPersonRowLayout() {
        ThemeManager theme;
        QQuickWindow win;
        auto* row = new MeasuredPersonRow(win.contentItem());
        row->setSize(QSizeF(320.0, 56.0));
        row->setCheckable(true);
        row->setTitle(QStringLiteral("Fixture Person"));
        row->complete();

        row->measures = 0;
        row->setChecked(true);
        row->setRadio(true);
        row->setCheckEnabled(false);
        row->setRadius(14.0);
        row->setFillColor(QColor(1, 2, 3));
        row->setTitleColor(QColor(4, 5, 6));
        row->setDetailColor(QColor(7, 8, 9));
        row->setSelectedFill(true);
        row->setReusing(true);
        row->setFadeDuration(77);
        row->setAvatarOpens(!row->avatarOpens());
        QCOMPARE(row->measures, 0);

        QVERIFY(row->layoutParts().detail.isEmpty());
        row->setDetail(QStringLiteral("Fixture detail"));
        QVERIFY(row->measures > 0);
        QVERIFY(!row->layoutParts().detail.isEmpty());
    }

    void testEmojiRowHoverKeepsGlyphNodes() {
        ThemeManager theme;
        QQuickWindow win;
        win.resize(240, 80);
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));

        auto* row = new WatchedEmojiRow(win.contentItem());
        row->setPosition(QPointF(40.0, 20.0));
        row->setSize(QSizeF(160.0, 40.0));
        row->setCellSize(40.0);
        row->setGlyphs({QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C")});
        row->complete();
        QVERIFY(!win.grabWindow().isNull());
        QSGNode* const glyph = row->firstGlyph;
        QVERIFY(glyph);
        QCOMPARE(row->marks, 0);
        QCOMPARE(*row->rebuilds, 0);

        const int painted = row->paints;
        QHoverEvent hover(QEvent::HoverMove, QPointF(60.0, 20.0), QPointF(60.0, 20.0), QPointF(10.0, 20.0));
        QCoreApplication::sendEvent(row, &hover);
        QCOMPARE(row->hoveredCol(), 1);
        QVERIFY(!win.grabWindow().isNull());
        QVERIFY(row->paints > painted);
        QVERIFY(row->marks > 0);

        row->setFocusCol(2);
        QVERIFY(!win.grabWindow().isNull());
        QVERIFY(row->marks > 1);
        row->setFocusCol(-1);
        row->clearHover();
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(row->marks, 0);
        QCOMPARE(*row->rebuilds, 0);
        QCOMPARE(row->firstGlyph, glyph);

        row->setGlyphs({QStringLiteral("D")});
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(*row->rebuilds, 1);
    }

    void testBoxAndIconCacheKeysTellLooksApart() {
        const ScenePaint::BoxStyle style{.fill = QColor(QStringLiteral("#0068ff")), .radius = 8.0};
        const auto box = [](const QSizeF& size, const ScenePaint::BoxStyle& look, qreal dpr) {
            return ScenePaint::boxImage(size, look, dpr).cacheKey();
        };
        const QSizeF size(40.0, 20.0);
        const qint64 first = box(size, style, 1.25);
        QCOMPARE(box(size, style, 1.25), first);
        ScenePaint::BoxStyle other = style;
        other.fill = QColor(QStringLiteral("#0068fe"));
        QVERIFY(box(size, other, 1.25) != first);
        other = style;
        other.radius = 6.0;
        QVERIFY(box(size, other, 1.25) != first);
        other = style;
        other.squareTop = true;
        QVERIFY(box(size, other, 1.25) != first);
        other = style;
        other.border = Qt::black;
        other.borderWidth = 1.0;
        QVERIFY(box(size, other, 1.25) != first);
        QVERIFY(box(size, style, 1.5) != first);
        QVERIFY(box(QSizeF(20.0, 40.0), style, 1.25) != first);

        const QColor ink(QStringLiteral("#80123456"));
        const QImage icon = ScenePaint::iconImage(QStringLiteral("close"), ink, true, 20);
        QCOMPARE(ScenePaint::iconImage(QStringLiteral("close"), ink, true, 20).cacheKey(), icon.cacheKey());
        QCOMPARE(IconImageProvider::render(QStringLiteral("f/%2380123456/close"), QSize(20, 20)).cacheKey(), icon.cacheKey());
        QVERIFY(ScenePaint::iconImage(QStringLiteral("close"), ink, false, 20).cacheKey() != icon.cacheKey());
        QVERIFY(ScenePaint::iconImage(QStringLiteral("close"), Qt::red, true, 20).cacheKey() != icon.cacheKey());
        QVERIFY(ScenePaint::iconImage(QStringLiteral("check"), ink, true, 20).cacheKey() != icon.cacheKey());
        QVERIFY(ScenePaint::iconImage(QStringLiteral("close"), ink, true, 21).cacheKey() != icon.cacheKey());
    }

    void testPaneSplitterDragsAndResets() {
        ThemeManager theme;
        QQuickWindow win;
        win.resize(1040, 400);
        theme.setInterfaceScalePercent(90);
        const auto restoreScale = qScopeGuard([&theme] { theme.setInterfaceScalePercent(100); });
        PaneSplitterItem grip;
        grip.setParentItem(win.contentItem());
        grip.setSize(QSizeF(8.0, 400.0));
        grip.setX(354.0);
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        QCOMPARE(grip.paneWidth(), 354.0);
        QSignalSpy resized(&grip, &PaneSplitterItem::resized);

        QTest::mouseClick(&win, Qt::LeftButton, Qt::NoModifier, QPoint(357, 200));
        QCOMPARE(resized.count(), 0);

        QTest::mousePress(&win, Qt::LeftButton, Qt::NoModifier, QPoint(357, 200), 700);
        QTest::mouseMove(&win, QPoint(417, 200));
        QCOMPARE(grip.paneWidth(), 414.0);
        QTest::mouseMove(&win, QPoint(900, 200));
        QCOMPARE(grip.paneWidth(), 520.0);
        QTest::mouseMove(&win, QPoint(20, 200));
        QCOMPARE(grip.paneWidth(), 260.0);
        QTest::mouseMove(&win, QPoint(417, 200));
        QCOMPARE(resized.count(), 0);
        QTest::mouseRelease(&win, Qt::LeftButton, Qt::NoModifier, QPoint(417, 200));
        QCOMPARE(resized.count(), 1);
        QCOMPARE(resized.takeFirst().at(0).toInt(), 414);

        grip.setChosen(500);
        QCOMPARE(grip.paneWidth(), 500.0);
        win.resize(800, 400);
        QTRY_COMPARE(grip.paneWidth(), 376.0);
        win.resize(1040, 400);
        QTRY_COMPARE(grip.paneWidth(), 500.0);

        QTest::mouseDClick(&win, Qt::LeftButton, Qt::NoModifier, QPoint(357, 200));
        QVERIFY(!resized.isEmpty());
        QCOMPARE(resized.takeLast().at(0).toInt(), 0);
        grip.setChosen(0);
        QCOMPARE(grip.paneWidth(), 354.0);
    }

    void testDotCacheRespectsKiBBudget() {
        IconImageProvider::clearCaches();
        const QImage small1 = IconImageProvider::render(QStringLiteral("dot/transparent/%23112233/1000"), QSize(16, 16));
        const QImage small2 = IconImageProvider::render(QStringLiteral("dot/transparent/%23112233/1000"), QSize(16, 16));
        QVERIFY(!small1.isNull());
        QCOMPARE(small2.cacheKey(), small1.cacheKey());

        const QImage red1 = IconImageProvider::render(QStringLiteral("dot/transparent/%23ff0000/1000"), QSize(128, 128));
        const QImage red2 = IconImageProvider::render(QStringLiteral("dot/transparent/%23ff0000/1000"), QSize(128, 128));
        QCOMPARE(red2.cacheKey(), red1.cacheKey());

        const QImage green = IconImageProvider::render(QStringLiteral("dot/transparent/%2300ff00/1000"), QSize(128, 128));
        QVERIFY(!green.isNull());
        const QImage red3 = IconImageProvider::render(QStringLiteral("dot/transparent/%23ff0000/1000"), QSize(128, 128));
        QVERIFY(red3.cacheKey() != red1.cacheKey());

        const QImage big1 = IconImageProvider::render(QStringLiteral("dot/transparent/%230000ff/1000"), QSize(256, 256));
        const QImage big2 = IconImageProvider::render(QStringLiteral("dot/transparent/%230000ff/1000"), QSize(256, 256));
        QVERIFY(!big1.isNull());
        QVERIFY(big2.cacheKey() != big1.cacheKey());

        IconImageProvider::clearCaches();
        const QImage small3 = IconImageProvider::render(QStringLiteral("dot/transparent/%23112233/1000"), QSize(16, 16));
        QVERIFY(small3.cacheKey() != small1.cacheKey());
    }
};

int main(int argc, char** argv) {
    QTemporaryDir isolatedHome(QDir::tempPath() + QStringLiteral("/zalos-test-scene-paint-XXXXXX"));
    if (isolatedHome.isValid()) {
        const QString base = isolatedHome.path();
        const QString configDir = base + QStringLiteral("/config");
        const QString dataDir = base + QStringLiteral("/data");
        const QString cacheDir = base + QStringLiteral("/cache");
        const QString runtimeDir = base + QStringLiteral("/runtime");
        QDir().mkpath(configDir);
        QDir().mkpath(dataDir);
        QDir().mkpath(cacheDir);
        QDir().mkpath(runtimeDir);
        QFile::setPermissions(runtimeDir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        qputenv("HOME", base.toUtf8());
        qputenv("XDG_CONFIG_HOME", configDir.toUtf8());
        qputenv("XDG_DATA_HOME", dataDir.toUtf8());
        qputenv("XDG_CACHE_HOME", cacheDir.toUtf8());
        qputenv("XDG_RUNTIME_DIR", runtimeDir.toUtf8());
    }
    QGuiApplication app(argc, argv);
    TestScenePaint test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_scene_paint.moc"
