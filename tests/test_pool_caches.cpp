#include <QJsonArray>
#include <QJsonObject>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>
#include <QThreadPool>

#include <array>

#include "core/base/app_settings.h"
#include "core/base/memory_tuning.h"
#include "core/models/conversation_model.h"
#include "core/network/sticker_store.h"
#include "core/network/zalo_api_client.h"
#include "test_support_loopback.h"

using Zalos::Core::Models::ConversationItem;
using Zalos::Core::Models::ConversationModel;
using Zalos::Core::Network::StickerStore;
using Zalos::Core::Network::ZaloApiClient;

namespace {

QVariantMap findCategory(const QVariantList& categories, int id) {
    for (const QVariant& entry : categories) {
        const QVariantMap map = entry.toMap();
        if (map.value(QStringLiteral("id")).toInt() == id) return map;
    }
    return {};
}

QVariantMap makeMember(const QString& name, const QString& avatar) {
    return QVariantMap{{QStringLiteral("name"), name}, {QStringLiteral("avatar"), avatar}};
}

}

class TestPoolCaches : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName(QStringLiteral("Zalos"));
        QCoreApplication::setApplicationName(QStringLiteral("ZalosPoolCacheTest"));
        Zalos::Core::AppSettings::removeKey(QStringLiteral("stickers/recent/u-sticker-me"));
    }

    void cleanupTestCase() {
        Zalos::Core::AppSettings::removeKey(QStringLiteral("stickers/recent/u-sticker-me"));
    }

    void testGlobalThreadPoolBounds() {
        Zalos::Core::configureThreadPool();
        const int cores = qMax(1, QThread::idealThreadCount());
        const int expected = qBound(2, cores, 4);
        QThreadPool* pool = QThreadPool::globalInstance();
        QCOMPARE(pool->maxThreadCount(), expected);
        QVERIFY(pool->maxThreadCount() >= 2 && pool->maxThreadCount() <= 4);
        QCOMPARE(pool->expiryTimeout(), 10000);
    }

    void testStickerStoreReleasesCategoriesAndLazyReloads() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        bool holdCategoryReply = false;
        int categoryFetchCount = 0;
        const QJsonArray categoryStickers{
            QJsonObject{{"id", 1001}, {"cateId", 42}, {"stickerUrl", "https://example.invalid/s1.png"}},
            QJsonObject{{"id", 1002}, {"cateId", 42}, {"stickerUrl", "https://example.invalid/s2.png"}},
        };
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) -> QByteArray {
            if (r.target.contains(QLatin1String("/api/message/sticker/personalized/list"))) {
                return TestSupport::jsonEnvelope(0, QJsonObject{{"version", 1}, {"sticker_cates", QJsonArray{42}}});
            }
            if (r.target.contains(QLatin1String("/api/message/sticker/category/list/v2"))) {
                return TestSupport::jsonEnvelope(
                    0, QJsonObject{{"data", QJsonArray{QJsonObject{{"id", 42}, {"name", "Fixture Pack"}}}}});
            }
            if (r.target.contains(QLatin1String("/api/message/sticker/category/sticker_detail"))) {
                if (holdCategoryReply) return QByteArray();
                ++categoryFetchCount;
                return TestSupport::jsonEnvelope(0, categoryStickers);
            }
            return TestSupport::jsonEnvelope(1);
        });
        QVERIFY(api.isListening());

        ZaloApiClient apiClient;
        apiClient.session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-sticker-me")));

        StickerStore::Hooks hooks;
        hooks.session = [&apiClient]() { return apiClient.session(); };
        hooks.account = []() { return QStringLiteral("u-sticker-me"); };
        StickerStore store(hooks);
        store.setCacheFile(tempDir.filePath(QStringLiteral("sticker-info.json")));

        store.load();
        QTRY_VERIFY_WITH_TIMEOUT(!store.loading(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(!findCategory(store.categories(), 42).isEmpty(), 5000);

        store.selectCategory(42);
        QTRY_COMPARE_WITH_TIMEOUT(store.residentCategoryCountForTesting(), 1, 5000);
        QCOMPARE(store.stickers().size(), 2);
        QCOMPARE(categoryFetchCount, 1);
        QCOMPARE(findCategory(store.categories(), 42).value(QStringLiteral("iconUrl")).toString(),
                 QStringLiteral("https://example.invalid/s1.png"));

        store.releaseInfo();
        QCOMPARE(store.residentCategoryCountForTesting(), 0);
        QCOMPARE(findCategory(store.categories(), 42).value(QStringLiteral("iconUrl")).toString(),
                 QStringLiteral("https://example.invalid/s1.png"));

        store.trimMemory();
        QCOMPARE(store.residentCategoryCountForTesting(), 0);
        QVERIFY(store.stickers().isEmpty());
        QCOMPARE(findCategory(store.categories(), 42).value(QStringLiteral("iconUrl")).toString(),
                 QStringLiteral("https://example.invalid/s1.png"));

        store.load();
        QTRY_COMPARE_WITH_TIMEOUT(store.residentCategoryCountForTesting(), 1, 5000);
        QCOMPARE(store.stickers().size(), 2);
        QCOMPARE(categoryFetchCount, 2);

        store.trimMemory();
        QCOMPARE(store.residentCategoryCountForTesting(), 0);
        QVERIFY(store.stickers().isEmpty());

        holdCategoryReply = true;
        store.selectCategory(42);
        QTRY_COMPARE_WITH_TIMEOUT(api.held(), 1, 5000);
        store.reset();
        api.answerHeld(TestSupport::jsonEnvelope(0, categoryStickers));
        QTest::qWait(100);
        QCOMPARE(store.residentCategoryCountForTesting(), 0);
        QVERIFY(store.stickers().isEmpty());

        StickerStore emptyCacheStore({});
        emptyCacheStore.setCacheFile(QString());
        emptyCacheStore.applyCategoryForTesting(77, categoryStickers);
        QCOMPARE(emptyCacheStore.residentCategoryCountForTesting(), 1);
        emptyCacheStore.releaseInfo();
        QCOMPARE(emptyCacheStore.residentCategoryCountForTesting(), 0);
    }

    void testConversationModelMemberAvatarsCompact() {
        ConversationModel model;
        ConversationItem g1;
        g1.id = QStringLiteral("g-1");
        g1.name = QStringLiteral("Fixture Group One");
        g1.isGroup = true;
        g1.lastTs = 200;
        ConversationItem g2;
        g2.id = QStringLiteral("g-2");
        g2.name = QStringLiteral("Fixture Group Two");
        g2.isGroup = true;
        g2.lastTs = 100;
        model.setConversations({g1, g2});

        QSignalSpy dataSpy(&model, &QAbstractItemModel::dataChanged);
        QSignalSpy memberSpy(&model, &ConversationModel::memberAvatarsChanged);

        const QVariantList list2{
            makeMember(QStringLiteral("Fixture A"), QStringLiteral("https://example.invalid/a.jpg")),
            makeMember(QStringLiteral("Fixture B"), QStringLiteral("https://example.invalid/b.jpg")),
        };
        model.setMemberAvatars(QStringLiteral("g-1"), list2);
        QCOMPARE(dataSpy.count(), 1);
        QCOMPARE(memberSpy.count(), 1);
        QCOMPARE(model.memberAvatars(QStringLiteral("g-1")), list2);
        QCOMPARE(model.data(model.index(0), ConversationModel::MemberAvatarsRole).toList(), list2);

        model.setMemberAvatars(QStringLiteral("g-1"), list2);
        QCOMPARE(dataSpy.count(), 1);
        QCOMPARE(memberSpy.count(), 1);

        const QVariantList list4{
            makeMember(QStringLiteral("Fixture A"), QStringLiteral("https://example.invalid/a.jpg")),
            makeMember(QStringLiteral("Fixture B"), QStringLiteral("https://example.invalid/b.jpg")),
            makeMember(QStringLiteral("Fixture C"), QStringLiteral("https://example.invalid/c.jpg")),
            makeMember(QStringLiteral("Fixture D"), QStringLiteral("https://example.invalid/d.jpg")),
        };
        model.setMemberAvatars(QStringLiteral("g-1"), list4);
        QCOMPARE(dataSpy.count(), 2);
        QCOMPARE(memberSpy.count(), 2);
        QCOMPARE(model.memberAvatars(QStringLiteral("g-1")), list4);
        QCOMPARE(model.data(model.index(0), ConversationModel::MemberAvatarsRole).toList(), list4);

        QVariantList list6{
            makeMember(QStringLiteral("Fixture 1"), QStringLiteral("https://example.invalid/1.jpg")),
            makeMember(QStringLiteral("Fixture 2"), QStringLiteral("https://example.invalid/2.jpg")),
            makeMember(QStringLiteral("Fixture 3"), QStringLiteral("https://example.invalid/3.jpg")),
            makeMember(QStringLiteral("Fixture 4"), QStringLiteral("https://example.invalid/4.jpg")),
            makeMember(QStringLiteral("Fixture 5"), QStringLiteral("https://example.invalid/5.jpg")),
            makeMember(QStringLiteral("Fixture 6"), QStringLiteral("https://example.invalid/6.jpg")),
        };
        model.setMemberAvatars(QStringLiteral("g-1"), list6);
        QCOMPARE(dataSpy.count(), 3);
        QCOMPARE(memberSpy.count(), 3);
        const QVariantList expected4 = list6.mid(0, 4);
        QCOMPARE(model.memberAvatars(QStringLiteral("g-1")), expected4);
        QCOMPARE(model.data(model.index(0), ConversationModel::MemberAvatarsRole).toList(), expected4);

        model.setMemberAvatars(QStringLiteral("g-1"), list6);
        QCOMPARE(dataSpy.count(), 3);
        QCOMPARE(memberSpy.count(), 3);

        const std::array<ConversationModel::MemberThumb, 4> thumbs{{
            {QStringLiteral("https://example.invalid/t1.jpg"), QStringLiteral("Thumb 1")},
            {QStringLiteral("https://example.invalid/t2.jpg"), QStringLiteral("Thumb 2")},
            {QStringLiteral("https://example.invalid/t3.jpg"), QStringLiteral("Thumb 3")},
            {},
        }};
        model.setMemberThumbnails(QStringLiteral("g-1"), thumbs, 3);
        QCOMPARE(dataSpy.count(), 4);
        QCOMPARE(memberSpy.count(), 4);
        QCOMPARE(model.memberAvatars(QStringLiteral("g-1")).size(), 3);
        QCOMPARE(model.memberAvatars(QStringLiteral("g-1")).at(2).toMap().value(QStringLiteral("name")).toString(),
                 QStringLiteral("Thumb 3"));

        model.setMemberAvatars(QStringLiteral("g-1"), {});
        QCOMPARE(dataSpy.count(), 5);
        QCOMPARE(memberSpy.count(), 5);
        QVERIFY(model.memberAvatars(QStringLiteral("g-1")).isEmpty());
        QVERIFY(model.data(model.index(0), ConversationModel::MemberAvatarsRole).toList().isEmpty());

        model.setMemberAvatars(QStringLiteral("g-1"), {});
        QCOMPARE(dataSpy.count(), 5);
        QCOMPARE(memberSpy.count(), 5);

        model.setMemberAvatars(QStringLiteral("g-1"), list2);
        model.setMemberAvatars(QStringLiteral("g-2"), list2);
        model.removeConversation(QStringLiteral("g-1"));
        QVERIFY(model.memberAvatars(QStringLiteral("g-1")).isEmpty());
        QCOMPARE(model.memberAvatars(QStringLiteral("g-2")), list2);

        model.clearAll();
        QVERIFY(model.memberAvatars(QStringLiteral("g-2")).isEmpty());
    }
};

QTEST_MAIN(TestPoolCaches)
#include "test_pool_caches.moc"
