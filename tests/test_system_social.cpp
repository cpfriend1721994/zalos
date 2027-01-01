#include "test_system_support.h"
#include "core/platform/system_tray.h"
#include "core/network/gif_library.h"
#include "core/network/zalo_client_internal.h"
#include "core/base/json_view.h"
#include "core/network/profile_json.h"
#include "core/call/call_bridge.h"
#include "core/views/bank_views.h"
#include "core/network/bank_accounts.h"
#include "core/platform/app_lock.h"
#include "core/network/app_preferences.h"
#include "core/platform/avatar_image_provider.h"
#include "core/network/blocked_users.h"
#include "core/network/composer_suggestions.h"
#include "core/network/conversation_actions.h"
#include "core/network/mute_snapshot.h"
#include "core/network/presence.h"
#include "core/network/server_settings.h"
#include "core/network/message_parser.h"
#include "core/network/message_scheduler.h"
#include "core/views/social_views.h"
#include "core/network/friend_requests.h"
#include "core/network/people_finder.h"
#include "core/network/group_admin.h"
#include "core/network/hidden_chats.h"
#include "core/platform/icon_image_provider.h"
#include "core/network/label_manager.h"
#include "core/network/link_opener.h"
#include "core/network/linked_devices.h"
#include "test_support_loopback.h"
#include "core/network/pin_board.h"
#include "core/network/poll_board.h"
#include <QCryptographicHash>
#include <QPalette>
#include <QUrlQuery>
#include "core/network/qr_login.h"
#include "core/network/reminder_board.h"
#include "core/offline/media_archive.h"
#include "core/platform/qr_image_provider.h"
#include "core/platform/storage_manager.h"
#include "core/platform/desktop_notifications.h"
#include "core/platform/screenshot_service.h"
#include "core/network/ai_stickers.h"
#include "core/network/sticker_store.h"
#include "core/platform/theme_manager.h"
#include "core/models/recent_search_model.h"
#include "core/platform/ui_state.h"
#include "core/network/user_profile.h"
#include "core/network/zalo_api_client.h"
#include "core/network/zalo_crypto.h"
#include "core/network/zalo_session.h"
#include "test_settle.h"
#include "media/media_utils.h"
#include "paint/avatar_item.h"
#include "paint/people_board_item.h"
#include "paint/person_row_item.h"
#include "paint/poll_option_item.h"
#include "core/network/friend_book.h"
#include "views/contact_pages.h"
#include "views/friend_card.h"
#include "paint/tile_item.h"
#include "core/network/business_tools.h"
#include "views/business_views.h"
#include "views/conversation_info_view.h"
#include "views/info_action_model.h"
#include "views/shell_menu_model.h"
#include "views/forward_sender.h"
#include "views/label_views.h"
#include "views/scroll_reveal.h"
#include "views/settings_views.h"
#include "views/media_views.h"
#include "views/chat_area_state.h"
#include "views/message_menu_model.h"
#include "views/notification_center_views.h"
#include "models/poll_view.h"
#include "views/chat_pin_views.h"
#include "views/media_picker_state.h"
#include "views/poll_texts.h"

namespace {

QJsonObject pinFixtureTopic() {
    return QJsonObject{{"id", 501}, {"type", 2},
                       {"params", QJsonObject{{"global_msg_id", "9001"}, {"client_msg_id", "1700"}, {"senderUid", "u-a"},
                                              {"senderName", "Fixture A"}, {"title", "Fixture pinned text"}, {"msg_type", 1}}}};
}

QJsonObject pinFixtureBoard(const QJsonArray& topics, int version) {
    return QJsonObject{{"data", topics}, {"version", version}};
}

PinBoard::Hooks pinFixtureHooks(ZaloSession* session, QStringList* notices) {
    PinBoard::Hooks hooks;
    hooks.session = [session]() { return session; };
    hooks.notice = [notices](const QString& text) { notices->append(text); };
    hooks.isGroup = [](const QString&) { return false; };
    hooks.rawMessage = [](const QString& msgId) {
        if (msgId != QStringLiteral("9002")) return QJsonObject();
        return QJsonObject{{"msgId", "9002"}, {"cliMsgId", "1702"}, {"uidFrom", "u-a"}, {"dName", "Fixture A"},
                           {"msgType", "webchat"}, {"content", "Fixture new pin"}};
    };
    hooks.myUid = []() { return QStringLiteral("u-me"); };
    hooks.myName = []() { return QStringLiteral("Fixture Me"); };
    hooks.displayName = [](const QString&) { return QStringLiteral("Fixture A"); };
    return hooks;
}

class MemberLookupFixture {
public:
    explicit MemberLookupFixture(int strangers)
        : m_api([this](const TestSupport::LoopbackApi::Request& r) { return answer(r); }) {
        QJsonArray members{"u-me_0"};
        for (int i = 0; i < strangers; ++i) members.append(QStringLiteral("u-far-%1_0").arg(i));
        m_info = QJsonObject{{"name", "Fixture Large Group"}, {"avt", "https://example.com/large.jpg"},
                             {"totalMember", members.size()}, {"creatorId", "u-me"}, {"memVerList", members}};
        m_client.setMyUidForTesting(QStringLiteral("u-me"));
        m_client.groupMembers(group());
        QObject::connect(&m_client, &ZaloClient::groupMembersChanged, &m_client, [this](const QString& id) {
            if (id != group()) return;
            ++m_notified;
            m_client.groupMembers(id);
        });
        m_client.apiClient()->session()->setLoginInfoForTesting(m_api.loginInfo(QStringLiteral("u-me")));
        m_client.setLoggedInForTesting(true);
    }

    static QString group() { return QStringLiteral("g-many"); }
    ZaloClient& client() { return m_client; }
    QList<int> asked() const { return m_asked; }
    int notified() const { return m_notified; }
    void failFrom(int batch) { m_failFrom = batch; }
    void hide(const QString& uid) { m_hidden = uid; }
    void announce() {
        m_client.applyGroupInfoForTesting(QJsonObject{{group(), m_info}});
        m_notified = 0;
    }
    int named() {
        int count = 0;
        for (const QVariant& row : m_client.groupMembers(group())) {
            if (row.toMap().value(QStringLiteral("realName")).toString().startsWith(QLatin1String("Fixture "))) ++count;
        }
        return count;
    }

private:
    QByteArray answer(const TestSupport::LoopbackApi::Request& r) {
        const QUrl url(r.target);
        if (url.path() != QLatin1String("/api/social/group/members")) return TestSupport::jsonEnvelope(1);
        const QString params = QUrlQuery(url.query(QUrl::FullyEncoded)).queryItemValue(QStringLiteral("params"), QUrl::FullyDecoded);
        const QByteArray json = ZaloCrypto::decodeAES(QString::fromLatin1(QByteArray(32, 'A').toBase64()), params.toUtf8());
        const QJsonArray ids = QJsonDocument::fromJson(json).object().value("friend_pversion_map").toArray();
        m_asked << int(ids.size());
        if (m_failFrom > 0 && m_asked.size() >= m_failFrom) return TestSupport::jsonEnvelope(1);
        QJsonObject profiles;
        for (const QJsonValue& v : ids) {
            const QString uid = v.toString().chopped(2);
            if (uid != m_hidden) profiles.insert(uid, QJsonObject{{"displayName", "Fixture " + uid}, {"avatar", ""}});
        }
        return TestSupport::jsonEnvelope(0, QJsonObject{{"profiles", profiles}});
    }

    QList<int> m_asked;
    int m_failFrom{0};
    int m_notified{0};
    QString m_hidden;
    QJsonObject m_info;
    TestSupport::LoopbackApi m_api;
    ZaloClient m_client;
};

class OwnStatusFixture {
public:
    OwnStatusFixture()
        : m_api([this](const TestSupport::LoopbackApi::Request& r) {
              const QUrl url(r.target);
              const QString name = url.path().section(QLatin1Char('/'), -1);
              if (url.path().startsWith(QLatin1String("/api/social/profile/"))
                  && (name == QLatin1String("ping") || name == QLatin1String("deactive"))) {
                  const QString params = QUrlQuery(url.query(QUrl::FullyEncoded))
                                             .queryItemValue(QStringLiteral("params"), QUrl::FullyDecoded);
                  bool ok = false;
                  const QByteArray json = ZaloCrypto::decodeAES(
                      QString::fromLatin1(QByteArray(32, 'A').toBase64()), params.toUtf8(), &ok);
                  const int status = QJsonDocument::fromJson(json).object().value("status").toInt(-1);
                  m_sent << QStringLiteral("%1 %2").arg(name).arg(ok ? status : -2);
              }
              return TestSupport::jsonEnvelope(0, QJsonObject{});
          }) {
        m_client.setMyUidForTesting(QStringLiteral("u-me"));
        m_client.apiClient()->session()->setLoginInfoForTesting(m_api.loginInfo(QStringLiteral("u-me")));
        m_client.setLoggedInForTesting(true);
    }

    ZaloClient& client() { return m_client; }
    Presence* presence() { return m_client.presence(); }
    QStringList sent() const { return m_sent; }
    void loadSetting(int value) {
        m_client.serverSettings()->applyServerSettings(QJsonObject{{"show_online_status", value}});
    }

private:
    QStringList m_sent;
    TestSupport::LoopbackApi m_api;
    ZaloClient m_client;
};

}

class TestSystemSocial : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testMuteWindowUsesServerClockAndDropsExpiredReplays() {
        using Zalos::Core::Network::Detail::muteWindowFor;
        const qint64 now = QDateTime::currentSecsSinceEpoch();

        const auto skewed = muteWindowFor(3600, 1, 0, now - 1000, now - 1000, now);
        QVERIFY(skewed.muted);
        QCOMPARE(skewed.untilMs, (now + 3600) * 1000);

        QVERIFY(!muteWindowFor(60, 1, 0, now - 7200, now, now).muted);

        const auto zeroStart = muteWindowFor(3600, 1, 0, now, 0, now);
        QVERIFY(zeroStart.muted);
        QCOMPARE(zeroStart.untilMs, (now + 3600) * 1000);

        QVERIFY(!muteWindowFor(0, 1, now, now, now, now).muted);
        QVERIFY(muteWindowFor(-1, 1, 0, 0, 0, now).muted);
        QCOMPARE(muteWindowFor(-1, 1, 0, 0, 0, now).untilMs, qint64(0));

        const auto ahead = muteWindowFor(3600, 1, 0, now + 500, now + 500, now);
        QCOMPARE(ahead.untilMs, (now + 3600) * 1000);

        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting("u-me");
        const quint64 epoch0 = client.conversationActions()->muteSyncEpochForTesting();

        client.handleSyncControlForTesting("mute", "set",
            QJsonObject{{"toId", "u-expired"}, {"duration", 60}, {"muteMode", 1},
                        {"systemTime", now - 7200}, {"currentTime", now}}, false);
        QVERIFY(!client.conversationActions()->isThreadMuted("u-expired"));

        client.handleSyncControlForTesting("mute", "set",
            QJsonObject{{"toId", "u-replay"}, {"duration", 3600}, {"muteMode", 1},
                        {"systemTime", now}, {"currentTime", now}}, true);
        QVERIFY(!client.conversationActions()->isThreadMuted("u-replay"));

        client.handleSyncControlForTesting("mute", "set",
            QJsonObject{{"toId", "u-hour"}, {"duration", 3600}, {"muteMode", 1},
                        {"systemTime", now}, {"currentTime", now}}, false);
        QVERIFY(client.conversationActions()->isThreadMuted("u-hour"));
        QVERIFY(client.conversationActions()->muteSyncEpochForTesting() > epoch0);

        client.handleSyncControlForTesting("mute", "unset",
            QJsonObject{{"toId", "u-hour"}, {"duration", 3600}, {"muteMode", 1}}, false);
        QVERIFY(!client.conversationActions()->isThreadMuted("u-hour"));
    }

    void testMyQrIsEmptyBeforeLoginAndNotSaved() {
        ZaloClient client;
        QVERIFY(client.profile()->myQr() != nullptr);
        QVERIFY(client.profile()->myQr()->imageUrl().isEmpty());
        QVERIFY(!client.profile()->saveMyQrPng());
        QSignalSpy spy(&client, &ZaloClient::notice);
        QVERIFY(!client.profile()->saveMyQrPng());
        QCOMPARE(spy.count(), 1);
    }

    void testMyQrEmbedsUserAvatarInCenter() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        QImage avatar(128, 128, QImage::Format_ARGB32);
        avatar.fill(QColor(0, 140, 220));
        auto* qr = client.profile()->myQr();
        qr->setCenterAvatar(avatar);
        qr->setText(QStringLiteral("https://zalo.me/u-fixture"));

        const QImage rendered = client.profile()->myQrImage();
        QVERIFY(!rendered.isNull());
        const QColor center = rendered.pixelColor(rendered.width() / 2, rendered.height() / 2);
        QVERIFY2(center.blue() > center.red() + 100 && center.green() > center.red() + 60, qPrintable(center.name()));

        QQmlApplicationEngine engine;
        prepareEngine(engine);
        engine.addImageProvider("qr", new Zalos::Core::Platform::QrImageProvider);
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1040, 680);
        client.profile()->show(QStringLiteral("u-me"));
        client.ui()->setShowUserProfileModal(true);
        QQuickItem* qrBtn = nullptr;
        QTRY_VERIFY((qrBtn = findVisible(window->contentItem(), QStringLiteral("myQrButton"))) != nullptr);
        TestSupport::waitForUiSettled(window, 400);
        QVERIFY(QMetaObject::invokeMethod(qrBtn, "click"));
        QTRY_VERIFY(findVisible(window->contentItem(), QStringLiteral("myQrImage")) != nullptr);
        TestSupport::waitForUiSettled(window, 400);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_my_profile_qr.png"));
    }

    void testMuteControlRoutesReplayFlagToClient() {
        ZaloClient client;
        auto* session = client.apiClient()->session();
        QSignalSpy controlSpy(session, &Zalos::Core::Network::ZaloSession::controlReceived);
        const QJsonArray controls{QJsonObject{{"content", QJsonObject{
            {"act_type", "mute"}, {"act", "set"},
            {"data", QJsonObject{{"toId", "u-route"}, {"duration", 600}, {"muteMode", 1}}}}}}};
        session->handleControlsForTesting(controls, true);
        QCOMPARE(controlSpy.count(), 1);
        QCOMPARE(controlSpy.at(0).at(0).toString(), QStringLiteral("mute"));
        QCOMPARE(controlSpy.at(0).at(3).toBool(), true);
    }

    void testFriendRequestStateOf() {
        QCOMPARE(UserProfile::friendRequestStateOf(QJsonObject{}), 0);
        QCOMPARE(UserProfile::friendRequestStateOf(QJsonObject{{"is_requested", 1}, {"is_requesting", 0}}), 1);
        QCOMPARE(UserProfile::friendRequestStateOf(QJsonObject{{"is_requested", 0}, {"is_requesting", 1}}), 2);
        QCOMPARE(UserProfile::friendRequestStateOf(QJsonObject{{"is_requested", true}}), 1);
        QCOMPARE(UserProfile::friendRequestStateOf(QJsonObject{{"is_requested", 0}, {"is_requesting", false}}), 0);
    }

    void testComposerPhoneCandidate() {
        QCOMPARE(ComposerSuggestions::phoneCandidate(QStringLiteral("0912 345 678")), QStringLiteral("84912345678"));
        QCOMPARE(ComposerSuggestions::phoneCandidate(QStringLiteral(" +84912345678 ")), QStringLiteral("84912345678"));
        QCOMPARE(ComposerSuggestions::phoneCandidate(QStringLiteral("0912.345.678")), QStringLiteral("84912345678"));
        QVERIFY(ComposerSuggestions::phoneCandidate(QStringLiteral("gọi 0912345678")).isEmpty());
        QVERIFY(ComposerSuggestions::phoneCandidate(QStringLiteral("12345")).isEmpty());
        QVERIFY(ComposerSuggestions::phoneCandidate(QStringLiteral("0912\n345678")).isEmpty());
        QVERIFY(ComposerSuggestions::phoneCandidate(QStringLiteral("2026-12-17")).isEmpty());
    }

    void testGifCategoriesFromJson() {
        const QVariantList cats = GifLibrary::categoriesFromJson(QJsonObject{{"data_list", QJsonArray{
            QJsonObject{{"id", 1}, {"name", "Vui vẻ"}, {"enName", "Happy"}, {"keywords", QJsonArray{"", "happy"}}},
            QJsonObject{{"id", 2}, {"name", "Buồn"}, {"enName", ""}},
            QJsonObject{{"id", 3}, {"name", "vui vẻ"}, {"enName", "Joy"}},
            QJsonObject{{"id", 4}, {"name", ""}, {"enName", ""}}}}});
        QCOMPARE(cats.size(), 2);
        const QVariantMap first = cats.at(0).toMap();
        QCOMPARE(first.value("name").toString(), QStringLiteral("Vui vẻ"));
        QCOMPARE(first.value("enName").toString(), QStringLiteral("Happy"));
        QCOMPARE(first.value("query").toString(), QStringLiteral("happy"));
        const QVariantMap second = cats.at(1).toMap();
        QCOMPARE(second.value("enName").toString(), QStringLiteral("Buồn"));
        QCOMPARE(second.value("query").toString(), QStringLiteral("Buồn"));
    }

    void testStickerSuggestKeywordMatch() {
        const QSet<QString> keywords{QStringLiteral("chúc mừng"), QStringLiteral("hi"), QStringLiteral("cam on")};
        QCOMPARE(StickerStore::matchSuggestKeyword(QStringLiteral("Chúc mừng"), keywords, 3), QStringLiteral("chúc mừng"));
        QCOMPARE(StickerStore::matchSuggestKeyword(QStringLiteral("xin chào bạn hi"), keywords, 3), QStringLiteral("hi"));
        QCOMPARE(StickerStore::matchSuggestKeyword(QStringLiteral("nói cảm ơn"), keywords, 2), QStringLiteral("cảm ơn"));
        QCOMPARE(StickerStore::matchSuggestKeyword(QStringLiteral("dòng đầu\nchúc mừng"), keywords, 2), QStringLiteral("chúc mừng"));
        QVERIFY(StickerStore::matchSuggestKeyword(QStringLiteral("chúc mừng năm mới"), keywords, 2).isEmpty());
        QVERIFY(StickerStore::matchSuggestKeyword(QStringLiteral("hello"), keywords, 3).isEmpty());
        QVERIFY(StickerStore::matchSuggestKeyword(QStringLiteral("hi"), {}, 3).isEmpty());
    }

    void testReminderFromJson() {
        const QVariantMap group = ReminderBoard::reminderFromJson(QJsonObject{
            {"id", "rem-1"}, {"creatorId", "u-creator"}, {"emoji", "⏰"}, {"startTime", 1700000000000.0}, {"repeat", 2},
            {"params", QJsonObject{{"title", "Fixture meeting"}}},
            {"responseMem", QJsonObject{{"acceptMember", 3}, {"rejectMember", 1}, {"myResp", 1}}}});
        QCOMPARE(group.value("id").toString(), QStringLiteral("rem-1"));
        QCOMPARE(group.value("title").toString(), QStringLiteral("Fixture meeting"));
        QCOMPARE(group.value("creatorUid").toString(), QStringLiteral("u-creator"));
        QCOMPARE(group.value("repeat").toInt(), 2);
        QCOMPARE(group.value("acceptCount").toInt(), 3);
        QCOMPARE(group.value("rejectCount").toInt(), 1);
        QCOMPARE(group.value("myResponse").toInt(), 1);

        const QVariantMap direct = ReminderBoard::reminderFromJson(QJsonObject{
            {"reminderId", "rem-2"}, {"creatorUid", "u-me"}, {"params", QStringLiteral("{\"title\":\"Fixture call\"}")}});
        QCOMPARE(direct.value("id").toString(), QStringLiteral("rem-2"));
        QCOMPARE(direct.value("title").toString(), QStringLiteral("Fixture call"));
        QVERIFY(!direct.contains("acceptCount"));

        QVERIFY(ReminderBoard::reminderFromJson(QJsonObject{{"emoji", "⏰"}}).isEmpty());
    }

    void testOfficialAccountDetectionPersists() {
        QVERIFY(ZaloClient::isOfficialAccountForTesting(QJsonObject{{"userId", "u-oa-1"}, {"type", 1}}));
        QVERIFY(ZaloClient::isOfficialAccountForTesting(QJsonObject{{"userId", "u-oa-2"}, {"oaInfo", QJsonObject{{"id", 1}}}}));
        QVERIFY(!ZaloClient::isOfficialAccountForTesting(QJsonObject{{"userId", "u-oa-3"}, {"bizPkg", QJsonObject{{"pkgId", 2}}}}));
        QVERIFY(!ZaloClient::isOfficialAccountForTesting(QJsonObject{{"userId", "u-oa-3b"}, {"oa_status", QJsonObject{{"blocked", 0}}}}));
        QVERIFY(!ZaloClient::isOfficialAccountForTesting(QJsonObject{{"userId", "u-oa-4"}, {"type", 0}}));
        QVERIFY(!ZaloClient::isOfficialAccountForTesting(QJsonObject{{"userId", "g-oa-5"}, {"type", 1}}));
        {
            ZaloOfflineStore store;
            store.bindOwner("u-oa-owner");
            store.clearCache();
            store.bindOwner("u-oa-owner");
            QVERIFY(store.saveProfile({"u-oa-1", "Fixture OA", "", false, 0, false, true}));
            QVERIFY(store.saveProfile({"u-oa-6", "Fixture Person", "", false, 0, true, false}));
        }
        ZaloClient client;
        client.openOfflineCacheForTesting("u-oa-owner");
        QVERIFY(client.isOfficialIdForTesting("u-oa-1"));
        QVERIFY(!client.isOfficialIdForTesting("u-oa-6"));
        QVERIFY(client.isOfficialOrSystemAccount("u-sys-1", "Zalo Video"));
        QVERIFY(client.isOfficialOrSystemAccount("u-sys-2", "Zalo Bảo Mật"));
        QVERIFY(client.isOfficialOrSystemAccount("u-sys-3", "ZaloPay"));
        QVERIFY(client.isOfficialOrSystemAccount("u-sys-4", "Thời Tiết"));
        QVERIFY(!client.isOfficialOrSystemAccount("u-sys-5", "Fixture Person"));
        QVERIFY(!client.isOfficialOrSystemAccount("g-sys-6", "Zalo Video"));
    }

    void testStickerSuggestionKeyword() {
        QCOMPARE(ComposerSuggestions::stickerKeyword(QString::fromUtf8("chào bạn")), QString::fromUtf8("bạn"));
        QCOMPARE(ComposerSuggestions::stickerKeyword(QStringLiteral("  hello  ")), QStringLiteral("hello"));
        QVERIFY(ComposerSuggestions::stickerKeyword(QStringLiteral("a")).isEmpty());
        QVERIFY(ComposerSuggestions::stickerKeyword(QStringLiteral("hello\nworld")).isEmpty());
        QVERIFY(ComposerSuggestions::stickerKeyword(QString()).isEmpty());
    }

    void testPollTextsFollowThePollAndTheLanguage() {
        ZaloClient client;
        client.setAppLanguage(QStringLiteral("en"));
        Zalos::Core::Models::PollView poll;
        Zalos::Core::Views::PollTexts texts;
        QCOMPARE(texts.actionText(), QStringLiteral("Vote"));
        QVERIFY(texts.badge().isEmpty() && texts.voters().isEmpty() && texts.reason().isEmpty());
        QSignalSpy changed(&texts, &Zalos::Core::Views::PollTexts::changed);
        texts.setPoll(&poll);
        QCOMPARE(changed.count(), 1);

        QVariantMap state{{"loaded", true}, {"voter_count", 3}, {"can_view_voters", true}, {"action", "change"},
                          {"settings_card_vi", "Fixture vi"}, {"settings_card_en", "Fixture en"}};
        poll.apply(7, state);
        QCOMPARE(changed.count(), 2);
        QCOMPARE(texts.actionText(), QStringLiteral("Change vote"));
        QVERIFY(texts.voters().startsWith(QStringLiteral("3 voters")) && texts.voters().endsWith(QChar(0x203A)));
        QCOMPARE(texts.cardSettings(), QStringLiteral("Fixture en"));
        QVERIFY(texts.badge().isEmpty() && texts.lockText().isEmpty());

        state.insert(QStringLiteral("can_view_voters"), false);
        state.insert(QStringLiteral("action"), QStringLiteral("view"));
        state.insert(QStringLiteral("lock_reason"), QStringLiteral("closed"));
        state.insert(QStringLiteral("is_hide_vote_preview"), true);
        poll.apply(7, state);
        QCOMPARE(texts.voters(), QStringLiteral("3 voters"));
        QCOMPARE(texts.actionText(), QStringLiteral("View options"));
        QCOMPARE(texts.badge(), QStringLiteral("Closed"));
        QCOMPARE(texts.lockText(), QStringLiteral("Poll closed"));
        QVERIFY(texts.reason().isEmpty());

        state.insert(QStringLiteral("lock_reason"), QStringLiteral("expired"));
        poll.apply(7, state);
        QCOMPARE(texts.badge(), QStringLiteral("Ended"));
        state.insert(QStringLiteral("lock_reason"), QString());
        poll.apply(7, state);
        QVERIFY(texts.reason().startsWith(QStringLiteral("You'll see the results")));
        state.insert(QStringLiteral("lock_reason"), QStringLiteral("after_vote"));
        poll.apply(7, state);
        QCOMPARE(texts.reason(), QStringLiteral("You can't change your vote"));

        changed.clear();
        client.setAppLanguage(QStringLiteral("vi"));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(texts.cardSettings(), QStringLiteral("Fixture vi"));
        QCOMPARE(texts.reason(), QStringLiteral("Không thể thay đổi bình chọn"));
    }

    void testPinDetailNamesItsKindAndSkipsBrokenPictures() {
        ZaloClient client;
        client.setAppLanguage(QStringLiteral("en"));
        Zalos::Core::Views::PinDetailView pin;
        QStringList seen;
        for (const int type : {0, 1, 3}) {
            pin.apply(QVariantMap{{"id", "t-1"}, {"type", type}});
            QVERIFY(!pin.hasImages() && pin.image().isEmpty());
            seen << pin.title() + QLatin1Char('/') + pin.glyph();
        }
        seen.sort();
        QCOMPARE(seen, QStringList({QStringLiteral("Pinned message/chat"), QStringLiteral("Pinned note/file"), QStringLiteral("Pinned poll/poll")}));

        const QString first = QStringLiteral("https://images.example.invalid/pin-first.jpg");
        const QString second = QStringLiteral("https://images.example.invalid/pin-second.jpg");
        pin.apply(QVariantMap{{"id", "t-2"}, {"images", QStringList{first, second}}});
        QCOMPARE(pin.image(), first);
        QSignalSpy changed(&pin, &Zalos::Core::Views::PinDetailView::changed);
        client.markMediaBroken(first);
        QVERIFY(changed.count() >= 1);
        QCOMPARE(pin.image(), second);
        client.markMediaBroken(second);
        QVERIFY(pin.hasImages() && pin.image().isEmpty());
        pin.retryImages();
        QCOMPARE(pin.image(), first);
    }

    void testMediaPickerTextsFollowLoginAndLanguage() {
        ZaloClient client;
        client.setAppLanguage(QStringLiteral("en"));
        Zalos::Core::Views::MediaPickerState picker;
        QVERIFY(picker.stickerEmpty().startsWith(QStringLiteral("Connect to Zalo")));
        QVERIFY(picker.gifEmpty().startsWith(QStringLiteral("Connect to Zalo")));
        QCOMPARE(picker.packText(), QStringLiteral("+ Save"));
        QSignalSpy stickers(&picker, &Zalos::Core::Views::MediaPickerState::stickersChanged);
        QSignalSpy gifs(&picker, &Zalos::Core::Views::MediaPickerState::gifsChanged);
        client.setAppLanguage(QStringLiteral("vi"));
        QCOMPARE(stickers.count(), 1);
        QCOMPARE(gifs.count(), 1);
        QCOMPARE(picker.packText(), QStringLiteral("+ Lưu bộ"));
        client.setLoggedInForTesting(true);
        QVERIFY(!picker.stickerEmpty().contains(QStringLiteral("kết nối")));
        QCOMPARE(picker.gifEmpty(), QStringLiteral("Không tìm thấy ảnh GIF phù hợp."));
    }

    void testFriendCardOffersWhatFitsThePerson() {
        ZaloClient client;
        client.setAppLanguage(QStringLiteral("en"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setFriendsForTesting({QStringLiteral("u-card-friend")});
        Zalos::Core::Views::FriendCard card;
        QSignalSpy changed(&card, &Zalos::Core::Views::FriendCard::changed);

        client.viewProfile(QStringLiteral("u-card-friend"));
        QVERIFY(changed.count() >= 1);
        QVERIFY(card.person() && card.canCall() && card.canReport() && !card.canAddFriend());
        QCOMPARE(card.relation(), QStringLiteral("Friend"));

        client.viewProfile(QStringLiteral("u-card-stranger"));
        QVERIFY(card.person() && card.canAddFriend() && !card.canCall());
        QCOMPARE(card.relation(), QStringLiteral("Stranger"));
        QCOMPARE(card.requestText(), QStringLiteral("Add friend"));
        QVERIFY(!card.requestPending());

        client.viewProfile(QStringLiteral("u-me"));
        QVERIFY(!card.person() && !card.canCall() && !card.canAddFriend() && !card.canReport());
        QCOMPARE(card.relation(), QStringLiteral("You"));
        client.setAppLanguage(QStringLiteral("vi"));
        QCOMPARE(card.relation(), QStringLiteral("Bạn"));
    }

    void testInviteTabsCountPeopleAndReturnToReceived() {
        ZaloClient client;
        client.setAppLanguage(QStringLiteral("en"));
        Zalos::Core::Views::InviteTabs tabs;
        const auto value = [&tabs](int row, const char* role) { return tabs.index(row).data(tabs.roleNames().key(role)); };
        QCOMPARE(tabs.rowCount(), 4);
        QCOMPARE(tabs.current(), QStringLiteral("received"));
        QCOMPARE(value(0, "label").toString(), QStringLiteral("Received (0)"));
        QVERIFY(value(0, "current").toBool() && !tabs.vacant());

        Zalos::Core::Models::ContactItem invite;
        invite.id = QStringLiteral("u-invite");
        invite.name = QStringLiteral("Fixture Inviter");
        invite.category = QStringLiteral("invites");
        client.contactModel()->setContacts({invite});
        QCOMPARE(value(0, "label").toString(), QStringLiteral("Received (1)"));

        QSignalSpy reset(&tabs, &QAbstractItemModel::modelReset);
        tabs.setCurrent(QStringLiteral("recommended"));
        QCOMPARE(tabs.current(), QStringLiteral("recommended"));
        QVERIFY(!value(0, "current").toBool() && value(3, "current").toBool());
        QVERIFY(tabs.vacant() && !tabs.canReload());
        QCOMPARE(tabs.emptyTitle(), QStringLiteral("No friend suggestions yet"));
        tabs.setCurrent(QStringLiteral("group_invites"));
        QCOMPARE(tabs.emptyGlyph(), QStringLiteral("group_add"));
        tabs.setCurrent(QStringLiteral("unknown"));
        QCOMPARE(tabs.current(), QStringLiteral("group_invites"));

        client.setAppLanguage(QStringLiteral("vi"));
        QCOMPARE(value(1, "label").toString(), QStringLiteral("Đã gửi (0)"));
        QCOMPARE(tabs.emptyTitle(), QStringLiteral("Không có lời mời vào nhóm nào"));
        QCOMPARE(reset.count(), 0);
        emit client.friendRequestsOpened();
        QCOMPARE(tabs.current(), QStringLiteral("received"));
    }

    void testPollVoteAndCreateDrafts() {
        using Zalos::Core::Models::PollCreateDraft;
        using Zalos::Core::Models::PollView;
        using Zalos::Core::Models::PollVoteDraft;

        PollView poll;
        poll.apply(9001, QVariantMap{
            {"loaded", true}, {"allow_multi_choices", true}, {"can_vote", true}, {"can_view_voters", true},
            {"joined", false}, {"voter_count", 1},
            {"options", QVariantList{
                QVariantMap{{"option_id", 1}, {"content", "Alpha"}, {"voted", true}, {"votes", 1}, {"percent", 100},
                            {"weight", 1.0},
                            {"voters", QVariantList{QVariantMap{{"uid", "u-1"}, {"name", "Fixture Voter"},
                                                                {"avatar", QString()}, {"isMe", false}}}}},
                QVariantMap{{"option_id", 2}, {"content", "Beta"}, {"voted", false}, {"votes", 0}, {"percent", 0},
                            {"weight", 0.0}}}}});

        PollVoteDraft draft;
        draft.setPoll(&poll);
        QVERIFY(draft.isSelected(1));
        QVERIFY(!draft.isSelected(2));
        QVERIFY(!draft.hasChange());

        draft.toggle(2);
        QVERIFY(draft.isSelected(2));
        QVERIFY(draft.hasChange());
        QCOMPARE(draft.selectedIds().size(), qsizetype(2));
        draft.toggle(2);
        QVERIFY(!draft.isSelected(2));
        QVERIFY(!draft.hasChange());

        QVERIFY(draft.isDuplicateOption(QStringLiteral("  alpha ")));
        QVERIFY(!draft.isDuplicateOption(QStringLiteral("Gamma")));
        QVERIFY(!draft.isDuplicateOption(QStringLiteral("   ")));
        draft.addOption(QStringLiteral("  Gamma "));
        QCOMPARE(draft.addedCount(), 1);
        QCOMPARE(draft.addedTexts().first(), QStringLiteral("Gamma"));
        QVERIFY(draft.isAddedVoted(0));
        QVERIFY(draft.isSelected(1));
        QVERIFY(draft.hasChange());
        draft.addOption(QStringLiteral("GAMMA"));
        QCOMPARE(draft.addedCount(), 1);
        QVERIFY(draft.canSubmit());
        draft.toggleAdded(0);
        QVERIFY(!draft.isAddedVoted(0));
        draft.removeAdded(0);
        QCOMPARE(draft.addedCount(), 0);

        draft.rebuildVoters(true);
        QAbstractItemModel* voters = draft.voters();
        QCOMPARE(voters->rowCount(), 4);
        const int kindRole = voters->roleNames().key(QByteArray("kind"));
        QCOMPARE(voters->data(voters->index(0, 0), kindRole).toString(), QStringLiteral("header"));
        QCOMPARE(voters->data(voters->index(1, 0), kindRole).toString(), QStringLiteral("voter"));
        QCOMPARE(voters->data(voters->index(2, 0), kindRole).toString(), QStringLiteral("header"));
        QCOMPARE(voters->data(voters->index(3, 0), kindRole).toString(), QStringLiteral("empty"));

        PollView single;
        single.apply(9002, QVariantMap{
            {"loaded", true}, {"allow_multi_choices", false}, {"can_vote", true},
            {"options", QVariantList{QVariantMap{{"option_id", 5}, {"content", "One"}, {"voted", true}},
                                     QVariantMap{{"option_id", 6}, {"content", "Two"}, {"voted", false}}}}});
        PollVoteDraft radio;
        radio.setPoll(&single);
        QVERIFY(radio.isSelected(5));
        radio.toggle(6);
        QVERIFY(radio.isSelected(6));
        QVERIFY(!radio.isSelected(5));
        radio.addOption(QStringLiteral("Three"));
        QVERIFY(!radio.isSelected(6));
        QVERIFY(radio.isAddedVoted(0));
        QCOMPARE(radio.selectedIds().size(), qsizetype(0));

        PollCreateDraft options;
        QCOMPARE(options.count(), 2);
        const int revision = options.revision();
        options.appendOption();
        QVERIFY(options.revision() > revision);
        options.setOption(2, QStringLiteral("Third"));
        QCOMPARE(options.optionAt(2), QStringLiteral("Third"));
        options.removeOption(0);
        QCOMPARE(options.count(), 2);
        QCOMPARE(options.optionAt(0), QString());
        QCOMPARE(options.optionAt(1), QStringLiteral("Third"));
        options.reset();
        QCOMPARE(options.count(), 2);
        QCOMPARE(options.optionAt(1), QString());
    }

    void testGroupPollsAndManagement() {
        ZaloClient client;
        client.selectConversation("grp-100", "Nhóm Dự Án", "");

        QCOMPARE(client.ui()->showCreatePollModal(), false);
        client.ui()->openCreatePollModal();
        QCOMPARE(client.ui()->showCreatePollModal(), true);

        QSignalSpy noticeSpy(&client, &ZaloClient::notice);
        client.polls()->create("grp-100", QString::fromUtf8("Ăn gì?"), {QString::fromUtf8("Cơm")}, {});
        QVERIFY(noticeSpy.count() >= 1);
        const int beforeOffline = noticeSpy.count();
        client.polls()->create("grp-100", QString::fromUtf8("Họp vào mấy giờ?"), {"9h", "10h", "14h"},
                          QVariantMap{{"allowMultiChoices", true}});
        QVERIFY(noticeSpy.count() > beforeOffline);
        QCOMPARE(client.ui()->showCreatePollModal(), true);
        QCOMPARE(client.messageModel()->rowCount(), 0);
        client.ui()->closeCreatePollModal();

        const int noticesBefore = noticeSpy.count();
        client.polls()->submitChoices(4242, {2}, {}, {});
        QVERIFY(noticeSpy.count() > noticesBefore);
        QCOMPARE(client.polls()->view(4242).value("loaded").toBool(), false);

        const QString groupNameBeforeRename = client.currentConversationName();
        const int noticesBeforeRename = noticeSpy.count();
        client.groupAdmin()->changeGroupName("grp-100", "Nhóm Dự Án 2026");
        QCOMPARE(client.currentConversationName(), groupNameBeforeRename);
        QVERIFY(noticeSpy.count() > noticesBeforeRename);

        client.groupAdmin()->removeMemberFromGroup("grp-100", "u-123");

        client.sendMessage("Thông báo quan trọng cần ghim");
        QString pinTargetId = client.messageModel()->data(client.messageModel()->index(client.messageModel()->rowCount() - 1), MessageModel::IdRole).toString();
        QVERIFY(client.pins()->pins().isEmpty());
        const int noticesBeforePin = noticeSpy.count();
        client.pinMessage(pinTargetId);
        QVERIFY(client.pins()->pins().isEmpty());
        QVERIFY(noticeSpy.count() > noticesBeforePin);

        client.changeFriendAlias("u-123", "Bạn Đồng Nghiệp");
        QVERIFY(noticeSpy.count() >= 2);

        client.sendContactCard("grp-100", "u-999", "Trần Thị B", "0900000013");
        QModelIndex cardIdx = client.messageModel()->index(client.messageModel()->rowCount() - 1);
        QCOMPARE(client.messageModel()->data(cardIdx, MessageModel::MessageTypeRole).toString(), QString("card"));
        QCOMPARE(client.messageModel()->data(cardIdx, MessageModel::TextRole).toString(), QString("Trần Thị B"));
    }

    void testGroupAdminLinksRequestsAndInvites() {
        QVERIFY(GroupAdmin::isGroupLink("https://zalo.me/g/abcdef123"));
        QVERIFY(GroupAdmin::isGroupLink("zalo.me/g/abcdef123/"));
        QVERIFY(GroupAdmin::isGroupLink("http://www.zalo.me/g/Ab_c-12?src=share"));
        QVERIFY(!GroupAdmin::isGroupLink("https://zalo.me/0123456789"));
        QVERIFY(!GroupAdmin::isGroupLink("https://example.com/g/abcdef123"));
        QVERIFY(!GroupAdmin::isGroupLink("https://zalo.me/g/"));
        QCOMPARE(GroupAdmin::normalizeGroupLink(" zalo.me/g/abcdef123?x=1 "), QString("https://zalo.me/g/abcdef123"));

        QString role = "member";
        QStringList notices, reloaded;
        QSet<QString> known{"g-known"};
        GroupAdmin::Hooks hooks;
        hooks.session = []() -> ZaloSession* { return nullptr; };
        hooks.myRole = [&role](const QString&) { return role; };
        hooks.isMember = [&known](const QString& id) { return known.contains(id); };
        hooks.notice = [&notices](const QString& t) { notices << t; };
        hooks.groupChanged = [&reloaded](const QString& id) { reloaded << id; };
        GroupAdmin admin(hooks);

        admin.openManage("g-1");
        QVERIFY(admin.manageOpen());
        QCOMPARE(reloaded, QStringList{"g-1"});
        QVERIFY(admin.settings().isEmpty());
        QVERIFY(!admin.canAdminister());
        QSignalSpy settingsSpy(&admin, &GroupAdmin::settingsChanged);
        admin.rememberSettings("g-1", QJsonObject{{"joinAppr", 1}, {"lockSendMsg", 0}, {"blockName", 1}});
        QCOMPARE(settingsSpy.count(), 1);
        QCOMPARE(admin.settings().value("joinAppr").toBool(), true);
        QCOMPARE(admin.settings().value("lockSendMsg").toBool(), false);
        QCOMPARE(admin.settings().value("blockName").toBool(), true);
        admin.rememberSettings("g-other", QJsonObject{{"joinAppr", 0}});
        QCOMPARE(settingsSpy.count(), 2);
        admin.setSetting("joinAppr", false);
        QCOMPARE(admin.settings().value("joinAppr").toBool(), true);
        role = "admin";
        QVERIFY(admin.canAdminister());

        admin.applyLinkDetailForTesting(QJsonObject{{"link", "https://zalo.me/g/xyz789"}, {"enabled", 1},
                                                    {"expiration_date", 1700000000}});
        QCOMPARE(admin.link().value("enabled").toBool(), true);
        QCOMPARE(admin.link().value("link").toString(), QString("https://zalo.me/g/xyz789"));
        QCOMPARE(admin.link().value("expiration").toLongLong(), 1700000000000LL);
        admin.applyLinkDetailForTesting(QJsonObject{{"link", "https://zalo.me/g/xyz789"}, {"enabled", 0}});
        QCOMPARE(admin.link().value("enabled").toBool(), false);
        QVERIFY(admin.link().value("link").toString().isEmpty());
        QCOMPARE(admin.link().value("loaded").toBool(), true);

        admin.applyPendingForTesting(QJsonObject{{"time", 1}, {"users", QJsonArray{
            QJsonObject{{"uid", "u-p1"}, {"dpn", "Fixture P1"}, {"avatar", ""}},
            QJsonObject{{"uid", ""}, {"dpn", "no id"}}}}});
        QCOMPARE(admin.pending().size(), 1);
        QCOMPARE(admin.pending().first().toMap().value("name").toString(), QString("Fixture P1"));
        QVERIFY(admin.pendingLoaded());
        admin.applyBlockedForTesting(QJsonObject{{"blocked_members", QJsonArray{
            QJsonObject{{"id", "u-b1"}, {"dName", ""}, {"zaloName", "Fixture B1"}}}}, {"has_more", 0}});
        QCOMPARE(admin.blocked().size(), 1);
        QCOMPARE(admin.blocked().first().toMap().value("name").toString(), QString("Fixture B1"));

        admin.closeManage();
        QVERIFY(!admin.manageOpen());
        QVERIFY(admin.groupId().isEmpty());
        admin.openManage("g-1");
        QVERIFY(admin.pending().isEmpty());
        QVERIFY(!admin.pendingLoaded());
        QCOMPARE(admin.settings().value("joinAppr").toBool(), true);

        admin.openJoin("");
        QVERIFY(admin.joinOpen());
        admin.previewLink("https://example.com/x");
        QVERIFY(!admin.preview().value("error").toString().isEmpty());
        admin.previewLink("https://zalo.me/g/abcdef123");
        QVERIFY(!admin.preview().value("error").toString().isEmpty());
        admin.applyPreviewForTesting("https://zalo.me/g/abcdef123", QJsonObject{
            {"groupId", "g-known"}, {"name", "Fixture Group"}, {"desc", ""}, {"totalMember", 42},
            {"currentMems", QJsonArray{QJsonObject{{"id", "u-1"}, {"dName", "A"}}}},
            {"setting", QJsonObject{{"joinAppr", 1}}}});
        QCOMPARE(admin.preview().value("isMember").toBool(), true);
        QCOMPARE(admin.preview().value("needsApproval").toBool(), true);
        QCOMPARE(admin.preview().value("totalMember").toInt(), 42);
        QCOMPARE(admin.preview().value("members").toList().size(), 1);
        admin.closeJoin();
        QVERIFY(!admin.joinOpen());
        QVERIFY(admin.preview().isEmpty());

        QStringList failed;
        const QStringList done = GroupAdmin::invitedGroupsForTesting(QJsonObject{{"grid_message_map", QJsonObject{
            {"g-a", QJsonObject{{"error_code", 0}}}, {"g-b", QJsonObject{{"error_code", 269}}}}}}, &failed);
        QCOMPARE(done, QStringList{"g-a"});
        QCOMPARE(failed, QStringList{"g-b"});

        admin.openJoin("");
        admin.reset();
        QVERIFY(!admin.manageOpen());
        QVERIFY(!admin.joinOpen());
        admin.openManage("g-1");
        QVERIFY(admin.settings().isEmpty());

        ZaloClient client;
        client.setMyUidForTesting("u-me");
        client.applyGroupInfoForTesting(QJsonObject{
            {"g-2", QJsonObject{{"name", "Beta"}, {"memVerList", QJsonArray{"u-me_0", "u-x_0"}}, {"creatorId", "u-me"},
                                {"setting", QJsonObject{{"lockSendMsg", 1}}}}},
            {"g-1", QJsonObject{{"name", "Alpha"}, {"memVerList", QJsonArray{"u-me_0"}}, {"creatorId", "u-me"}}}});
        QCOMPARE(client.groupAdmin()->settingsOf("g-2").value("lockSendMsg").toInt(), 1);
        const auto groups = client.groupsForInvite("u-x");
        QCOMPARE(groups.size(), 2);
        QCOMPARE(groups.at(0).name, QString("Alpha"));
        QCOMPARE(groups.at(0).isMember, false);
        QCOMPARE(groups.at(1).isMember, true);
        client.links()->openLink("https://zalo.me/g/abcdef123");
        QVERIFY(client.groupAdmin()->joinOpen());
        client.groupAdmin()->closeJoin();
        client.groupAdmin()->openManage("g-2");
        QVERIFY(client.groupAdmin()->canAdminister());
        QCOMPARE(client.groupAdmin()->settings().value("lockSendMsg").toBool(), true);
        client.groupAdmin()->closeManage();
    }

    void testLabelsAndContactCards() {
        QStringList notices;
        QHash<QString, QVariantMap> applied;
        LabelManager::Hooks hooks;
        hooks.session = []() -> ZaloSession* { return nullptr; };
        hooks.isGroup = [](const QString& id) { return id.startsWith("9"); };
        hooks.notice = [&notices](const QString& t) { notices << t; };
        hooks.apply = [&applied](const QHash<QString, QVariantMap>& m) { applied = m; };
        LabelManager labels(hooks);
        QVERIFY(!labels.loaded());
        QCOMPARE(labels.palette().size(), 8);

        const QJsonArray server{
            QJsonObject{{"id", 2}, {"text", "Công việc"}, {"textKey", "STR_LABEL_WORK"}, {"color", "#0068FF"}, {"offset", 1},
                        {"conversations", QJsonArray{"g9001", "101"}}, {"emoji", ""}, {"createTime", 1}},
            QJsonObject{{"id", 1}, {"text", "Khách hàng"}, {"color", "D91B1B"}, {"offset", 0},
                        {"conversations", QJsonArray{"102"}}, {"emoji", ""}, {"createTime", 1}}};
        labels.applyServer(QJsonObject{{"labelData", QString::fromUtf8(QJsonDocument(server).toJson())}, {"version", 7}});
        QVERIFY(labels.loaded());
        QCOMPARE(labels.versionForTesting(), 7);
        QCOMPARE(labels.labels().size(), 2);
        QCOMPARE(labels.labels().first().toMap().value("text").toString(), QString("Khách hàng"));
        QCOMPARE(labels.labels().first().toMap().value("color").toString(), QString("#D91B1B"));
        QCOMPARE(labels.labels().at(1).toMap().value("count").toInt(), 2);
        QCOMPARE(applied.value("9001").value("id").toInt(), 2);
        QCOMPARE(applied.value("102").value("text").toString(), QString("Khách hàng"));
        QCOMPARE(labels.labelOf("101"), 2);
        QCOMPARE(LabelManager::decodeConvId("g123"), QString("123"));
        QCOMPARE(LabelManager::decodeConvId("u-b"), QString("u-b"));
        QCOMPARE(LabelManager::encodeConvId("123", true), QString("g123"));

        QJsonArray next = labels.assignedForTesting("101", 1);
        QCOMPARE(next.at(0).toObject().value("conversations").toArray().size(), 2);
        QCOMPARE(next.at(1).toObject().value("conversations").toArray(), QJsonArray{"g9001"});
        next = labels.assignedForTesting("101", 2);
        QCOMPARE(next.at(1).toObject().value("conversations").toArray(), QJsonArray{"g9001"});
        next = labels.assignedForTesting("9002", 1);
        QVERIFY(next.at(0).toObject().value("conversations").toArray().contains(QJsonValue("g9002")));

        labels.assign("101", 1);
        QCOMPARE(labels.labelOf("101"), 2);
        QCOMPARE(labels.lastSubmittedForTesting().at(0).toObject().value("conversations").toArray().size(), 2);
        QVERIFY(!notices.isEmpty());

        labels.assignMany({"101", "102", "101", "9003"}, 1);
        QCOMPARE(labels.lastSubmittedForTesting().at(0).toObject().value("conversations").toArray(),
                 (QJsonArray{"101", "102", "g9003"}));
        QCOMPARE(labels.lastSubmittedForTesting().at(1).toObject().value("conversations").toArray(), QJsonArray{"g9001"});
        labels.assignMany({"102"}, 1);
        QCOMPARE(labels.lastSubmittedForTesting().at(0).toObject().value("conversations").toArray(), QJsonArray{});
        QCOMPARE(labels.lastSubmittedForTesting().at(1).toObject().value("conversations").toArray(), (QJsonArray{"g9001", "101"}));
        const QJsonArray beforeMissing = labels.lastSubmittedForTesting();
        const qsizetype noticesBeforeMissing = notices.size();
        labels.assignMany({"101"}, 99);
        QCOMPARE(labels.lastSubmittedForTesting(), beforeMissing);
        QCOMPARE(notices.size(), noticesBeforeMissing + 1);

        QVERIFY(!labels.create("  ", "#4BC377").isEmpty());
        QVERIFY(!labels.create(QString(31, 'x'), "#4BC377").isEmpty());
        QVERIFY(!labels.create("khách hàng", "#4BC377").isEmpty());
        QVERIFY(labels.create("Bạn bè", "#4BC377").isEmpty());
        QCOMPARE(labels.lastSubmittedForTesting().size(), 3);
        QCOMPARE(labels.lastSubmittedForTesting().at(2).toObject().value("id").toInt(), 3);
        QCOMPARE(labels.lastSubmittedForTesting().at(2).toObject().value("offset").toInt(), 2);
        QVERIFY(labels.edit(2, "Việc gấp", "#FF6905").isEmpty());
        const QJsonObject edited = labels.lastSubmittedForTesting().at(1).toObject();
        QCOMPARE(edited.value("text").toString(), QString("Việc gấp"));
        QVERIFY(!edited.contains("textKey"));
        QCOMPARE(edited.value("color").toString(), QString("#FF6905"));
        labels.move(2, -1);
        QCOMPARE(labels.lastSubmittedForTesting().at(0).toObject().value("id").toInt(), 2);
        QCOMPARE(labels.lastSubmittedForTesting().at(0).toObject().value("offset").toInt(), 0);
        labels.remove(1);
        QCOMPARE(labels.lastSubmittedForTesting().size(), 1);
        QCOMPARE(labels.lastSubmittedForTesting().at(0).toObject().value("offset").toInt(), 0);
        QJsonArray full;
        for (int i = 1; i <= 15; ++i) full.append(QJsonObject{{"id", i}, {"text", QString("L%1").arg(i)}, {"offset", i}});
        labels.applyServer(QJsonObject{{"labelData", full}, {"version", 8}});
        QVERIFY(!labels.create("L16", "#4BC377").isEmpty());

        ConversationModel convs;
        ConversationItem a; a.id = "u-a"; a.name = "A"; a.tag = "stale"; a.tagColor = "#000000";
        ConversationItem b; b.id = "u-b"; b.name = "B";
        convs.setConversations({a, b});
        convs.setCategoryFilter("");
        QHash<QString, QVariantMap> map;
        map.insert("u-b", QVariantMap{{"id", 4}, {"text", "VIP"}, {"color", "#D91B1B"}});
        convs.applyLabels(map);
        auto rowOf = [&convs](const QString& id) {
            for (int r = 0; r < convs.rowCount(); ++r)
                if (convs.data(convs.index(r), ConversationModel::IdRole).toString() == id) return r;
            return -1;
        };
        QCOMPARE(convs.data(convs.index(rowOf("u-a")), ConversationModel::TagRole).toString(), QString());
        QCOMPARE(convs.data(convs.index(rowOf("u-b")), ConversationModel::LabelIdRole).toInt(), 4);
        convs.setLabelFilter(4);
        QCOMPARE(convs.rowCount(), 1);
        ConversationItem c; c.id = "u-c"; c.name = "C";
        convs.setLabelFilter(0);
        map.insert("u-c", QVariantMap{{"id", 4}, {"text", "VIP"}, {"color", "#D91B1B"}});
        convs.applyLabels(map);
        convs.addConversation(c);
        QCOMPARE(convs.data(convs.index(rowOf("u-c")), ConversationModel::LabelIdRole).toInt(), 4);

        ZaloClient client;
        const MessageItem card = client.toMessageItemForTesting(QJsonObject{
            {"msgId", "c1"}, {"uidFrom", "u-a"}, {"idTo", "u-me"}, {"msgType", "chat.recommended"}, {"ts", "1700000000000"},
            {"content", QJsonObject{{"action", "recommened.user"}, {"title", "Fixture Person"}, {"thumb", "https://example.com/a.jpg"},
                                    {"params", "u-card"}, {"description", QString::fromUtf8(QJsonDocument(QJsonObject{{"phone", "0900000000"}, {"qrCodeUrl", "https://example.com/qr"}}).toJson(QJsonDocument::Compact))}}}}, false);
        QCOMPARE(card.messageType(), QString("card"));
        QCOMPARE(card.text, QString("Fixture Person"));
        QCOMPARE(card.extra().value("uid").toString(), QString("u-card"));
        QCOMPARE(card.extra().value("phone").toString(), QString("0900000000"));
        QCOMPARE(card.mediaUrl(), QString("https://example.com/a.jpg"));
        const MessageItem link = client.toMessageItemForTesting(QJsonObject{
            {"msgId", "l1"}, {"uidFrom", "u-a"}, {"idTo", "u-me"}, {"msgType", "chat.recommended"}, {"ts", "1700000000000"},
            {"content", QJsonObject{{"action", "recommened.link"}, {"title", "Page"}, {"href", "https://example.com"}}}}, false);
        QCOMPARE(link.messageType(), QString("link"));

        client.selectConversation("u-a", "A", "");
        client.openShareCard("u-card", "Fixture Person");
        QCOMPARE(client.ui()->forwardMode(), QString("card"));
        QCOMPARE(client.ui()->forwardCardUid(), QString("u-card"));
        client.ui()->closeForwardModal();
        QCOMPARE(client.ui()->forwardMode(), QString("message"));
        client.openSendCardPicker();
        QCOMPARE(client.ui()->forwardMode(), QString("pickContact"));
        client.ui()->closeForwardModal();
        client.sendContactCard("u-a", "u-card", "Fixture Person");
        const int last = client.messageModel()->rowCount() - 1;
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(last), MessageModel::MessageTypeRole).toString(), QString("card"));
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(last), MessageModel::StatusRole).toString(), QString("failed"));
    }


    void testForwardTargetsFilterWithoutRebuilding() {
        using Zalos::Core::Views::ForwardTargetModel;
        ZaloClient client;
        QVector<ConversationItem> items;
        constexpr int kTotal = 400;
        for (int i = 0; i < kTotal; ++i) {
            ConversationItem item;
            item.id = QStringLiteral("u-many-%1").arg(i);
            item.name = QStringLiteral("Fixture %1").arg(i);
            item.lastTs = 1000 + i;
            items.append(item);
        }
        items[5].name = QStringLiteral("Đặng Thị Mẫu");
        items[6].name = QStringLiteral("Mẫu Đặng");
        items[7].isPinned = true;
        client.conversationModel()->setCategoryFilter(QString());
        client.conversationModel()->setConversations(items);
        client.hiddenChats()->setThreads({QStringLiteral("u-many-399")});

        ForwardTargetModel targets;
        targets.watch(client.conversationModel());
        targets.setRows(client.conversationsForForward());
        auto* shown = targets.filtered();
        const auto idAt = [shown](int row) { return shown->index(row, 0).data(ForwardTargetModel::ConvIdRole).toString(); };
        QCOMPARE(shown->count(), kTotal - 1);
        QCOMPARE(idAt(0), QStringLiteral("u-many-7"));
        QCOMPARE(idAt(1), QStringLiteral("u-many-398"));

        const auto childCount = [&targets]() { return targets.findChildren<QObject*>(QString(), Qt::FindDirectChildrenOnly).size(); };
        const qsizetype objects = childCount();
        QSignalSpy resets(&targets, &QAbstractItemModel::modelReset);
        QSignalSpy inserts(&targets, &QAbstractItemModel::rowsInserted);
        QSignalSpy changes(&targets, &QAbstractItemModel::dataChanged);
        const QStringList queries{QStringLiteral("f"), QStringLiteral("fix"), QStringLiteral("fixture 1"), QStringLiteral("dang"),
                                  QStringLiteral("mau dang"), QStringLiteral("  ĐẶNG   mẫu "), QStringLiteral("absent"), QString()};
        QElapsedTimer timer;
        timer.start();
        for (const QString& query : queries) shown->setQuery(query);
        qInfo("forward targets: %d conversations, %d queries, %d QObjects under the model, %d source resets, %lld us",
              kTotal, int(queries.size()), int(childCount()), int(resets.size()), static_cast<long long>(timer.nsecsElapsed() / 1000));
        QCOMPARE(childCount(), objects);
        QCOMPARE(objects, qsizetype(1));
        QCOMPARE(resets.size() + inserts.size() + changes.size(), 0);
        QVERIFY(!targets.stale());
        QCOMPARE(shown->count(), kTotal - 1);

        shown->setQuery(QStringLiteral("  ĐẶNG   mẫu "));
        QCOMPARE(shown->count(), 2);
        QCOMPARE(idAt(0), QStringLiteral("u-many-6"));
        QCOMPARE(idAt(1), QStringLiteral("u-many-5"));
        shown->setQuery(QStringLiteral("fixture 399"));
        QCOMPARE(shown->count(), 0);
        shown->setQuery(QString());

        ConversationItem late;
        late.id = QStringLiteral("u-late");
        late.name = QStringLiteral("Late Fixture");
        late.lastTs = 9000;
        client.conversationModel()->upsertConversation(late);
        QVERIFY(targets.stale());
        targets.setRows(client.conversationsForForward());
        QCOMPARE(idAt(1), QStringLiteral("u-late"));
        QCOMPARE(resets.size(), 0);
    }

    void testForwardModalKeepsPicksAcrossQueries() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        ConversationItem first;
        first.id = QStringLiteral("u-first");
        first.name = QStringLiteral("Đặng Fixture");
        first.lastTs = 2000;
        ConversationItem second;
        second.id = QStringLiteral("u-second");
        second.name = QStringLiteral("Other Fixture");
        second.lastTs = 1000;
        client.conversationModel()->setConversations({first, second});

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        client.openShareCard(QStringLiteral("u-card"), QStringLiteral("Fixture Person"));
        QQuickItem* list = nullptr;
        QTRY_VERIFY((list = window->findChild<QQuickItem*>(QStringLiteral("forwardTargetList"))) != nullptr);
        auto* search = window->findChild<QQuickItem*>(QStringLiteral("forwardSearch"));
        QVERIFY(search != nullptr);
        QTRY_COMPARE(list->property("count").toInt(), 2);
        QQuickItem* row = nullptr;
        QTRY_VERIFY((row = findVisible(list, QStringLiteral("forwardTargetRow"))) != nullptr);
        QTest::qWait(250);
        QVERIFY(row->property("checkable").toBool());
        QVERIFY(!row->property("checked").toBool());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, row->mapToScene(QPointF(16, row->height() / 2.0)).toPoint());
        QTRY_VERIFY(row->property("checked").toBool());
        QQuickItem* send = nullptr;
        QTRY_VERIFY((send = findVisible(window->contentItem(), QStringLiteral("forwardSendPicked"))) != nullptr);
        const QString picked = send->property("text").toString();

        auto* model = qobject_cast<QAbstractItemModel*>(list->property("model").value<QObject*>());
        QVERIFY(model != nullptr);
        const auto firstId = [model]() {
            return model->index(0, 0).data(Zalos::Core::Views::ForwardTargetModel::ConvIdRole).toString();
        };
        search->setProperty("text", QStringLiteral("other"));
        QTRY_COMPARE(firstId(), QStringLiteral("u-second"));
        QCOMPARE(list->property("count").toInt(), 1);
        QCOMPARE(send->property("text").toString(), picked);
        search->setProperty("text", QStringLiteral("dang"));
        QTRY_COMPARE(firstId(), QStringLiteral("u-first"));
        QCOMPARE(list->property("count").toInt(), 1);
        search->setProperty("text", QString());
        QTRY_COMPARE(list->property("count").toInt(), 2);
        QCOMPARE(send->property("text").toString(), picked);
        client.ui()->closeForwardModal();
    }

    void testGroupInfoCarriesDescription() {
        ZaloClient client;
        client.applyGroupInfoForTesting(QJsonObject{{QStringLiteral("g-desc"), QJsonObject{{QStringLiteral("name"), QStringLiteral("Nhóm")},
                                                                                          {QStringLiteral("desc"), QStringLiteral("Mô tả mẫu")}}}});
        QCOMPARE(client.groupDescription(QStringLiteral("g-desc")), QStringLiteral("Mô tả mẫu"));
        client.applyGroupInfoForTesting(QJsonObject{{QStringLiteral("g-desc"), QJsonObject{{QStringLiteral("name"), QStringLiteral("Nhóm")}}}});
        QCOMPARE(client.groupDescription(QStringLiteral("g-desc")), QString());
    }

    void testGroupUpdateEventRefreshesDescription() {
        ZaloClient client;
        client.applyGroupInfoForTesting(QJsonObject{{QStringLiteral("g-live"), QJsonObject{{QStringLiteral("name"), QStringLiteral("Nhóm")},
                                                                                           {QStringLiteral("desc"), QStringLiteral("Cũ")}}}});
        client.handleSyncControlForTesting(QStringLiteral("group"), QStringLiteral("update"),
                                           QJsonObject{{QStringLiteral("groupId"), QStringLiteral("g-live")},
                                                       {QStringLiteral("groupName"), QStringLiteral("Nhóm")},
                                                       {QStringLiteral("gdesc"), QStringLiteral("Mới")}});
        QCOMPARE(client.groupDescription(QStringLiteral("g-live")), QStringLiteral("Mới"));
    }

    void testLabelSetMembersReplacesAssignmentsInOneSubmit() {
        LabelManager::Hooks hooks;
        hooks.session = []() -> ZaloSession* { return nullptr; };
        hooks.isGroup = [](const QString& id) { return id.startsWith("9"); };
        hooks.notice = [](const QString&) {};
        hooks.apply = [](const QHash<QString, QVariantMap>&) {};
        LabelManager labels(hooks);
        const QJsonArray server{
            QJsonObject{{"id", 1}, {"text", "A"}, {"color", "#0068FF"}, {"offset", 0},
                        {"conversations", QJsonArray{"101", "g9001"}}, {"emoji", ""}, {"createTime", 1}},
            QJsonObject{{"id", 2}, {"text", "B"}, {"color", "#D91B1B"}, {"offset", 1},
                        {"conversations", QJsonArray{"102"}}, {"emoji", ""}, {"createTime", 1}}};
        labels.applyServer(QJsonObject{{"labelData", QString::fromUtf8(QJsonDocument(server).toJson())}, {"version", 3}});
        QVERIFY(labels.loaded());

        const auto membersOf = [&labels](int row) {
            return labels.lastSubmittedForTesting().at(row).toObject().value("conversations").toArray();
        };
        labels.setMembers(2, {QStringLiteral("101"), QStringLiteral("9002"), QStringLiteral("101"), QStringLiteral("102")}, {QStringLiteral("102")});
        QCOMPARE(labels.lastSubmittedForTesting().size(), 2);
        QCOMPARE(membersOf(0), QJsonArray{"g9001"});
        QCOMPARE(membersOf(1), QJsonArray({"101", "g9002", "102"}));
        QCOMPARE(labels.labelOf("101"), 1);

        labels.setMembers(1, {}, {QStringLiteral("101"), QStringLiteral("9001")});
        QCOMPARE(membersOf(0), QJsonArray{});
        QCOMPARE(membersOf(1), QJsonArray{"102"});

        labels.setMembers(1, {}, {QStringLiteral("101")});
        QCOMPARE(membersOf(0), QJsonArray{"g9001"});

        labels.setMembers(1, {QStringLiteral("101")}, {QStringLiteral("101"), QStringLiteral("102")});
        QCOMPARE(membersOf(0), QJsonArray({"g9001", "101"}));
        QCOMPARE(membersOf(1), QJsonArray{"102"});

        const QJsonArray before = labels.lastSubmittedForTesting();
        labels.setMembers(99, {QStringLiteral("101")}, {});
        QCOMPARE(labels.lastSubmittedForTesting(), before);
    }

    void testStickerInfoLeavesMemoryAndComesBack() {
        QTemporaryDir dir;
        StickerStore::Hooks hooks;
        hooks.session = []() -> ZaloSession* { return nullptr; };
        const auto sticker = [](int id) {
            return StickerStore::describe(QJsonObject{{"id", id}, {"cateId", 5}, {"stickerUrl", QStringLiteral("https://example.com/%1.png").arg(id)}});
        };
        StickerStore store(hooks);
        store.setCacheFile(dir.filePath("info.json"));
        store.remember(sticker(21));
        QCOMPARE(store.residentInfoCount(), 1);
        QCOMPARE(store.info("21"), sticker(21));
        QVERIFY(store.info("999").isEmpty());
        store.releaseInfo();
        QCOMPARE(store.residentInfoCount(), 0);
        QCOMPARE(store.info("21").value("url").toString(), QString("https://example.com/21.png"));
        QCOMPARE(store.residentInfoCount(), 1);

        store.releaseInfo();
        store.remember(sticker(22));
        store.releaseInfo();
        QCOMPARE(store.info("21").value("url").toString(), QString("https://example.com/21.png"));
        QCOMPARE(store.info("22").value("url").toString(), QString("https://example.com/22.png"));

        QVERIFY(QFile::remove(dir.filePath("info.json")));
        store.releaseInfo();
        QCOMPARE(store.info("22").value("url").toString(), QString("https://example.com/22.png"));

        QFile blocker(dir.filePath("blocked"));
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        blocker.close();
        StickerStore unsaved(hooks);
        unsaved.setCacheFile(dir.filePath("blocked/info.json"));
        unsaved.remember(sticker(23));
        unsaved.releaseInfo();
        unsaved.releaseInfo();
        QCOMPARE(unsaved.residentInfoCount(), 1);

        ZaloClient client;
        client.stickers()->setCacheFile(dir.filePath("client.json"));
        client.stickers()->remember(sticker(24));
        client.trimMemoryForBackground();
        QCOMPARE(client.stickers()->residentInfoCount(), 0);
        QCOMPARE(client.stickers()->info("24").value("url").toString(), QString("https://example.com/24.png"));
    }

    void testInfoPanelOpensTheOriginalAvatar() {
        const QString peer = QStringLiteral("u-avatar-peer");
        const QString group = QStringLiteral("g-avatar-group");
        const QString thumb = QStringLiteral("https://example.com/s120/peer.jpg");
        const QString full = QStringLiteral("https://example.com/s240/peer.jpg");
        const QString groupThumb = QStringLiteral("https://example.com/s120/group.jpg");
        const QString groupFull = QStringLiteral("https://example.com/s0/group.jpg");
        bool online = false;
        const QJsonObject groupInfo{{"name", "Fixture Avatar Group"}, {"totalMember", 3}, {"avt", groupThumb}, {"fullAvt", groupFull}};
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (online && r.target.contains(QStringLiteral("/api/social/profile/avatar")))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"full_avatar", full}});
            if (online && r.target.contains(QStringLiteral("/api/group/getmg-v2")))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"gridInfoMap", QJsonObject{{group, groupInfo}}}});
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setUserForTesting(peer, QStringLiteral("Fixture Peer"), thumb);
        client.selectConversation(peer, QStringLiteral("Fixture Peer"), thumb);

        Zalos::Core::Views::ConversationInfoView view;
        Zalos::Core::Views::ImageViewerState shown;
        QSignalSpy viewer(&view, &Zalos::Core::Views::ConversationInfoView::viewerRequested);
        connect(&view, &Zalos::Core::Views::ConversationInfoView::viewerRequested, &shown, &Zalos::Core::Views::ImageViewerState::show);
        connect(&view, &Zalos::Core::Views::ConversationInfoView::viewerUpgraded, &shown, &Zalos::Core::Views::ImageViewerState::replaceShown);
        view.setClient(&client);
        view.setActive(true);
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/social/profile/avatar")), 1, 5000);
        QTest::qWait(50);

        online = true;
        view.openAvatar();
        QCOMPARE(shown.currentUrl(), thumb);
        QTRY_COMPARE_WITH_TIMEOUT(shown.currentUrl(), full, 5000);
        QCOMPARE(viewer.count(), 1);
        shown.close();
        view.openAvatar();
        QCOMPARE(shown.currentUrl(), full);
        shown.close();

        const QString newThumb = QStringLiteral("https://example.com/s120/peer-new.jpg");
        client.setUserForTesting(peer, QStringLiteral("Fixture Peer"), newThumb);
        QVERIFY(client.fullAvatarOf(peer).isEmpty());

        client.setGroupForTesting(group, QStringLiteral("Fixture Avatar Group"), groupThumb);
        client.selectConversation(group, QStringLiteral("Fixture Avatar Group"), groupThumb);
        QTRY_COMPARE_WITH_TIMEOUT(client.fullAvatarOf(group), groupFull, 5000);
        view.openAvatar();
        QCOMPARE(shown.currentUrl(), groupFull);
        shown.close();
        QVERIFY(!shown.isOpen());
        shown.replaceShown(groupFull, QVariantList{QVariantMap{{"url", thumb}}});
        QVERIFY(!shown.isOpen());
    }

    void testStickerStore() {
        QVariantMap a = StickerStore::describe(QJsonObject{{"id", 11}, {"cateId", 5}, {"type", 7}, {"ext", 2},
            {"stickerUrl", "https://example.com/s.png"}, {"stickerSpriteUrl", "https://example.com/s.webp"}, {"totalFrames", 1}});
        QCOMPARE(a.value("animatedUrl").toString(), QString("https://example.com/s.webp"));
        QCOMPARE(a.value("url").toString(), QString("https://example.com/s.png"));
        QVariantMap b = StickerStore::describe(QJsonObject{{"id", 12}, {"cateId", 5}, {"ext", 0}, {"totalFrames", 16},
            {"duration", 80}, {"stickerUrl", "https://example.com/t.png"}, {"stickerSpriteUrl", "https://example.com/t-sprite.png"},
            {"stickerWebpUrl", QJsonValue::Null}});
        QCOMPARE(b.value("spriteUrl").toString(), QString("https://example.com/t-sprite.png"));
        QCOMPARE(b.value("frames").toInt(), 16);
        QCOMPARE(b.value("duration").toInt(), 80);
        QVERIFY(b.value("animatedUrl").toString().isEmpty());
        QVariantMap c = StickerStore::describe(QJsonObject{{"id", 13}, {"stickerUrl", "https://example.com/u.png"},
            {"stickerWebpUrl", "https://example.com/u.webp"}, {"totalFrames", 10}, {"stickerSpriteUrl", "https://example.com/u-sprite.png"}});
        QCOMPARE(c.value("animatedUrl").toString(), QString("https://example.com/u.webp"));
        QVERIFY(c.value("spriteUrl").toString().isEmpty());
        QVERIFY(StickerStore::describe(QJsonObject{{"id", 0}}).isEmpty());
        QCOMPARE(StickerStore::stickerArray(QJsonObject{{"stickers", QJsonArray{1, 2}}}).size(), 2);

        QTemporaryDir dir;
        QString sent;
        StickerStore::Hooks hooks;
        hooks.session = []() -> ZaloSession* { return nullptr; };
        hooks.send = [&sent](qint64 id, qint64 cate, int type) { sent = QString("%1/%2/%3").arg(id).arg(cate).arg(type); };
        hooks.account = []() { return QString("u-sticker-fixture"); };
        QSettings().remove("stickers/recent/u-sticker-fixture");
        {
            StickerStore store(hooks);
            store.setCacheFile(dir.filePath("info.json"));
            store.applyPersonalForTesting(QJsonObject{{"sticker_cates", QJsonArray{5, 9}}, {"version", 3}});
            store.applyCatalogForTesting(QJsonArray{QJsonObject{{"id", 5}, {"name", "Fixture Pack"}, {"iconUrl", "https://example.com/i.png"}}});
            QCOMPARE(store.categories().size(), 2);
            QCOMPARE(store.categories().first().toMap().value("name").toString(), QString("Fixture Pack"));
            store.applyCategoryForTesting(5, QJsonArray{QJsonObject{{"id", 12}, {"cateId", 5}, {"totalFrames", 16},
                {"stickerUrl", "https://example.com/t.png"}, {"stickerSpriteUrl", "https://example.com/t-sprite.png"}}});
            store.selectCategory(5);
            QCOMPARE(store.stickers().size(), 1);
            QCOMPARE(store.info("12").value("frames").toInt(), 16);
            store.send(store.stickers().first().toMap());
            QCOMPARE(sent, QString("12/5/0"));
            QCOMPARE(store.categories().first().toMap().value("id").toInt(), int(StickerStore::kRecentId));
            store.selectCategory(StickerStore::kRecentId);
            QCOMPARE(store.stickers().size(), 1);
        }
        StickerStore again(hooks);
        again.setCacheFile(dir.filePath("info.json"));
        QCOMPARE(again.info("12").value("spriteUrl").toString(), QString("https://example.com/t-sprite.png"));
        QSettings().remove("stickers/recent/u-sticker-fixture");

        ZaloClient client;
        client.stickers()->remember(b);
        const MessageItem m = client.toMessageItemForTesting(QJsonObject{{"msgId", "s-1"}, {"uidFrom", "u-a"}, {"idTo", "u-me"},
            {"msgType", "chat.sticker"}, {"ts", "1700000000000"}, {"content", QJsonObject{{"id", 12}, {"catId", 5}}}}, false);
        QCOMPARE(m.extra().value("sticker").toMap().value("frames").toInt(), 16);
        QCOMPARE(m.mediaUrl(), QString("https://example.com/t.png"));
        {
            QTemporaryDir dir2;
            QVERIFY(dir2.isValid());
            QSettings().remove("stickers/recent/u-sticker-catalog");
            StickerStore::Hooks hooks2;
            hooks2.session = []() -> ZaloSession* { return nullptr; };
            hooks2.account = []() { return QString("u-sticker-catalog"); };
            StickerStore catStore(hooks2);
            catStore.setCacheFile(dir2.filePath("info2.json"));
            catStore.applyPersonalForTesting(QJsonObject{{"sticker_cates", QJsonArray{5}}, {"version", 3}});
            catStore.applyCatalogForTesting(QJsonArray{
                QJsonObject{{"id", 5}, {"name", "Personal"}, {"iconUrl", "https://example.com/5.png"}},
                QJsonObject{{"id", 42}, {"name", "Official Catalog"}, {"thumbImg", "http://example.com/42.png"}}});
            const QVariantList cats = catStore.categories();
            QCOMPARE(cats.size(), 2);
            QCOMPARE(cats.at(1).toMap().value("id").toInt(), 42);
            QCOMPARE(cats.at(1).toMap().value("iconUrl").toString(), QString("https://example.com/42.png"));
            catStore.selectCategory(42);
            QCOMPARE(catStore.currentCategoryName(), QString("Official Catalog"));
        }
    }

    void testStickerPersonalBackfillToggleAndHello() {
        bool updateOk = true;
        TestSupport::LoopbackApi api([&updateOk](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/message/sticker/category/detail"))) {
                return TestSupport::jsonEnvelope(0, QJsonObject{
                    {"id", 9}, {"name", "Backfilled Pack"}, {"thumbImg", "http://example.com/9.png"}});
            }
            if (r.target.contains(QStringLiteral("/api/message/sticker/personalized/update"))) {
                return updateOk ? TestSupport::jsonEnvelope(0, QJsonObject{{"version", 4}})
                                : TestSupport::jsonEnvelope(1);
            }
            if (r.target.contains(QStringLiteral("/api/message/sticker/suggestion"))) {
                return TestSupport::jsonEnvelope(0, QJsonObject{
                    {"sugg_sticker", QJsonArray{QJsonObject{
                        {"id", 77}, {"cateId", 5}, {"stickerUrl", "https://example.com/77.png"}}}}});
            }
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        ZaloSession* session = client.apiClient()->session();
        session->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings().remove("stickers/recent/u-sticker-backfill");
        StickerStore::Hooks hooks;
        hooks.session = [session]() -> ZaloSession* { return session; };
        hooks.account = []() { return QStringLiteral("u-sticker-backfill"); };
        StickerStore store(hooks);
        store.setCacheFile(dir.filePath(QStringLiteral("info.json")));

        store.applyCatalogForTesting(QJsonArray{
            QJsonObject{{"id", 5}, {"name", "Catalog Pack"}, {"iconUrl", "https://example.com/5.png"}}});
        store.applyPersonalForTesting(QJsonObject{{"sticker_cates", QJsonArray{5, 9}}, {"version", 3}});

        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/message/sticker/category/detail")), 1, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(store.categories().at(1).toMap().value("name").toString(),
                                  QStringLiteral("Backfilled Pack"), 3000);
        QCOMPARE(store.categories().at(1).toMap().value("iconUrl").toString(),
                 QStringLiteral("https://example.com/9.png"));

        QVERIFY(store.isPersonalCategory(9));
        QVERIFY(!store.isPersonalCategory(42));
        store.togglePersonalCategory(42);
        QVERIFY(store.isPersonalCategory(42));
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/message/sticker/personalized/update")), 1, 3000);
        QVERIFY(store.isPersonalCategory(42));

        updateOk = false;
        store.togglePersonalCategory(9);
        QVERIFY(!store.isPersonalCategory(9));
        QTRY_VERIFY_WITH_TIMEOUT(store.isPersonalCategory(9), 3000);

        store.loadHelloStickers();
        QTRY_COMPARE_WITH_TIMEOUT(store.helloStickers().size(), 1, 3000);
        QCOMPARE(store.helloStickers().first().toMap().value("id").toString(), QStringLiteral("77"));

        QSignalSpy catsSpy(&store, &StickerStore::categoriesChanged);
        store.applyCategoryForTesting(9, QJsonArray{QJsonObject{
            {"id", 901}, {"cateId", 9}, {"type", 1}, {"stickerUrl", "http://example.com/901.png"}}});
        QCOMPARE(catsSpy.count(), 0);

        store.reset();
        store.loadHelloStickers();
        store.reset();
        QSignalSpy helloSpy(&store, &StickerStore::helloStickersChanged);
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/message/sticker/suggestion")), 2, 3000);
        QTest::qWait(100);
        QCOMPARE(helloSpy.count(), 0);
        QVERIFY(store.helloStickers().isEmpty());
        store.loadHelloStickers();
        QTRY_COMPARE_WITH_TIMEOUT(store.helloStickers().size(), 1, 3000);
        QCOMPARE(helloSpy.count(), 1);
        QSettings().remove("stickers/recent/u-sticker-backfill");
    }

    void testStickerPackOpensFromMessage() {
        const QString key = QString::fromLatin1(QByteArray(32, 'A').toBase64());
        const auto packOf = [key](const TestSupport::LoopbackApi::Request& r) {
            const QString cipher = QUrl::fromPercentEncoding(
                QUrlQuery(QUrl(r.target).query(QUrl::FullyEncoded)).queryItemValue(QStringLiteral("params"), QUrl::FullyEncoded).toUtf8());
            return QJsonDocument::fromJson(ZaloCrypto::decodeAES(key, cipher)).object().value(QLatin1String("cid")).toVariant().toInt();
        };
        QJsonArray saved{5};
        bool listGiven = false;
        bool updateOk = true;
        bool brokenPack = true;
        bool packBack = false;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/personalized/list")))
                return TestSupport::jsonEnvelope(0, listGiven ? QJsonObject{{"version", 3}, {"sticker_cates", saved}} : QJsonObject{});
            if (r.target.contains(QStringLiteral("/personalized/update"))) {
                if (!updateOk) return TestSupport::jsonEnvelope(1);
                saved = QJsonArray{5, 42};
                return TestSupport::jsonEnvelope(0, QJsonObject{{"version", 4}, {"sticker_cates", saved}});
            }
            if (r.target.contains(QStringLiteral("/category/detail"))) {
                const int pack = packOf(r);
                if (pack == 44 || pack == 46) return TestSupport::jsonEnvelope(0, QJsonObject{});
                if (pack == 45 && brokenPack) return TestSupport::jsonEnvelope(1);
                return TestSupport::jsonEnvelope(0, QJsonObject{{"id", pack}, {"name", QStringLiteral("Fixture Pack %1").arg(pack)},
                                                                {"is_hidden", pack == 43 ? 6 : pack == 47 ? 1 : 0}});
            }
            if (r.target.contains(QStringLiteral("/category/sticker_detail"))) {
                const int pack = packOf(r);
                if (pack == 44 && !packBack) return TestSupport::jsonEnvelope(0, QJsonArray{});
                return TestSupport::jsonEnvelope(0, QJsonArray{QJsonObject{{"id", pack * 10}, {"cateId", pack}, {"type", 7},
                                                                           {"stickerUrl", "https://example.com/pack.png"}}});
            }
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.selectConversation(QStringLiteral("u-pack"), QStringLiteral("Fixture Pack Sender"), QString());
        StickerStore* store = client.stickers();
        store->remember(QVariantMap{{"id", "420"}, {"cateId", 42}, {"type", 7}, {"url", "https://example.com/pack.png"}});
        MessageItem received = client.toMessageItemForTesting(QJsonObject{{"msgId", "99901"}, {"uidFrom", "u-pack"}, {"idTo", "u-me"},
            {"msgType", "chat.sticker"}, {"ts", "1700000000000"}, {"content", QJsonObject{{"id", 420}, {"catId", 42}}}}, false);
        MessageItem plain = received;
        plain.id = QStringLiteral("99902");
        plain.setExtra({});
        client.messageModel()->mergeMessages(QStringLiteral("u-pack"), {received, plain});

        const auto choosePack = [](const QString& msgId) {
            Zalos::Core::Views::MessageMenuModel menu;
            menu.setMessage(QVariantMap{{"id", msgId}, {"messageType", "sticker"}});
            const int entryRole = menu.roleNames().key("entry");
            for (int row = 0; row < menu.rowCount(); ++row) {
                if (menu.index(row).data(entryRole).value<Zalos::Core::Platform::MenuEntry>().name != QLatin1String("menuStickerPackRow")) continue;
                menu.trigger(row);
                return true;
            }
            return false;
        };
        Zalos::Core::Views::EmojiPickerState picker;
        QVERIFY(!choosePack(QStringLiteral("99902")));
        QVERIFY(!picker.isOpen());
        QVERIFY(choosePack(QStringLiteral("99901")));
        QVERIFY(picker.isOpen());
        QCOMPARE(picker.tab(), 1);
        QCOMPARE(store->currentCategory(), 42);
        QTRY_COMPARE_WITH_TIMEOUT(store->stickers().size(), 1, 3000);
        QCOMPARE(store->currentCategoryName(), QStringLiteral("Fixture Pack 42"));
        QCOMPARE(api.count(QStringLiteral("/category/sticker_detail")), 1);
        QVERIFY(store->packProblem().isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/personalized/list")), 1, 3000);
        QTest::qWait(100);
        QVERIFY(!store->packToggleShown());
        listGiven = true;
        store->openPack(42);
        QTRY_VERIFY_WITH_TIMEOUT(store->packToggleShown(), 3000);
        QVERIFY(!store->packSaved());

        store->togglePersonalCategory(42);
        QVERIFY(store->packSaved());
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/personalized/update")), 1, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 3000);
        QSignalSpy notices(&client, &ZaloClient::notice);
        updateOk = false;
        QTest::qWait(100);
        store->togglePersonalCategory(42);
        QVERIFY(!store->packSaved());
        QTRY_VERIFY_WITH_TIMEOUT(store->packSaved(), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(!notices.isEmpty(), 3000);

        store->openPack(43);
        QTRY_COMPARE_WITH_TIMEOUT(store->packProblem(), QStringLiteral("Không thể xem bộ sticker này."), 3000);
        QVERIFY(store->stickers().isEmpty());
        QVERIFY(!store->packToggleShown());
        store->openPack(44);
        QTRY_COMPARE_WITH_TIMEOUT(store->packProblem(), QStringLiteral("Bộ sticker này không tồn tại."), 3000);
        QVERIFY(store->stickers().isEmpty());
        QVERIFY(!store->packToggleShown());
        packBack = true;
        store->openPack(44);
        QTRY_COMPARE_WITH_TIMEOUT(store->stickers().size(), 1, 3000);
        QVERIFY(store->packProblem().isEmpty());
        for (const int retired : {46, 47}) {
            store->openPack(retired);
            QTRY_COMPARE_WITH_TIMEOUT(store->stickers().size(), 1, 3000);
            QCOMPARE(store->stickers().first().toMap().value(QStringLiteral("cateId")).toInt(), retired);
            QVERIFY2(store->packProblem().isEmpty(), qPrintable(store->packProblem()));
            QVERIFY(!store->packToggleShown());
        }
        store->openPack(45);
        QTRY_VERIFY_WITH_TIMEOUT(store->packProblem().startsWith(QStringLiteral("Không tải được bộ sticker: ")), 3000);
        brokenPack = false;
        store->openPack(45);
        QTRY_COMPARE_WITH_TIMEOUT(store->stickers().size(), 1, 3000);
        QVERIFY(store->packProblem().isEmpty());

        saved = QJsonArray{5, 43};
        store->openPack(43);
        QTRY_VERIFY_WITH_TIMEOUT(store->packSaved(), 3000);
        QTRY_COMPARE_WITH_TIMEOUT(store->stickers().size(), 1, 3000);
        store->reset();
        QVERIFY(!store->packToggleShown() && store->packProblem().isEmpty());
        store->togglePersonalCategory(42);
        QVERIFY(!store->isPersonalCategory(42));
    }

    void testAiStickerListSendAndResend() {
        using namespace Zalos::Core::Network;
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        QCOMPARE(AiStickers::expiryOf(now + 5000, now), now + 5000);
        QCOMPARE(AiStickers::expiryOf(1'900'000'000, now), 1'900'000'000'000);
        QCOMPARE(AiStickers::expiryOf(60000, now), now + 60000);
        QCOMPARE(AiStickers::expiryOf(QJsonValue(), now), now);

        const QString key = QString::fromLatin1(QByteArray(32, 'A').toBase64());
        qint64 expires = now + 3600000;
        bool sendOk = false;
        QJsonObject sent;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/sticker/ai/list"))) {
                return TestSupport::jsonEnvelope(0, QJsonObject{{"expired_time", expires}, {"version", 2}, {"stickers", QJsonArray{
                    QJsonObject{{"id", 8001}, {"url", "https://example.com/ai-1.webp"}, {"width", 512}, {"height", 480}, {"cateid_root", 1}},
                    QJsonObject{{"id", 8002}, {"url", ""}, {"width", 512}, {"height", 480}, {"cateid_root", 1}}}}});
            }
            if (r.target.contains(QStringLiteral("/photo_url"))) {
                const QString cipher = QUrl::fromPercentEncoding(
                    QUrlQuery(QString::fromUtf8(r.body)).queryItemValue(QStringLiteral("params"), QUrl::FullyEncoded).toUtf8());
                sent = QJsonDocument::fromJson(ZaloCrypto::decodeAES(key, cipher)).object();
                return sendOk ? TestSupport::jsonEnvelope(0, QJsonObject{{"msgId", "77001"}}) : TestSupport::jsonEnvelope(1);
            }
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        ZaloSession* session = client.apiClient()->session();
        session->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.selectConversation(QStringLiteral("u-ai"), QStringLiteral("Fixture AI"), QString());
        StickerStore* store = client.stickers();
        const auto aiShown = [store]() {
            for (const QVariant& c : store->categories()) {
                if (c.toMap().value("id").toInt() == StickerStore::kAiId) return true;
            }
            return false;
        };
        QVERIFY(!aiShown());
        store->load();
        QTRY_VERIFY_WITH_TIMEOUT(aiShown(), 3000);
        store->selectCategory(StickerStore::kAiId);
        QCOMPARE(store->stickers().size(), 1);
        QVERIFY(!store->packToggleShown());
        store->load();
        QCOMPARE(store->currentCategory(), int(StickerStore::kAiId));
        QCOMPARE(api.count(QStringLiteral("/sticker/ai/list")), 1);

        const QVariantMap sticker = store->stickers().first().toMap();
        store->send(sticker);
        const auto last = [&client]() { return client.messageModel()->threadOf(QStringLiteral("u-ai")).last(); };
        QCOMPARE(last().type(), Zalos::Core::Models::MessageType::Sticker);
        QCOMPARE(last().mediaUrl(), QStringLiteral("https://example.com/ai-1.webp"));
        QTRY_COMPARE_WITH_TIMEOUT(last().status(), QStringLiteral("failed"), 5000);
        QCOMPARE(api.count(QStringLiteral("/api/message/photo_url")), 1);
        QCOMPARE(sent.value("toId").toString(), QStringLiteral("u-ai"));
        QCOMPARE(sent.value("contentId").toInteger(), 8001);
        QCOMPARE(sent.value("oriUrl").toString(), QStringLiteral("https://example.com/ai-1.webp"));
        QCOMPARE(sent.value("jcp").toString(), QStringLiteral("{\"pStickerType\":1}"));
        const QJsonObject properties = QJsonDocument::fromJson(sent.value("properties").toString().toUtf8()).object();
        QCOMPARE(properties.value("type").toInt(), 3);
        QCOMPARE(QJsonDocument::fromJson(properties.value("ext").toString().toUtf8()).object().value("sSrcType").toInt(), -1);
        const QJsonObject webp = QJsonDocument::fromJson(sent.value("webp").toString().toUtf8()).object();
        QCOMPARE(webp.value("height").toInt(), 480);

        sendOk = true;
        const qsizetype rows = client.messageModel()->threadOf(QStringLiteral("u-ai")).size();
        client.resendFailedText(last().id, QString());
        QCOMPARE(client.messageModel()->threadOf(QStringLiteral("u-ai")).size(), rows);
        QTRY_COMPARE_WITH_TIMEOUT(last().id, QStringLiteral("77001"), 5000);
        const QVariantMap known = client.messageModel()->getMessageById(QStringLiteral("77001"));
        QVERIFY(known.value("canForward").toBool());
        QCOMPARE(known.value("aiSticker").toMap().value("aiId").toLongLong(), 8001);
        QCOMPARE(known.value("stickerCateId").toInt(), 0);

        session->sendAiSticker(QStringLiteral("9001"), true, sticker, [](bool, const QJsonValue&, const QString&, int) {});
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/group/photo_url")), 1, 3000);
        QCOMPARE(sent.value("grid").toString(), QStringLiteral("9001"));
        QCOMPARE(sent.value("visibility").toInt(-1), 0);

        const auto photo = [&client](const QJsonObject& params, const QString& href) {
            return client.toMessageItemForTesting(QJsonObject{{"msgId", "88001"}, {"uidFrom", "u-ai"}, {"idTo", "u-me"}, {"msgType", "chat.photo"},
                {"ts", "1700000000000"}, {"content", QJsonObject{{"href", href}, {"thumb", href},
                    {"params", QString::fromUtf8(QJsonDocument(params).toJson(QJsonDocument::Compact))}}}}, false);
        };
        const QString href = QStringLiteral("https://example.com/ai-2.webp");
        const MessageItem ai = photo(QJsonObject{{"pStickerType", 1}, {"contentId", 8001}, {"width", 512}, {"height", 512},
                                                 {"webp", QJsonObject{{"width", 512}, {"height", 512}, {"url", href}}}}, href);
        QCOMPARE(ai.type(), Zalos::Core::Models::MessageType::Sticker);
        QCOMPARE(ai.mediaUrl(), href);
        QCOMPARE(ai.extra().value("sticker").toMap().value("aiId").toLongLong(), 8001);
        QCOMPARE(photo(QJsonObject{{"width", 512}, {"height", 512}}, href).type(), Zalos::Core::Models::MessageType::Image);
        QCOMPARE(photo(QJsonObject{{"pStickerType", 1}}, href).type(), Zalos::Core::Models::MessageType::Image);

        store->reset();
        QVERIFY(!aiShown());
        expires = 0;
        store->load();
        QTRY_VERIFY_WITH_TIMEOUT(aiShown(), 3000);
        QTest::qWait(5);
        api.setResponder([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(1); });
        store->load();
        QVERIFY(!aiShown());
    }

    void testVoiceCallHostFallsBackOnlyWithoutMapEntry() {
        ZaloClient client;
        ZaloSession& session = *client.apiClient()->session();
        session.setLoginInfoForTesting(QJsonObject{{"zpw_service_map_v3", QJsonObject{
            {"chat", QJsonArray{"https://chat.example"}}}}});
        QCOMPARE(session.serviceUrls("voice_call"), QStringList{"https://voicecall-wpa.zaloapp.com"});
        session.setLoginInfoForTesting(QJsonObject{{"zpw_service_map_v3", QJsonObject{
            {"voice_call", QJsonArray{"https://call-one.example", "https://call-two.example"}}}}});
        QCOMPARE(session.serviceUrls("voice_call"), (QStringList{"https://call-one.example", "https://call-two.example"}));
    }

    void testCallStartIsNotSentAgainAfterLostReply() {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        int starts = 0;
        int rings = 0;
        int invites = 0;
        connect(&server, &QTcpServer::newConnection, this, [&server, &starts, &rings, &invites]() {
            while (QTcpSocket* socket = server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, socket, [socket, &starts, &rings, &invites]() {
                    const QByteArray request = socket->readAll();
                    if (request.contains("/api/voicecall/requestcall?")) ++starts;
                    if (request.contains("/api/voicecall/ringring?")) ++rings;
                    if (request.contains("/api/voicecall/group/adduser?")) ++invites;
                    socket->abort();
                });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
        ZaloClient client;
        ZaloSession* session = client.apiClient()->session();
        session->setLoginInfoForTesting(QJsonObject{
            {"uid", "u-me"},
            {"zpw_enk", QString::fromLatin1(QByteArray(32, 'A').toBase64())},
            {"zpw_service_map_v3", QJsonObject{{"voice_call", QJsonArray{
                QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort())}}}}});
        int failed = 0;
        const auto done = [&failed](bool ok, const QJsonValue&, const QString&, int) {
            if (!ok) ++failed;
        };
        session->apiGet(QStringLiteral("voice_call"), QStringLiteral("/api/voicecall/requestcall"), QJsonObject{{"callId", 1}}, done);
        QTRY_COMPARE(failed, 1);
        session->apiGet(QStringLiteral("voice_call"), QStringLiteral("/api/voicecall/ringring"), QJsonObject{{"callId", 1}}, done);
        QTRY_COMPARE(failed, 2);
        session->apiGet(QStringLiteral("voice_call"), QStringLiteral("/api/voicecall/group/adduser"), QJsonObject{{"callId", 1}}, done);
        QTRY_COMPARE(failed, 3);
        QVERIFY(invites > 0 && rings > invites);
        QVERIFY(starts > 0);
        QVERIFY2(rings > starts, qPrintable(QStringLiteral("%1 %2").arg(rings).arg(starts)));
    }

    void testOwnStatusStaysSilentUntilSharingIsKnownToBeOn() {
        OwnStatusFixture f;
        f.presence()->updateOwnStatus();
        f.presence()->keepOwnStatusForTesting();
        f.client().setWindowViewing(false);
        f.client().setWindowViewing(true);
        f.client().setWindowVisible(false);
        f.client().setWindowVisible(true);
        f.loadSetting(0);
        f.presence()->finishOwnStatus(200);
        QTest::qWait(200);
        QCOMPARE(f.sent(), QStringList());
        QCOMPARE(f.presence()->ownStatusIntervalForTesting(), 0);

        f.loadSetting(1);
        QTRY_COMPARE(f.sent(), QStringList{"ping 2"});
        QCOMPARE(f.presence()->ownStatusIntervalForTesting(), 60000);
        f.presence()->keepOwnStatusForTesting();
        QTRY_COMPARE(f.sent(), (QStringList{"ping 2", "ping 1"}));

        f.client().serverSettings()->setServerSetting(QStringLiteral("show_online_status"), 0);
        QTRY_COMPARE(f.sent(), (QStringList{"ping 2", "ping 1", "deactive 0"}));
        QCOMPARE(f.presence()->ownStatusIntervalForTesting(), 0);
    }

    void testOwnStatusFollowsTheWindow() {
        OwnStatusFixture f;
        f.client().apiClient()->session()->setServerSettingsForTesting(QJsonObject{{"features", QJsonObject{
            {"online_configs", QJsonObject{{"update_action_interval", 90000}}}}}});
        f.loadSetting(1);
        QTRY_COMPARE(f.sent(), QStringList{"ping 2"});
        QCOMPARE(f.presence()->ownStatusIntervalForTesting(), 90000);

        f.client().setWindowViewing(false);
        QCOMPARE(f.presence()->ownStatusIntervalForTesting(), 0);
        f.client().setWindowViewing(true);
        QCOMPARE(f.presence()->ownStatusIntervalForTesting(), 90000);
        QTest::qWait(200);
        QCOMPARE(f.sent(), QStringList{"ping 2"});

        f.client().setWindowViewing(false);
        f.client().setWindowVisible(false);
        QTRY_COMPARE(f.sent(), (QStringList{"ping 2", "deactive 0"}));
        QCOMPARE(f.presence()->ownStatusIntervalForTesting(), 0);
        f.presence()->keepOwnStatusForTesting();
        f.presence()->updateOwnStatus();
        QTest::qWait(200);
        QCOMPARE(f.sent().size(), 2);

        f.client().setWindowVisible(true);
        f.client().setWindowViewing(true);
        QTRY_COMPARE(f.sent(), (QStringList{"ping 2", "deactive 0", "ping 2"}));
    }

    void testOwnStatusEndsOnLockLogoutAndQuit() {
        {
            OwnStatusFixture f;
            AppLock* lock = f.client().appLock();
            QVERIFY(lock->setPasscode(QString(), QStringLiteral("4321")));
            const auto cleanup = qScopeGuard([lock]() { lock->removePasscode(QStringLiteral("4321")); });
            f.loadSetting(1);
            QTRY_COMPARE(f.sent(), QStringList{"ping 2"});
            lock->lock();
            QTRY_COMPARE(f.sent(), (QStringList{"ping 2", "deactive 0"}));
            QCOMPARE(f.presence()->ownStatusIntervalForTesting(), 0);
            QVERIFY(lock->unlock(QStringLiteral("4321")));
            QTRY_COMPARE(f.sent(), (QStringList{"ping 2", "deactive 0", "ping 2"}));
        }
        {
            OwnStatusFixture f;
            f.loadSetting(1);
            QTRY_COMPARE(f.sent(), QStringList{"ping 2"});
            f.client().logout();
            QTRY_COMPARE(f.sent(), (QStringList{"ping 2", "deactive 0"}));
            QCOMPARE(f.presence()->ownStatusIntervalForTesting(), 0);
        }
        {
            OwnStatusFixture f;
            f.loadSetting(1);
            QTRY_COMPARE(f.sent(), QStringList{"ping 2"});
            f.client().setWindowVisible(false);
            QElapsedTimer waited;
            waited.start();
            f.presence()->finishOwnStatus(5000);
            QCOMPARE(f.sent(), (QStringList{"ping 2", "deactive 0"}));
            QVERIFY(waited.elapsed() < 5000);
            f.presence()->finishOwnStatus(5000);
            QCOMPARE(f.sent().size(), 2);
        }
    }

    void testBoardServiceHost() {
        ZaloClient client;
        ZaloSession& session = *client.apiClient()->session();
        session.setLoginInfoForTesting(QJsonObject{{"zpw_service_map_v3", QJsonObject{
            {"group_board", QJsonArray{"https://groupboard.example"}}}}});
        QCOMPARE(session.serviceUrls("boards"), QStringList{"https://board-wpa.api.zalo.me"});
        session.setLoginInfoForTesting(QJsonObject{{"zpw_service_map_v3", QJsonObject{
            {"board", QJsonArray{"https://board.example"}}}}});
        QCOMPARE(session.serviceUrls("boards"), QStringList{"https://board.example"});
        session.setLoginInfoForTesting(QJsonObject{{"zpw_service_map_v3", QJsonObject{
            {"boards", QJsonArray{"https://boards.example"}}, {"board", QJsonArray{"https://board.example"}}}}});
        QCOMPARE(session.serviceUrls("boards"), QStringList{"https://boards.example"});

        session.setLoginInfoForTesting(QJsonObject{{"zpw_service_map_v3", QJsonObject{
            {"group", QJsonArray{"https://group-fallback.example"}}}}});
        QCOMPARE(session.serviceUrls("group_poll"), QStringList{"https://group-fallback.example"});
        session.setLoginInfoForTesting(QJsonObject{{"zpw_service_map_v3", QJsonObject{
            {"group", QJsonArray{"https://group-fallback.example"}},
            {"group_poll", QJsonArray{"https://grouppoll.example"}}}}});
        QCOMPARE(session.serviceUrls("group_poll"), QStringList{"https://grouppoll.example"});

        Zalos::Core::Call::CallBridge bridge(nullptr);
        QVERIFY(bridge.devices()->micAutoGain());
        bridge.injectUiLineForTesting(QByteArray(R"({"type":"state","phase":"connected","micVolume":65,"micAutoGain":false})"));
        QCOMPARE(bridge.devices()->micVolume(), 65);
        QVERIFY(!bridge.devices()->micAutoGain());
        bridge.devices()->setMicAutoGain(true);
        QVERIFY(bridge.devices()->micAutoGain());
        bridge.devices()->setMicVolume(45);
        QCOMPARE(bridge.devices()->micVolume(), 45);
        QVERIFY(!bridge.devices()->micAutoGain());
    }

    void testPinMediaCandidatesPreferLiveMessageUrls() {
        const QVariantMap photo{{"msgType", 32}, {"thumb", "https://pin.invalid/stale-thumb.jpg"},
                                {"href", "https://pin.invalid/stale-href.jpg"}};
        const QJsonObject raw{{"content", QJsonObject{{"thumb", "https://msg.invalid/thumb.jpg"},
                                                     {"href", "https://msg.invalid/full.jpg"},
                                                     {"params", QString::fromUtf8(QJsonDocument(QJsonObject{{"hd", "https://msg.invalid/hd.jpg"}}).toJson(QJsonDocument::Compact))}}}};
        QCOMPARE(PinBoard::mediaCandidates(photo, raw, false),
                 QStringList({"https://msg.invalid/thumb.jpg", "https://pin.invalid/stale-thumb.jpg",
                              "https://msg.invalid/full.jpg", "https://msg.invalid/hd.jpg", "https://pin.invalid/stale-href.jpg"}));
        QCOMPARE(PinBoard::mediaCandidates(photo, raw, true).first(), QString("https://msg.invalid/full.jpg"));
        QCOMPARE(PinBoard::mediaCandidates(photo, {}, false),
                 QStringList({"https://pin.invalid/stale-thumb.jpg", "https://pin.invalid/stale-href.jpg"}));
        const QVariantMap file{{"msgType", 46}, {"thumb", ""}, {"href", "https://pin.invalid/archive.zip"}};
        QVERIFY(PinBoard::mediaCandidates(file, QJsonObject{{"content", QJsonObject{{"href", "https://msg.invalid/archive.zip"}}}}, true).isEmpty());
        QVERIFY(PinBoard::mediaCandidates(QVariantMap{{"msgType", 1}, {"thumb", "not a url"}}, {}, false).isEmpty());
    }

    void testPinBoard() {
        const QString topicJson = QString::fromUtf8(QJsonDocument(QJsonObject{{"id", 501}, {"type", 2},
            {"params", QString::fromUtf8(QJsonDocument(QJsonObject{{"global_msg_id", "9001"}, {"client_msg_id", "1700"},
                {"senderUid", "u-a"}, {"senderName", "Fixture A"}, {"title", "Fixture pinned text"}, {"msg_type", 1}}).toJson(QJsonDocument::Compact))}}).toJson(QJsonDocument::Compact));
        qint64 version = 0;
        int limit = 0;
        QVariantList friendPins = PinBoard::parseList(QJsonObject{{"data", QJsonArray{topicJson}}, {"version", 7}}, false, &version, &limit);
        QCOMPARE(friendPins.size(), 1);
        QCOMPARE(version, 7);
        const QVariantMap t = friendPins.first().toMap();
        QCOMPARE(t.value("id").toString(), QString("501"));
        QCOMPARE(t.value("msgId").toString(), QString("9001"));
        QCOMPARE(t.value("title").toString(), QString("Fixture pinned text"));
        QCOMPARE(t.value("senderName").toString(), QString("Fixture A"));
        const QVariantList groupPins = PinBoard::parseList(QJsonObject{{"items", QJsonArray{QJsonDocument::fromJson(topicJson.toUtf8()).object()}},
                                                                      {"boardVersion", 12}, {"pinLimit", 3}}, true, &version, &limit);
        QCOMPARE(groupPins.size(), 1);
        QCOMPARE(version, 12);
        QCOMPARE(limit, 3);

        const QJsonObject photo{{"msgId", "9002"}, {"cliMsgId", "1701"}, {"uidFrom", "0"}, {"msgType", "chat.photo"},
                                {"content", QJsonObject{{"thumb", "https://example.com/t.jpg"}, {"title", "cap"}}}};
        const QJsonObject topic = PinBoard::topicForMessage(photo, "u-me", "Me");
        QCOMPARE(topic.value("type").toInt(), int(PinBoard::kMessageTopic));
        const QJsonObject params = topic.value("params").toObject();
        QCOMPARE(params.value("senderUid").toString(), QString("u-me"));
        QCOMPARE(params.value("global_msg_id").toString(), QString("9002"));
        QCOMPARE(params.value("msg_type").toInt(), 32);
        QCOMPARE(params.value("thumb").toString(), QString("https://example.com/t.jpg"));
        QCOMPARE(PinBoard::topicForMessage(QJsonObject{{"msgId", "1"}, {"uidFrom", "u-b"}, {"msgType", "webchat"}, {"content", "hello"}},
                                           "u-me", "B").value("params").toObject().value("title").toString(), QString("hello"));

        ZaloClient client;
        QSignalSpy noticeSpy(&client, &ZaloClient::notice);
        client.selectConversation("u-a", "Fixture A", "");
        client.pins()->applyListForTesting("u-a", QJsonObject{{"data", QJsonArray{topicJson}}, {"version", 7}}, false);
        QCOMPARE(client.pins()->pins().size(), 1);
        QVERIFY(client.pins()->isPinned("9001"));
        QCOMPARE(client.pins()->pins().value(0).toMap().value("title").toString(), QString("Fixture pinned text"));
        QCOMPARE(client.pins()->versionForTesting("u-a"), 7);
        const QString longText = QString("Fixture line\n").repeated(200);
        client.pins()->applyListForTesting("u-a", QJsonObject{{"version", 8}, {"data", QJsonArray{
            QJsonObject{{"id", 502}, {"type", 2}, {"params", QJsonObject{{"global_msg_id", "9100"}, {"title", longText},
                {"senderName", "Fixture A"}, {"msg_type", 1}}}},
            QJsonObject{{"id", 503}, {"type", 2}, {"params", QJsonObject{{"global_msg_id", "9101"}, {"title", "cap"},
                {"thumb", "https://example.com/t2.jpg"}, {"msg_type", 32}}}}}}}, false);
        const QVariantMap detail = client.pins()->detail("502");
        QCOMPARE(detail.value("text").toString(), longText);
        QCOMPARE(detail.value("local").toBool(), false);
        QCOMPARE(client.pins()->detail("503").value("image").toString(), QString("https://example.com/t2.jpg"));
        QVERIFY(client.pins()->detail("nope").isEmpty());
        QSignalSpy brokenSpy(&client, &ZaloClient::brokenMediaChanged);
        const int rev = client.brokenMediaRevision();
        QVERIFY(!client.isMediaBroken("https://example.com/t2.jpg"));
        client.markMediaBroken("https://example.com/t2.jpg");
        client.markMediaBroken("https://example.com/t2.jpg");
        QVERIFY(client.isMediaBroken("https://example.com/t2.jpg"));
        QCOMPARE(brokenSpy.count(), 1);
        QVERIFY(client.brokenMediaRevision() > rev);
        QVERIFY(!client.isMediaBroken(""));
        client.retryMedia("https://example.com/t2.jpg");
        QVERIFY(!client.isMediaBroken("https://example.com/t2.jpg"));
        QCOMPARE(brokenSpy.count(), 2);
        client.pins()->applyListForTesting("u-a", QJsonObject{{"data", QJsonArray{topicJson}}, {"version", 7}}, false);
        client.pins()->pinMessage("9001");
        QVERIFY(noticeSpy.count() >= 1);
        QVERIFY(client.pins()->handleControl("unpin_topic", QJsonObject{{"conversationId", "u-a"}}));
        QVERIFY(!client.pins()->handleControl("join", QJsonObject{}));
        client.selectConversation("u-b", "Fixture B", "");
        QVERIFY(client.pins()->pins().isEmpty());
    }

    void testUnpinRetriesOnceAfterStaleBoardVersion() {
        QStringList log;
        int unpinCalls = 0;
        TestSupport::LoopbackApi api([&log, &unpinCalls](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/friendboard/list"))) {
                log.append(QStringLiteral("list"));
                return TestSupport::jsonEnvelope(0, pinFixtureBoard(QJsonArray{pinFixtureTopic()}, 8));
            }
            if (r.target.contains(QStringLiteral("/api/friendboard/multi_unpin"))) {
                log.append(QStringLiteral("unpin"));
                ++unpinCalls;
                return unpinCalls == 1 ? TestSupport::jsonEnvelope(183) : TestSupport::jsonEnvelope(0, QJsonObject{});
            }
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        QStringList notices;
        PinBoard board(pinFixtureHooks(client.apiClient()->session(), &notices));
        board.setCurrent(QStringLiteral("u-a"));
        QTRY_VERIFY_WITH_TIMEOUT(board.loaded(), 5000);
        log.clear();

        board.unpin(QStringLiteral("501"));
        QTRY_COMPARE_WITH_TIMEOUT(unpinCalls, 2, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(int(notices.size()), 1, 5000);
        QCOMPARE(notices.first(), QStringLiteral("Đã bỏ ghim"));
        QCOMPARE(log.mid(0, 3), QStringList({QStringLiteral("unpin"), QStringLiteral("list"), QStringLiteral("unpin")}));
    }

    void testUnpinGivesUpAfterOneRetry() {
        int unpinCalls = 0;
        TestSupport::LoopbackApi api([&unpinCalls](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/friendboard/list"))) {
                return TestSupport::jsonEnvelope(0, pinFixtureBoard(QJsonArray{pinFixtureTopic()}, 8));
            }
            if (r.target.contains(QStringLiteral("/api/friendboard/multi_unpin"))) {
                ++unpinCalls;
                return TestSupport::jsonEnvelope(183);
            }
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        QStringList notices;
        PinBoard board(pinFixtureHooks(client.apiClient()->session(), &notices));
        board.setCurrent(QStringLiteral("u-a"));
        QTRY_VERIFY_WITH_TIMEOUT(board.loaded(), 5000);

        board.unpin(QStringLiteral("501"));
        QTRY_COMPARE_WITH_TIMEOUT(int(notices.size()), 1, 5000);
        QTest::qWait(300);
        QCOMPARE(unpinCalls, 2);
        QVERIFY(notices.first().startsWith(QStringLiteral("Không bỏ ghim được")));
    }

    void testUnpinOfTopicMissingOnServerClearsLocally() {
        int lists = 0;
        int unpinCalls = 0;
        TestSupport::LoopbackApi api([&lists, &unpinCalls](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/friendboard/list"))) {
                ++lists;
                const QJsonArray topics = lists == 1 ? QJsonArray{pinFixtureTopic()} : QJsonArray{};
                return TestSupport::jsonEnvelope(0, pinFixtureBoard(topics, 8 + lists));
            }
            if (r.target.contains(QStringLiteral("/api/friendboard/multi_unpin"))) {
                ++unpinCalls;
                return TestSupport::jsonEnvelope(183);
            }
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        QStringList notices;
        PinBoard board(pinFixtureHooks(client.apiClient()->session(), &notices));
        board.setCurrent(QStringLiteral("u-a"));
        QTRY_VERIFY_WITH_TIMEOUT(board.loaded(), 5000);
        QVERIFY(board.isPinned(QStringLiteral("9001")));

        board.unpin(QStringLiteral("501"));
        QTRY_COMPARE_WITH_TIMEOUT(int(notices.size()), 1, 5000);
        QCOMPARE(notices.first(), QStringLiteral("Đã bỏ ghim"));
        QTest::qWait(300);
        QCOMPARE(unpinCalls, 1);
        QVERIFY(board.pins().isEmpty());
        QVERIFY(!board.isPinned(QStringLiteral("9001")));
    }

    void testPinRetriesOnceAfterStaleBoardVersion() {
        QStringList log;
        int createCalls = 0;
        TestSupport::LoopbackApi api([&log, &createCalls](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/friendboard/list"))) {
                log.append(QStringLiteral("list"));
                return TestSupport::jsonEnvelope(0, pinFixtureBoard(QJsonArray{}, 9));
            }
            if (r.target.contains(QStringLiteral("/api/friendboard/create"))) {
                log.append(QStringLiteral("create"));
                ++createCalls;
                return createCalls == 1 ? TestSupport::jsonEnvelope(183) : TestSupport::jsonEnvelope(0, QJsonObject{});
            }
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        QStringList notices;
        PinBoard board(pinFixtureHooks(client.apiClient()->session(), &notices));
        board.setCurrent(QStringLiteral("u-a"));
        QTRY_VERIFY_WITH_TIMEOUT(board.loaded(), 5000);
        log.clear();

        board.pinMessage(QStringLiteral("9002"));
        QTRY_COMPARE_WITH_TIMEOUT(int(notices.size()), 1, 5000);
        QCOMPARE(notices.first(), QStringLiteral("Đã ghim tin nhắn"));
        QCOMPARE(createCalls, 2);
        QCOMPARE(log.mid(0, 3), QStringList({QStringLiteral("create"), QStringLiteral("list"), QStringLiteral("create")}));
    }

    void testPinGivesUpAfterOneRetry() {
        int createCalls = 0;
        TestSupport::LoopbackApi api([&createCalls](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/friendboard/list"))) {
                return TestSupport::jsonEnvelope(0, pinFixtureBoard(QJsonArray{}, 9));
            }
            if (r.target.contains(QStringLiteral("/api/friendboard/create"))) {
                ++createCalls;
                return TestSupport::jsonEnvelope(183);
            }
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        QStringList notices;
        PinBoard board(pinFixtureHooks(client.apiClient()->session(), &notices));
        board.setCurrent(QStringLiteral("u-a"));
        QTRY_VERIFY_WITH_TIMEOUT(board.loaded(), 5000);

        board.pinMessage(QStringLiteral("9002"));
        QTRY_COMPARE_WITH_TIMEOUT(int(notices.size()), 1, 5000);
        QTest::qWait(300);
        QCOMPARE(createCalls, 2);
        QVERIFY(notices.first().startsWith(QStringLiteral("Không ghim được tin nhắn")));
    }

    void testFullProfileSuite() {
        ZaloClient client;

        QCOMPARE(client.ui()->showUserProfileModal(), false);
        client.viewProfile(client.myUid());
        QCOMPARE(client.ui()->showUserProfileModal(), true);
        QCOMPARE(client.profile()->isSelf(), true);

        const QString displayNameBeforeEdit = client.profile()->displayName();
        const QString userNameBeforeEdit = client.currentUserName();
        const int genderBeforeEdit = client.profile()->gender();
        const QString dobBeforeEdit = client.profile()->dob();
        const QString bioBeforeEdit = client.profile()->bio();
        client.profile()->updateMyProfile("Nguyễn Văn Test", 1, "01/01/1995", "Yêu công nghệ, thích lập trình");
        QCOMPARE(client.profile()->displayName(), displayNameBeforeEdit);
        QCOMPARE(client.currentUserName(), userNameBeforeEdit);
        QCOMPARE(client.profile()->gender(), genderBeforeEdit);
        QCOMPARE(client.profile()->dob(), dobBeforeEdit);
        QCOMPARE(client.profile()->bio(), bioBeforeEdit);

        client.viewProfile("user-xyz");
        QCOMPARE(client.ui()->showUserProfileModal(), true);
        QCOMPARE(client.profile()->isSelf(), false);
        QCOMPARE(client.profile()->userId(), QString("user-xyz"));

        QCOMPARE(client.profile()->isBlocked(), false);
        QSignalSpy blockSpy(&client, &ZaloClient::notice);
        const QString notSignedIn = client.friendlyErrorForTesting(QStringLiteral("not_logged_in"), 0);
        client.blockList()->block("user-xyz");
        QCOMPARE(client.profile()->isBlocked(), false);
        QCOMPARE(blockSpy.count(), 1);
        QVERIFY(blockSpy.at(0).at(0).toString().endsWith(notSignedIn));
        client.blockList()->unblock("user-xyz");
        QCOMPARE(client.profile()->isBlocked(), false);
        QCOMPARE(blockSpy.count(), 2);
        QVERIFY(blockSpy.at(1).at(0).toString().endsWith(notSignedIn));
        QVERIFY(blockSpy.at(0).at(0).toString() != blockSpy.at(1).at(0).toString());

        client.removeFriend("user-xyz");
        QCOMPARE(client.profile()->isFriend(), false);

        client.ui()->setShowUserProfileModal(false);
        QCOMPARE(client.ui()->showUserProfileModal(), false);
    }

    void testSeenNamesTextListsRecentNamesFirst() {
        ZaloClient client;
        client.setAppLanguage("en");
        client.setUserForTesting("u-seen-a", "Alpha", QString());
        client.setUserForTesting("u-seen-b", "Bravo", QString());
        client.setUserForTesting("u-seen-c", "Charlie", QString());
        client.setUserForTesting("u-seen-d", "Delta", QString());
        client.applyAliasesForTesting({{"u-seen-b", "Bee"}});

        QCOMPARE(client.seenNamesText({}), QString());
        QCOMPARE(client.seenNamesText({"u-seen-a"}), QString("Alpha"));
        QCOMPARE(client.seenNamesText({"u-seen-a", "u-seen-b"}), QString("Bee, Alpha"));
        QCOMPARE(client.seenNamesText({"u-seen-a", "u-seen-b", "u-seen-b", ""}), QString("Bee, Alpha"));
        QCOMPARE(client.seenNamesText({"u-seen-a", "u-seen-b", "u-seen-c", "u-seen-d"}),
                 QString("Delta, Charlie, Bee and 1 other"));
        QCOMPARE(client.seenNamesText({"u-seen-x", "u-seen-a", "u-seen-b", "u-seen-c", "u-seen-d"}),
                 QString("Delta, Charlie, Bee and 2 others"));
        QCOMPARE(client.seenNamesText({"u-seen-x", "u-seen-a"}), QString("Alpha and 1 other"));
        QCOMPARE(client.seenNamesText({"u-seen-x", "u-seen-y"}), QString("2 people"));

        client.setAppLanguage("vi");
        QCOMPARE(client.seenNamesText({"u-seen-x", "u-seen-a", "u-seen-b", "u-seen-c", "u-seen-d"}),
                 QString::fromUtf8("Delta, Charlie, Bee và 2 người khác"));
    }

    void testNumericJsonIdsKeepAllDigits() {
        const QJsonObject parsed = QJsonDocument::fromJson(
            R"({"big":1234567890123456789,"round":2000000000000000000,"mid":100000000,"neg":-42,"small":7,"text":"8000000000000000001"})")
                                       .object();
        QCOMPARE(idOf(parsed.value("big")), QString("1234567890123456789"));
        QCOMPARE(idOf(parsed.value("round")), QString("2000000000000000000"));
        QCOMPARE(idOf(parsed.value("mid")), QString("100000000"));
        QCOMPARE(idOf(parsed.value("neg")), QString("-42"));
        QCOMPARE(idOf(parsed.value("small")), QString("7"));
        QCOMPARE(idOf(parsed.value("text")), QString("8000000000000000001"));
        QCOMPARE(idOf(QJsonValue(1e8)), QString("100000000"));
        QCOMPARE(idOf(QJsonValue(2e18)), QString("2000000000000000000"));
        QCOMPARE(idOf(QJsonValue(qint64(1234567890123456789))), QString("1234567890123456789"));
        QCOMPARE(idOf(QJsonValue()), QString());
        for (const char* key : {"big", "round", "mid", "neg", "small", "text"}) {
            QCOMPARE(jsonIdText(parsed.value(QLatin1String(key))), idOf(parsed.value(QLatin1String(key))));
        }
    }

    void phoneAndOwnProfileNormalisation_data() {
        QTest::addColumn<QString>("raw");
        QTest::addColumn<QString>("expected");
        QTest::newRow("country code to leading zero") << QStringLiteral("84912345678") << QStringLiteral("0912345678");
        QTest::newRow("plus form with spaces") << QStringLiteral("+84 912 345 678") << QStringLiteral("0912345678");
        QTest::newRow("local form untouched") << QStringLiteral("0912345678") << QStringLiteral("0912345678");
        QTest::newRow("double-zero after code untouched") << QStringLiteral("840912345678") << QStringLiteral("840912345678");
        QTest::newRow("short number untouched") << QStringLiteral("8412345") << QStringLiteral("8412345");
    }

    void phoneAndOwnProfileNormalisation() {
        using namespace Zalos::Core::Network::Detail;
        QFETCH(QString, raw);
        QFETCH(QString, expected);
        QCOMPARE(normalizeDisplayPhone(raw), expected);
    }

    void ownProfileIsFoundUnderWrappers() {
        using namespace Zalos::Core::Network::Detail;
        const QString name = QStringLiteral("Fixture New");
        const QJsonObject inner{{"displayName", name}};
        QCOMPARE(pickOwnProfileObject(QJsonObject{{"profile", inner}}).value("displayName").toString(), name);
        QCOMPARE(pickOwnProfileObject(QJsonObject{{"info", inner}}).value("displayName").toString(), name);
        QCOMPARE(pickOwnProfileObject(QJsonObject{{"user", inner}}).value("displayName").toString(), name);
        QCOMPARE(pickOwnProfileObject(QJsonObject{{"displayName", name}}).value("displayName").toString(), name);
        QVERIFY(pickOwnProfileObject(QJsonValue(QJsonObject{})).isEmpty());
    }

    void testPresenceAndStatusFormatting() {
        ZaloClient client;
        client.setAppLanguage("vi");

        client.selectConversation("u-peer-test", "Peer Test", "");
        QCOMPARE(client.currentConversationIsOnline(), false);
        QCOMPARE(client.currentConversationStatus(), QString("Truy cập gần đây"));

        auto* session = client.apiClient()->session();
        emit session->typingReceived(QStringLiteral("u-peer-test"), QStringLiteral("u-peer-test"), false);
        QCOMPARE(client.currentConversationStatus(), QString("Đang soạn tin..."));
        QCOMPARE(client.currentConversationSubtitle(), QString("Đang soạn tin..."));

        client.applyGroupInfoForTesting(QJsonObject{{"g-subtitle", QJsonObject{{"name", "Fixture Group"}, {"totalMember", 7}}},
                                                    {"g-subtitle-unknown", QJsonObject{{"name", "Fixture Group"}}}});
        client.selectConversation("g-subtitle", "Fixture Group", "");
        QCOMPARE(client.currentConversationSubtitle(), QString("7 thành viên"));
        QSignalSpy subtitle(&client, &ZaloClient::conversationStatusChanged);
        client.setAppLanguage("en");
        QVERIFY(subtitle.count() > 0);
        QCOMPARE(client.currentConversationSubtitle(), QString("7 members"));
        client.setAppLanguage("vi");
        emit session->typingReceived(QStringLiteral("g-subtitle"), QStringLiteral("u-peer-test"), true);
        QCOMPARE(client.currentConversationSubtitle(), QString("7 thành viên"));
        client.selectConversation("g-subtitle-unknown", "Fixture Group", "");
        QCOMPARE(client.currentConversationSubtitle(), QString("Nhóm"));
        client.openWelcomeScreen();
        QVERIFY(client.currentConversationSubtitle().isEmpty());

        client.selectConversation("grp-test-99", "Nhóm Test", "");
        QCOMPARE(client.currentConversationIsOnline(), false);
        QVERIFY(client.currentConversationStatus() != "Đang hoạt động");

        QCOMPARE(client.isRestoringSession(), false);

        ThemeManager theme;
        theme.setThemeMode(0);
        QCOMPARE(theme.isDarkMode(), false);
        QCOMPARE(QGuiApplication::palette().color(QPalette::Window), QColor("#F8F9FB"));
        QCOMPARE(QGuiApplication::palette().color(QPalette::Base), QColor("#EBEEF2"));
        QCOMPARE(QGuiApplication::palette().color(QPalette::WindowText), QColor("#21252E"));

        theme.setThemeMode(1);
        QCOMPARE(theme.isDarkMode(), true);
        QCOMPARE(QGuiApplication::palette().color(QPalette::Window), QColor("#1F252C"));
        QCOMPARE(QGuiApplication::palette().color(QPalette::Base), QColor("#0E1115"));
        QCOMPARE(QGuiApplication::palette().color(QPalette::WindowText), QColor("#E8ECEF"));
    }

    void testProfileWritesWaitForServer() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(1); });
        auto isSuccessNotice = [](const QVariantList& args) {
            const QString text = args.first().toString();
            return text.contains(QStringLiteral("Profile updated successfully"))
                || text.contains(QString::fromUtf8("Đã cập nhật thông tin cá nhân"));
        };
        ZaloClient client;
        QSignalSpy notices(&client, &ZaloClient::notice);
        const QString nameBefore = client.currentUserName();

        client.profile()->updateMyProfile(QStringLiteral("Fixture Offline"), 0, QString(), QString());
        QCOMPARE(notices.count(), 1);
        QVERIFY(!isSuccessNotice(notices.first()));
        QCOMPARE(client.currentUserName(), nameBefore);
        QCOMPARE(api.total(), 0);

        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        notices.clear();
        client.profile()->updateMyProfile(QStringLiteral("Fixture Failing"), 0, QString(), QStringLiteral("bio fixture"));
        QTRY_COMPARE_WITH_TIMEOUT(notices.count(), 2, 5000);
        QCOMPARE(client.currentUserName(), nameBefore);
        for (const QList<QVariant>& args : notices) QVERIFY(!isSuccessNotice(args));

        api.setResponder([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(0, QJsonObject{}); });
        notices.clear();
        client.profile()->updateMyProfile(QStringLiteral("Fixture Online"), 0, QString(), QStringLiteral("bio fixture"));
        QTRY_COMPARE_WITH_TIMEOUT(notices.count(), 1, 5000);
        QCOMPARE(client.currentUserName(), QStringLiteral("Fixture Online"));
        QVERIFY(isSuccessNotice(notices.first()));
    }

    void testProfileReusesTheKnownFullAvatar() {
        const QString peer = QStringLiteral("u-full-peer");
        const QString other = QStringLiteral("u-full-other");
        const QString avatarPath = QStringLiteral("/api/social/profile/avatar");
        const QString full = QStringLiteral("https://example.com/s240/full-peer.jpg");
        const QString newFull = QStringLiteral("https://example.com/s240/full-peer-new.jpg");
        QString thumb = QStringLiteral("https://example.com/s120/full-peer.jpg");
        QString reply = full;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(avatarPath))
                return reply.isEmpty() ? TestSupport::jsonEnvelope(1) : TestSupport::jsonEnvelope(0, QJsonObject{{"full_avatar", reply}});
            if (r.target.contains(QStringLiteral("/api/social/friend/getprofiles/v2")))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"changed_profiles", QJsonObject{{peer, QJsonObject{
                    {"displayName", QStringLiteral("Fixture Peer")}, {"avatar", thumb}}}}}});
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setUserForTesting(peer, QStringLiteral("Fixture Peer"), thumb);
        UserProfile* profile = client.profile();

        client.viewProfile(peer);
        QVERIFY(profile->fullAvatar().isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(profile->fullAvatar(), full, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(!profile->loading(), 5000);
        QCOMPARE(api.count(avatarPath), 1);

        client.viewProfile(QStringLiteral("u-me"));
        QVERIFY(profile->fullAvatar().isEmpty());
        client.viewProfile(peer);
        QCOMPARE(profile->fullAvatar(), full);
        QTRY_VERIFY_WITH_TIMEOUT(!profile->loading(), 5000);
        QCOMPARE(api.count(avatarPath), 1);

        reply.clear();
        client.viewProfile(other);
        QVERIFY(profile->fullAvatar().isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(api.count(avatarPath), 2, 5000);
        QTest::qWait(50);
        QVERIFY(profile->fullAvatar().isEmpty());

        reply = newFull;
        thumb = QStringLiteral("https://example.com/s120/full-peer-new.jpg");
        client.viewProfile(peer);
        QTRY_COMPARE_WITH_TIMEOUT(profile->fullAvatar(), newFull, 5000);
        QCOMPARE(api.count(avatarPath), 3);

        client.logout();
        QVERIFY(profile->fullAvatar().isEmpty());
        QVERIFY(client.fullAvatarOf(peer).isEmpty());
    }

    void testShownProfileLoadsAndForgetsOnLogout() {
        const QString peer = QStringLiteral("u-peer");
        const auto details = [](const QString& uid) {
            return TestSupport::jsonEnvelope(0, QJsonObject{{"changed_profiles", QJsonObject{{uid + "_0", QJsonObject{
                {"displayName", QStringLiteral("Fixture Peer")}, {"status", QStringLiteral("bio fixture")},
                {"gender", 1}, {"sdob", QStringLiteral("02/03/1994")}, {"phoneNumber", ""}}}}}});
        };
        QByteArray detailsReply = details(peer);
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/social/friend/getprofiles/v2"))) return detailsReply;
            if (r.target.contains(QStringLiteral("/api/friend/reqstatus")))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"is_friend", 0}, {"is_requesting", 1}});
            if (r.target.contains(QStringLiteral("/api/friend/group/related")))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"groupRelateds", QJsonObject{{peer, QJsonArray{"g-shared"}}}}});
            if (r.target.contains(QStringLiteral("/api/social/avatar-list")))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"photos", QJsonArray{QJsonObject{{"photoId", "p-1"}}}}});
            if (r.target.contains(QStringLiteral("/api/friend/feed/block"))) return TestSupport::jsonEnvelope(0);
            if (r.target.contains(QStringLiteral("/api/social/profile/avatar")))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"full_avatar", "https://example.com/fixture-peer.jpg"}});
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        UserProfile* profile = client.profile();

        client.viewProfile(peer);
        QVERIFY(client.ui()->showUserProfileModal());
        QVERIFY(profile->loading());
        QTRY_VERIFY_WITH_TIMEOUT(!profile->loading(), 5000);
        QCOMPARE(profile->displayName(), QStringLiteral("Fixture Peer"));
        QCOMPARE(profile->bio(), QStringLiteral("bio fixture"));
        QCOMPARE(profile->dob(), QStringLiteral("02/03/1994"));
        QTRY_COMPARE_WITH_TIMEOUT(profile->friendRequestState(), 2, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(int(profile->relatedGroups().size()), 1, 5000);
        QCOMPARE(client.displayNameOf(peer), QStringLiteral("Fixture Peer"));

        profile->setFeedBlocked(true);
        QTRY_VERIFY_WITH_TIMEOUT(profile->feedBlocked(), 5000);
        profile->loadMyAvatarHistory();
        QTRY_COMPARE_WITH_TIMEOUT(int(profile->myAvatarHistory().size()), 1, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/social/profile/avatar")), 1, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(profile->fullAvatar(), QStringLiteral("https://example.com/fixture-peer.jpg"), 5000);

        client.viewProfile(QStringLiteral("u-me"));
        QVERIFY(profile->isSelf());
        QCOMPARE(profile->fullAvatar(), QString());

        detailsReply = QByteArray();
        client.viewProfile(peer);
        QTRY_COMPARE_WITH_TIMEOUT(api.held(), 1, 5000);
        QSignalSpy changed(profile, &UserProfile::changed);
        QSignalSpy historyChanged(profile, &UserProfile::myAvatarHistoryChanged);
        client.logout();
        QVERIFY(changed.count() >= 1);
        QCOMPARE(historyChanged.count(), 1);
        QVERIFY(!client.ui()->showUserProfileModal());
        const auto isEmpty = [profile]() {
            return profile->userId().isEmpty() && profile->displayName().isEmpty() && profile->bio().isEmpty()
                && !profile->loading() && !profile->feedBlocked() && profile->friendRequestState() == 0
                && profile->relatedGroups().isEmpty() && profile->myAvatarHistory().isEmpty();
        };
        QVERIFY(isEmpty());

        client.setLoggedInForTesting(true);
        const int settled = changed.count();
        api.answerHeld(details(peer));
        QTest::qWait(200);
        QCOMPARE(changed.count(), settled);
        QVERIFY(isEmpty());
    }

    void testAddMembersSkipsCurrentMembers() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-in"), QStringLiteral("Fixture Inside"), QString());
        client.setUserForTesting(QStringLiteral("u-out"), QStringLiteral("Fixture Outside"), QString());
        client.setFriendsForTesting({QStringLiteral("u-in"), QStringLiteral("u-out")});
        client.applyGroupInfoForTesting(QJsonObject{{"g-add-1", QJsonObject{{"name", "Fixture Group"},
                                                                            {"memVerList", QJsonArray{"u-me_0", "u-in_0"}}}}});
        auto ids = [](const QVariantList& rows) {
            QStringList out;
            for (const QVariant& v : rows) out << v.toMap().value("id").toString();
            return out;
        };
        QCOMPARE(ids(client.friendsForCard()), QStringList({"u-in", "u-out"}));
        QCOMPARE(ids(client.friendsForCard(QString(), QStringLiteral("g-add-1"))), QStringList({"u-out"}));
        QCOMPARE(ids(client.friendsForCard(QStringLiteral("inside"), QStringLiteral("g-add-1"))), QStringList());
        QSignalSpy finished(client.groupAdmin(), &Zalos::Core::Network::GroupAdmin::groupMembersAddFinished);
        client.groupAdmin()->addMembersToGroup(QStringLiteral("g-add-1"), {QStringLiteral("u-out")});
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.first().at(0).toBool(), false);
    }

    void testFriendAndGroupWritesWaitForServer() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(1); });
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QSignalSpy notices(&client, &ZaloClient::notice);
        auto friendIds = [&client]() {
            QStringList ids;
            for (const QVariant& v : client.friendsForCard()) ids << v.toMap().value("id").toString();
            return ids;
        };
        client.setUserForTesting(QStringLiteral("u-rm-1"), QStringLiteral("Fixture Remove"), QString());
        client.setFriendsForTesting({QStringLiteral("u-rm-1")});
        ConversationItem group;
        group.id = QStringLiteral("g-cn-1");
        group.name = QStringLiteral("Fixture Old Name");
        group.isGroup = true;
        client.conversationModel()->setConversations({group});

        client.removeFriend(QStringLiteral("u-rm-1"));
        QCOMPARE(notices.count(), 1);
        QVERIFY(friendIds().contains(QStringLiteral("u-rm-1")));
        client.groupAdmin()->changeGroupName(QStringLiteral("g-cn-1"), QStringLiteral("Fixture New Name"));
        QCOMPARE(notices.count(), 2);
        QCOMPARE(client.conversationModel()->conversation(QStringLiteral("g-cn-1")).name, QStringLiteral("Fixture Old Name"));
        QCOMPARE(api.total(), 0);

        client.setLoggedInForTesting(true);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.removeFriend(QStringLiteral("u-rm-1"));
        QTRY_COMPARE_WITH_TIMEOUT(notices.count(), 3, 5000);
        QVERIFY(friendIds().contains(QStringLiteral("u-rm-1")));
        client.groupAdmin()->changeGroupName(QStringLiteral("g-cn-1"), QStringLiteral("Fixture New Name"));
        QTRY_COMPARE_WITH_TIMEOUT(notices.count(), 4, 5000);
        QCOMPARE(client.conversationModel()->conversation(QStringLiteral("g-cn-1")).name, QStringLiteral("Fixture Old Name"));

        api.setResponder([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(0, QJsonObject{}); });
        client.removeFriend(QStringLiteral("u-rm-1"));
        QTRY_VERIFY_WITH_TIMEOUT(!friendIds().contains(QStringLiteral("u-rm-1")), 5000);
        client.groupAdmin()->changeGroupName(QStringLiteral("g-cn-1"), QStringLiteral("Fixture New Name"));
        QTRY_COMPARE_WITH_TIMEOUT(client.conversationModel()->conversation(QStringLiteral("g-cn-1")).name,
                                  QStringLiteral("Fixture New Name"), 5000);
    }

    void testRemoveMemberUsesKickoutEndpoint() {
        bool kickOk = false;
        TestSupport::LoopbackApi api([&kickOk](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/group/kickout"))) return TestSupport::jsonEnvelope(1);
            if (!kickOk) return TestSupport::jsonEnvelope(1);
            return TestSupport::jsonEnvelope(0, QJsonObject{});
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        QSignalSpy notices(&client, &ZaloClient::notice);

        client.groupAdmin()->removeMemberFromGroup(QStringLiteral("g-kick-1"), QStringLiteral("u-peer"));
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/group/kickout")), 1, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(notices.count(), 1, 3000);

        kickOk = true;
        client.groupAdmin()->removeMemberFromGroup(QStringLiteral("g-kick-1"), QStringLiteral("u-peer"));
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/group/kickout")), 2, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(notices.count(), 2, 3000);
    }

    void testGroupConfirmsKeepTheirGroupWhenTheChatChanges() {
        using Zalos::Core::Network::GroupAdmin;
        using Zalos::Core::Views::ChatMenuModel;
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            for (const char* path : {"/api/group/kickout", "/api/group/change-owner", "/api/group/leave"}) {
                if (r.target.contains(QLatin1String(path))) return TestSupport::jsonEnvelope(0, QJsonObject{{"memberError", QJsonArray{}}});
            }
            return TestSupport::jsonEnvelope(1);
        });
        const QString asked = QStringLiteral("g-confirm-asked");
        const QString other = QStringLiteral("g-confirm-other");
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setUserForTesting(QStringLiteral("u-heir"), QStringLiteral("Fixture Heir"), QString());
        client.setUserForTesting(QStringLiteral("u-peer"), QStringLiteral("Fixture Peer"), QString());
        const auto group = [](const QString& owner, const QJsonArray& members) {
            return QJsonObject{{"name", "Fixture Confirm Group"}, {"totalMember", members.size()}, {"creatorId", owner}, {"memVerList", members}};
        };
        client.applyGroupInfoForTesting(QJsonObject{{asked, group(QStringLiteral("u-me"), {"u-me_0", "u-heir_0", "u-peer_0"})},
                                                    {other, group(QStringLiteral("u-peer"), {"u-me_0", "u-peer_0"})}});
        client.selectConversation(asked, QStringLiteral("Fixture Confirm Group"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        QSignalSpy stale(client.groupAdmin(), &GroupAdmin::groupInfoStale);
        QSignalSpy owners(client.groupAdmin(), &GroupAdmin::groupOwnerChanged);
        QSignalSpy left(client.groupAdmin(), &GroupAdmin::groupLeft);

        ChatMenuModel menu;
        menu.setTargetId(asked);
        menu.setMemberId(QStringLiteral("u-peer"));
        menu.setMemberName(QStringLiteral("Fixture Peer"));
        menu.setMenu(ChatMenuModel::Member);
        QCOMPARE(menu.rowCount(), 4);
        menu.trigger(2);
        QObject* confirm = nullptr;
        QTRY_VERIFY((confirm = window->findChild<QObject*>(QStringLiteral("removeMemberConfirmDialog"))) != nullptr && confirm->property("opened").toBool());
        QVERIFY(confirm->property("message").toString().contains(QStringLiteral("Fixture Peer")));
        client.selectConversation(other, QStringLiteral("Fixture Confirm Group"), QString());
        QCOMPARE(menu.rowCount(), 4);
        QVERIFY(QMetaObject::invokeMethod(confirm, "accept"));
        QTRY_COMPARE_WITH_TIMEOUT(stale.count(), 1, 5000);
        QCOMPARE(stale.first().first().toString(), asked);

        client.selectConversation(asked, QStringLiteral("Fixture Confirm Group"), QString());
        if (!client.ui()->showConversationInfo()) client.ui()->toggleConversationInfo();
        QQuickItem* action = nullptr;
        QTRY_VERIFY((action = findVisible(window->contentItem(), QStringLiteral("infoLeaveGroupAction"))) != nullptr);
        QVERIFY(QMetaObject::invokeMethod(findVisible(action, QStringLiteral("quickActionCircle")), "click"));
        QObject* leave = nullptr;
        QTRY_VERIFY((leave = window->findChild<QObject*>(QStringLiteral("leaveGroupDialog"))) != nullptr && leave->property("opened").toBool());
        QCOMPARE(leave->property("groupId").toString(), asked);
        QCOMPARE(leave->property("ownerMustPickSuccessor").toBool(), true);
        QCOMPARE(leave->property("okEnabled").toBool(), false);
        leave->setProperty("selectedNewOwnerId", QStringLiteral("u-heir"));
        QCOMPARE(leave->property("okEnabled").toBool(), true);
        client.selectConversation(other, QStringLiteral("Fixture Confirm Group"), QString());
        QCOMPARE(client.currentConversationId(), other);
        QCOMPARE(leave->property("ownerMustPickSuccessor").toBool(), true);
        QVERIFY(QMetaObject::invokeMethod(leave, "accept"));
        QTRY_COMPARE_WITH_TIMEOUT(left.count(), 1, 5000);
        QCOMPARE(owners.count(), 1);
        QCOMPARE(owners.first().at(0).toString(), asked);
        QCOMPARE(owners.first().at(1).toString(), QStringLiteral("u-heir"));
        QCOMPARE(left.first().first().toString(), asked);
        client.ui()->toggleConversationInfo();
    }

    void testGroupAdminDropsPendingActionsOnLogout() {
        using Zalos::Core::Network::GroupAdmin;
        const QByteArray created = TestSupport::jsonEnvelope(0, QJsonObject{{"groupId", "g-ga-new"}});
        TestSupport::LoopbackApi api([&created](const TestSupport::LoopbackApi::Request& r) {
            return r.target.contains(QStringLiteral("/api/group/create/v2")) ? created : TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        GroupAdmin* admin = client.groupAdmin();
        QSignalSpy createFinished(admin, &GroupAdmin::groupCreateFinished);
        QSignalSpy addFinished(admin, &GroupAdmin::groupMembersAddFinished);
        QSignalSpy groupCreated(admin, &GroupAdmin::groupCreated);
        QSignalSpy groupRenamed(admin, &GroupAdmin::groupRenamed);
        QSignalSpy groupLeft(admin, &GroupAdmin::groupLeft);

        const QStringList members{QStringLiteral("u-a"), QStringLiteral("u-b")};
        admin->createGroup(QStringLiteral("Fixture Created"), members);
        QTRY_COMPARE(groupCreated.count(), 1);
        QCOMPARE(createFinished.count(), 1);
        QVERIFY(createFinished.first().at(0).toBool());
        QCOMPARE(client.currentConversationId(), QStringLiteral("g-ga-new"));

        const QString groupId = QStringLiteral("g-ga-old");
        client.applyGroupInfoForTesting(QJsonObject{{groupId, QJsonObject{{"name", "Fixture Before"}, {"creatorId", "u-me"},
                                                                         {"memVerList", QJsonArray{"u-me_0", "u-a_0"}},
                                                                         {"setting", QJsonObject{{"lockSendMsg", 1}}}}}});
        QVERIFY(!admin->settingsOf(groupId).isEmpty());
        api.setResponder([](const TestSupport::LoopbackApi::Request& r) {
            for (const char* path : {"/api/group/create/v2", "/api/group/invite/v2", "/api/group/updateinfo", "/api/group/leave"}) {
                if (r.target.contains(QLatin1String(path))) return QByteArray();
            }
            return TestSupport::jsonEnvelope(1);
        });
        admin->createGroup(QStringLiteral("Fixture Late"), members);
        admin->addMembersToGroup(groupId, members);
        admin->changeGroupName(groupId, QStringLiteral("Fixture After"));
        admin->leaveGroup(groupId, false, true);
        QTRY_COMPARE(api.held(), 4);
        QCOMPARE(createFinished.count(), 1);
        QCOMPARE(addFinished.count(), 0);

        client.logout();
        QVERIFY(admin->settingsOf(groupId).isEmpty());
        QCOMPARE(createFinished.count(), 2);
        QVERIFY(!createFinished.last().at(0).toBool());
        QCOMPARE(addFinished.count(), 1);
        QVERIFY(!addFinished.last().at(0).toBool());

        QSignalSpy notices(&client, &ZaloClient::notice);
        api.answerHeld(created);
        QTest::qWait(200);
        QCOMPARE(createFinished.count(), 2);
        QCOMPARE(addFinished.count(), 1);
        QCOMPARE(groupCreated.count(), 1);
        QCOMPARE(groupRenamed.count(), 0);
        QCOMPARE(groupLeft.count(), 0);
        for (const auto& shown : std::as_const(notices)) {
            const QString text = shown.value(0).toString();
            QVERIFY(!text.contains(QString::fromUtf8("nhóm"), Qt::CaseInsensitive));
            QVERIFY(!text.contains(QStringLiteral("group"), Qt::CaseInsensitive));
        }
        QVERIFY(!client.isThreadReadOnly(groupId));
    }

    void testRemovedFriendIsDroppedAfterRefresh() {
        bool replyArray = true;
        TestSupport::LoopbackApi api([&replyArray](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/social/friend/getfriends"))) return TestSupport::jsonEnvelope(1);
            if (!replyArray) return TestSupport::jsonEnvelope(0, QJsonObject{});
            return TestSupport::jsonEnvelope(0, QJsonArray{QJsonObject{
                {"userId", "u-keep"}, {"displayName", "Fixture Keep"}, {"avatar", ""}}});
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.openOfflineCacheForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setFriendsForTesting({QStringLiteral("u-gone"), QStringLiteral("u-keep")});
        auto profileOf = [&client](const QString& id) {
            for (const ZaloOfflineStore::CachedProfile& p : client.offlineStore()->loadProfiles()) {
                if (p.id == id) return p;
            }
            return ZaloOfflineStore::CachedProfile{};
        };

        client.refreshContacts();
        QTRY_VERIFY_WITH_TIMEOUT(profileOf(QStringLiteral("u-gone")).id == QStringLiteral("u-gone"), 5000);
        QVERIFY(!profileOf(QStringLiteral("u-gone")).isFriend);
        QVERIFY(profileOf(QStringLiteral("u-keep")).isFriend);

        replyArray = false;
        client.setFriendsForTesting({QStringLiteral("u-keep")});
        client.refreshContacts();
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/social/friend/getfriends")), 2, 3000);
        QTest::qWait(300);
        QVERIFY(profileOf(QStringLiteral("u-keep")).isFriend);
    }

    void testStrangerRankRetriesAfterFailure() {
        bool rankOk = false;
        TestSupport::LoopbackApi api([&rankOk](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/social/profile/getrank"))) return TestSupport::jsonEnvelope(1);
            if (!rankOk) return TestSupport::jsonEnvelope(1);
            return TestSupport::jsonEnvelope(0, QJsonObject{{"userRank", "BLACK"}});
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setFriendsForTesting({QStringLiteral("u-known")});
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        ConversationItem stranger;
        stranger.id = QStringLiteral("u-str-1");
        stranger.name = QStringLiteral("Fixture Stranger");
        client.conversationModel()->setConversations({stranger});

        client.selectConversation(QStringLiteral("u-str-1"), QStringLiteral("Fixture Stranger"), QString());
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/social/profile/getrank")), 1, 3000);
        QTest::qWait(300);
        rankOk = true;
        client.selectConversation(QStringLiteral("u-str-1"), QStringLiteral("Fixture Stranger"), QString());
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/social/profile/getrank")), 2, 3000);
        QTest::qWait(300);
        client.selectConversation(QStringLiteral("u-str-1"), QStringLiteral("Fixture Stranger"), QString());
        QTest::qWait(300);
        QCOMPARE(api.count(QStringLiteral("/api/social/profile/getrank")), 2);
    }

    void testGroupLinkErrorIsNotReportedAsDisabled() {
        bool linkOk = false;
        TestSupport::LoopbackApi api([&linkOk](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/group/link/detail"))) return TestSupport::jsonEnvelope(1);
            if (!linkOk) return TestSupport::jsonEnvelope(1);
            return TestSupport::jsonEnvelope(0, QJsonObject{{"link", "https://zalo.me/g/fixture-link"}, {"enabled", 1}});
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.applyGroupInfoForTesting(QJsonObject{{"g-link", QJsonObject{
            {"name", "Fixture Link Group"}, {"totalMember", 2}, {"creatorId", "u-me"},
            {"memVerList", QJsonArray{"u-me_0", "u-peer_0"}}}}});
        QSignalSpy notices(&client, &ZaloClient::notice);

        client.groupAdmin()->openManage(QStringLiteral("g-link"));
        QTRY_VERIFY_WITH_TIMEOUT(client.groupAdmin()->link().value("error").toBool(), 3000);
        QVERIFY(!client.groupAdmin()->link().contains(QStringLiteral("enabled")));
        client.groupAdmin()->createLink();
        QTest::qWait(200);
        QCOMPARE(api.count(QStringLiteral("/api/group/link/new")), 0);
        QVERIFY(notices.count() >= 1);

        linkOk = true;
        client.groupAdmin()->retryLink();
        QTRY_VERIFY_WITH_TIMEOUT(client.groupAdmin()->link().value("enabled").toBool(), 3000);
        QVERIFY(!client.groupAdmin()->link().value("error").toBool());
    }

    void testBlockedListKeepsEveryPage() {
        bool blockedFail = false;
        int blockedPages = 0;
        TestSupport::LoopbackApi api([&blockedFail, &blockedPages](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/friend/blocklistv2"))) return TestSupport::jsonEnvelope(1);
            if (blockedFail) return TestSupport::jsonEnvelope(1);
            const bool second = ++blockedPages == 2;
            const int base = second ? 100 : 0;
            const int size = second ? 2 : 100;
            QJsonArray profiles;
            for (int i = 0; i < size; ++i) {
                profiles.append(QJsonObject{{"userId", QStringLiteral("u-blk-%1").arg(base + i)},
                                            {"displayName", QStringLiteral("Fixture Blocked %1").arg(base + i)},
                                            {"avatar", ""}});
            }
            return TestSupport::jsonEnvelope(0, QJsonObject{{"profiles", profiles}});
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));

        client.blockList()->refresh();
        QTRY_COMPARE_WITH_TIMEOUT(int(client.blockList()->list().size()), 102, 5000);
        QCOMPARE(api.count(QStringLiteral("/api/friend/blocklistv2")), 2);

        blockedFail = true;
        client.blockList()->refresh();
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/friend/blocklistv2")), 3, 3000);
        QTest::qWait(200);
        QCOMPARE(int(client.blockList()->list().size()), 102);
    }

    void testBlockingRollsBackAndForgetsOnLogout() {
        QByteArray blockReply = TestSupport::jsonEnvelope(1);
        QByteArray listReply = TestSupport::jsonEnvelope(1);
        TestSupport::LoopbackApi api([&blockReply, &listReply](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/friend/blocklistv2"))) return listReply;
            if (r.target.contains(QStringLiteral("/api/friend/block"))) return blockReply;
            return TestSupport::jsonEnvelope(1);
        });
        const QByteArray blockedPeer = TestSupport::jsonEnvelope(0, QJsonObject{{"profiles", QJsonArray{
            QJsonObject{{"userId", QStringLiteral("u-peer")}, {"displayName", QStringLiteral("Fixture Peer")}, {"avatar", ""}}}}});
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.selectConversation(QStringLiteral("u-peer"), QStringLiteral("Fixture Peer"), QString());
        BlockedUsers* blockList = client.blockList();
        const QString peer = QStringLiteral("u-peer");

        blockList->block(QStringLiteral("u-me"));
        QVERIFY(!blockList->contains(QStringLiteral("u-me")));

        blockList->block(peer);
        QVERIFY(client.currentConversationBlocked());
        QTRY_VERIFY_WITH_TIMEOUT(!client.currentConversationBlocked(), 3000);
        QCOMPARE(api.count(QStringLiteral("/api/friend/blocklistv2")), 0);

        blockReply = TestSupport::jsonEnvelope(0);
        listReply = blockedPeer;
        blockList->block(peer);
        QTRY_COMPARE_WITH_TIMEOUT(int(blockList->list().size()), 1, 3000);
        QVERIFY(client.currentConversationBlocked());

        listReply = QByteArray();
        blockList->refresh();
        QTRY_COMPARE_WITH_TIMEOUT(api.held(), 1, 3000);
        QSignalSpy listChanged(blockList, &BlockedUsers::listChanged);
        QSignalSpy idsReplaced(blockList, &BlockedUsers::idsReplaced);
        client.logout();
        QCOMPARE(listChanged.count(), 1);
        QVERIFY(blockList->list().isEmpty());
        QVERIFY(!blockList->contains(peer));

        client.setLoggedInForTesting(true);
        api.answerHeld(blockedPeer);
        QTest::qWait(200);
        QCOMPARE(listChanged.count(), 1);
        QCOMPARE(idsReplaced.count(), 0);
        QVERIFY(!blockList->contains(peer));
    }

    void testPinTopicUpdateRefreshesPoll() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(1); });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setGroupForTesting(QStringLiteral("g-pin"), QStringLiteral("Fixture Pin Group"), QString());
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));

        client.pins()->setCurrent(QStringLiteral("g-pin"));
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/board/pin/list")), 1, 3000);
        client.handleSyncControlForTesting(QStringLiteral("group"), QStringLiteral("update_pin_topic"), QJsonObject{
            {"groupId", "g-pin"},
            {"groupTopic", QJsonObject{{"params", QStringLiteral("{\"pollId\":9911}")}}}});
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/poll/detail")), 1, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/board/pin/list")), 2, 3000);
    }

    void testReminderDuePayloads() {
        using Zalos::Core::Network::ReminderBoard;
        const qint64 now = 1700000000000LL;
        const auto due = [now](const QJsonObject& event) { return ReminderBoard::dueFromJson(event, now); };

        const auto full = due(QJsonObject{{"topicId", 7001}, {"msg", "\"Fixture meeting\""}, {"remindType", 0}, {"time", "1699999999000"}});
        QCOMPARE(full.id, QStringLiteral("7001"));
        QCOMPARE(full.title, QStringLiteral("Fixture meeting"));
        QVERIFY(full.lead == ReminderBoard::Lead::HalfHour);
        QCOMPARE(full.at, 1699999999000LL);
        QVERIFY(due(QJsonObject{{"topicId", "1"}, {"remindType", 2}}).lead == ReminderBoard::Lead::Day);
        QVERIFY(due(QJsonObject{{"topicId", "1"}, {"remindType", 9}}).lead == ReminderBoard::Lead::Now);
        QCOMPARE(due(QJsonObject{{"topicId", "1"}, {"startTime", 1699999998}}).at, 1699999998000LL);
        QCOMPARE(due(QJsonObject{{"topicId", "1"}, {"remindType", 0}, {"startTime", now + 1800000}}).at, 0);
        QCOMPARE(due(QJsonObject{{"topicId", "1"}, {"time", now + 86400000}}).at, 0);
        const auto odd = due(QJsonObject{{"topicId", QJsonObject{}}, {"msg", QJsonArray{1}}, {"time", "soon"}, {"remindType", QJsonValue::Null}});
        QVERIFY(odd.id.isEmpty());
        QVERIFY(odd.title.isEmpty());
        QCOMPARE(odd.at, 0);
    }

    void testDueGroupReminderShowsOneNoticeAndPopup() {
        ZaloClient client;
        client.setAppLanguage("vi");
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setReminderWaitForTesting(20);
        const auto rows = [&client](const char* id) { return client.messageModel()->threadOf(QLatin1String(id)); };
        const auto shown = [&client](const char* id) {
            return client.notificationsForTesting()->shownForTesting(QStringLiteral("thread:") + QLatin1String(id));
        };
        const auto fire = [&client](const QJsonObject& data, bool replayed = false) {
            client.handleSyncControlForTesting(QStringLiteral("group"), QStringLiteral("remind_topic"), data, replayed);
        };
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        for (const char* id : {"g-due", "g-due-half", "g-due-hidden", "g-due-muted", "g-due-old"}) {
            client.setGroupForTesting(QLatin1String(id), QStringLiteral("Fixture Due Group"), QString());
        }

        const QJsonObject event{{"group_id", "g-due"}, {"topicId", "7101"}, {"msg", "\"Fixture meeting\""}, {"creatorId", "u-owner"},
                                {"startTime", now}, {"time", now}, {"repeat", 0}, {"remindType", 1}};
        fire(event);
        QTRY_COMPARE(rows("g-due").size(), 1);
        QCOMPARE(rows("g-due").first().messageType(), QStringLiteral("system"));
        QCOMPARE(rows("g-due").first().text, QString::fromUtf8("Nhắc hẹn: \"Fixture meeting\""));
        QCOMPARE(rows("g-due").first().extra().value("reminderEventId").toString(), QStringLiteral("7101"));
        QTRY_COMPARE(shown("g-due"), 1);
        QCOMPARE(client.conversationModel()->conversation(QStringLiteral("g-due")).unreadCount, 0);
        fire(event);
        fire(event, true);

        fire(QJsonObject{{"groupId", "g-due-half"}, {"topicId", "7102"}, {"msg", ""}, {"time", now}, {"remindType", 0}});
        QTRY_COMPARE(rows("g-due-half").size(), 1);
        QCOMPARE(rows("g-due-half").first().text, QString::fromUtf8("Nhắc hẹn - 30 phút nữa"));

        client.setHiddenThreadsForTesting({QStringLiteral("g-due-hidden")});
        client.handleSyncControlForTesting("mute", "set", QJsonObject{{"toId", "g-due-muted"}, {"duration", 3600}, {"muteMode", 1},
                                                                      {"systemTime", now / 1000}, {"currentTime", now / 1000}});
        fire(QJsonObject{{"groupId", "g-due-hidden"}, {"topicId", "7103"}, {"msg", "Fixture"}, {"time", now}});
        fire(QJsonObject{{"groupId", "g-due-muted"}, {"topicId", "7104"}, {"msg", "Fixture"}, {"time", now}});
        fire(QJsonObject{{"groupId", "g-due-old"}, {"topicId", "7105"}, {"msg", "Fixture"}, {"time", now - 3600000}}, true);
        QTRY_COMPARE(rows("g-due-hidden").size(), 1);
        QTRY_COMPARE(rows("g-due-muted").size(), 1);
        QTRY_COMPARE(rows("g-due-old").size(), 1);

        fire(QJsonObject{});
        fire(QJsonObject{{"groupId", "g-due-odd"}});
        fire(QJsonObject{{"groupId", "g-due-odd"}, {"topicId", QJsonArray{}}, {"msg", 5}, {"time", QJsonObject{}}});
        fire(QJsonObject{{"groupId", "g-due-odd"}, {"topicId", "7106"}, {"msg", "Fixture"}}, true);
        QTest::qWait(100);
        QCOMPARE(rows("g-due-odd").size(), 0);
        QCOMPARE(rows("g-due").size(), 1);
        QCOMPARE(shown("g-due"), 1);
        for (const char* id : {"g-due-hidden", "g-due-muted", "g-due-old"}) QVERIFY2(shown(id) == 0, id);

        fire(QJsonObject{{"groupId", "g-due-out"}, {"topicId", "7107"}, {"msg", "Fixture"}, {"time", now}});
        client.logout();
        QTest::qWait(100);
        QCOMPARE(rows("g-due-out").size(), 0);
    }

    void testDueReminderMessageReplacesNotice() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setReminderWaitForTesting(20);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto fire = [&client, now](const char* group, const char* topic) {
            client.handleSyncControlForTesting(QStringLiteral("group"), QStringLiteral("remind_topic"),
                                               QJsonObject{{"groupId", group}, {"topicId", topic}, {"msg", "Fixture"}, {"time", now}});
        };
        const auto card = [&client, now](const char* group, const char* id, const char* topic) {
            const QJsonObject action{{"actionId", "action.open.reminder"},
                                     {"data", QString::fromUtf8(QJsonDocument(QJsonObject{
                                                  {"act", "remind_topic"}, {"data", QJsonObject{{"topicId", topic}}}}).toJson())}};
            const QString params = QString::fromUtf8(QJsonDocument(QJsonObject{{"actions", QJsonArray{action}}}).toJson());
            emit client.apiClient()->session()->messagesReceived(QJsonArray{QJsonObject{
                {"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-system"}, {"idTo", group}, {"msgType", "chat.ecard"},
                {"content", QJsonObject{{"title", "Fixture reminder"}, {"description", ""}, {"params", params}}},
                {"ts", QString::number(now)}}}, true, false);
        };
        const auto rows = [&client](const char* id) { return client.messageModel()->threadOf(QLatin1String(id)); };
        const auto shown = [&client](const char* id) {
            return client.notificationsForTesting()->shownForTesting(QStringLiteral("thread:") + QLatin1String(id));
        };

        card("g-card-first", "7201", "7301");
        fire("g-card-first", "7301");
        fire("g-card-late", "7302");
        QTRY_COMPARE(rows("g-card-late").size(), 1);
        QTRY_COMPARE(shown("g-card-late"), 1);
        card("g-card-late", "7202", "7302");
        QTest::qWait(100);

        QCOMPARE(rows("g-card-first").size(), 1);
        QCOMPARE(rows("g-card-first").first().id, QStringLiteral("7201"));
        QCOMPARE(rows("g-card-first").first().extra().value("reminderEventId").toString(), QStringLiteral("7301"));
        QCOMPARE(shown("g-card-first"), 1);
        QCOMPARE(rows("g-card-late").size(), 1);
        QCOMPARE(rows("g-card-late").first().id, QStringLiteral("7202"));
        QCOMPARE(shown("g-card-late"), 1);
        QCOMPARE(client.conversationModel()->conversation(QStringLiteral("g-card-late")).unreadCount, 1);
    }

    void testGroupAdminFlagsRefreshComposer() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(1); });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.selectConversation(QStringLiteral("g-adm"), QStringLiteral("Fixture Admin Group"), QString());

        QSignalSpy composer(&client, &ZaloClient::composerStateChanged);
        QList<int> membersAtEmit;
        QObject::connect(&client, &ZaloClient::composerStateChanged, &client, [&client, &membersAtEmit]() {
            membersAtEmit << int(client.groupMembers(QStringLiteral("g-adm")).size());
        });
        client.applyGroupInfoForTesting(QJsonObject{{"g-adm", QJsonObject{
            {"name", "Fixture Admin Group"}, {"totalMember", 2}, {"creatorId", "u-owner"},
            {"memVerList", QJsonArray{"u-owner_0", "u-me_0"}}}}});
        QVERIFY(composer.count() >= 1);
        QCOMPARE(int(membersAtEmit.size()), composer.count());
        for (const int members : membersAtEmit) QCOMPARE(members, 2);

        composer.clear();
        client.handleGroupControlForTesting(QStringLiteral("add_admin"), QJsonObject{
            {"groupId", "g-adm"}, {"sourceId", "u-owner"}, {"updateMembers", QJsonArray{QJsonObject{{"id", "u-me"}}}}});
        QCOMPARE(composer.count(), 1);
        QCOMPARE(client.myGroupRole(QStringLiteral("g-adm")), QStringLiteral("admin"));
    }

    void testSwitchingChatsNotifiesEachStateOnce() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.applyGroupInfoForTesting(QJsonObject{{"g-switch", QJsonObject{{"name", "Fixture Switch Group"}, {"totalMember", 7}}}});
        selectConversationSettled(client, QStringLiteral("u-switch"), QStringLiteral("Fixture Peer"), QString());

        QSignalSpy switched(&client, &ZaloClient::currentConversationChanged);
        QSignalSpy details(&client, &ZaloClient::currentConversationDetailsChanged);
        QSignalSpy status(&client, &ZaloClient::conversationStatusChanged);
        QSignalSpy composer(&client, &ZaloClient::composerStateChanged);
        QSignalSpy pinned(&client, &ZaloClient::pinnedMessageChanged);
        QString subtitleAtEmit;
        connect(&client, &ZaloClient::conversationStatusChanged, &client,
                [&client, &subtitleAtEmit]() { subtitleAtEmit = client.currentConversationSubtitle(); });
        selectConversationSettled(client, QStringLiteral("g-switch"), QStringLiteral("Fixture Switch Group"), QString());
        QCOMPARE(switched.count(), 1);
        QCOMPARE(details.count(), 1);
        QCOMPARE(status.count(), 1);
        QCOMPARE(composer.count(), 1);
        QVERIFY(pinned.count() >= 1);
        QVERIFY(subtitleAtEmit.startsWith(QStringLiteral("7 ")));
    }

    void testUnchangedProfilesStayQuiet() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        const auto row = [&client](const QString& id, const QString& name, bool group) {
            ConversationItem item;
            item.id = id;
            item.name = name;
            item.isGroup = group;
            item.memberCount = group ? 3 : 0;
            client.conversationModel()->upsertConversation(item);
        };
        const auto apply = [&client](const QString& name, int members) {
            client.applyGroupInfoForTesting(QJsonObject{{"g-quiet", QJsonObject{{"name", name}, {"totalMember", members},
                {"creatorId", "u-owner"}, {"memVerList", QJsonArray{"u-owner_0", "u-me_0"}}}}});
        };
        row(QStringLiteral("g-quiet"), QStringLiteral("Fixture Quiet Group"), true);
        row(QStringLiteral("u-quiet"), QStringLiteral("Fixture Quiet"), false);
        client.setUserForTesting(QStringLiteral("u-quiet"), QStringLiteral("Fixture Quiet"), QString());
        selectConversationSettled(client, QStringLiteral("g-quiet"), QStringLiteral("Fixture Quiet Group"), QString());

        QSignalSpy details(&client, &ZaloClient::currentConversationDetailsChanged);
        QSignalSpy status(&client, &ZaloClient::conversationStatusChanged);
        QSignalSpy composer(&client, &ZaloClient::composerStateChanged);
        apply(QStringLiteral("Fixture Quiet Group"), 3);
        QVERIFY(details.count() >= 1);
        QCOMPARE(client.currentConversationMemberCount(), 3);

        details.clear();
        status.clear();
        apply(QStringLiteral("Fixture Quiet Group"), 3);
        QCOMPARE(details.count(), 0);
        QCOMPARE(status.count(), 0);

        apply(QStringLiteral("Fixture Quiet Group"), 4);
        QCOMPARE(details.count(), 1);
        QCOMPARE(status.count(), 1);
        QCOMPARE(client.currentConversationMemberCount(), 4);
        apply(QStringLiteral("Fixture Renamed Group"), 4);
        QCOMPARE(details.count(), 2);
        QCOMPARE(client.currentConversationName(), QStringLiteral("Fixture Renamed Group"));

        selectConversationSettled(client, QStringLiteral("u-quiet"), QStringLiteral("Fixture Quiet"), QString());
        details.clear();
        client.applyAliasesForTesting({{QStringLiteral("u-quiet"), QStringLiteral("Fixture Alias")}});
        QCOMPARE(details.count(), 1);
        QCOMPARE(client.currentConversationName(), QStringLiteral("Fixture Alias"));

        composer.clear();
        client.setFriendsForTesting({QStringLiteral("u-quiet")});
        QCOMPARE(composer.count(), 1);
        client.setFriendsForTesting({QStringLiteral("u-quiet")});
        client.rebuildContactsForTesting();
        QCOMPARE(composer.count(), 1);
        client.setFriendsForTesting({});
        QCOMPARE(composer.count(), 2);
    }

    void testClosedAccountStopsCallsEvenWhenTheNameStays() {
        const QString uid = QStringLiteral("u-closed");
        TestSupport::LoopbackApi api([&uid](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/social/friend/getprofiles"))) return TestSupport::jsonEnvelope(1);
            return TestSupport::jsonEnvelope(0, QJsonObject{{"changed_profiles", QJsonObject{
                {uid, QJsonObject{{"displayName", "Fixture Closed"}, {"avatar", ""}, {"accountStatus", 1}}}}}});
        });
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setLoggedInForTesting(true);
        client.openConversationWithContact(uid, QStringLiteral("Fixture Closed"), QString());
        QTRY_VERIFY(!client.isCacheMergePendingForTesting(uid));
        QVERIFY(client.currentConversationCanCall());
        QSignalSpy details(&client, &ZaloClient::currentConversationDetailsChanged);
        client.resolveUnknownUsersForTesting();
        QTRY_VERIFY_WITH_TIMEOUT(!client.currentConversationCanCall(), 5000);
        QCOMPARE(details.count(), 1);
    }

    void testLargeGroupNamesArriveInTwoSteps() {
        MemberLookupFixture f(250);
        f.hide(QStringLiteral("u-far-120"));
        ZaloClient& client = f.client();
        const QString other = QStringLiteral("g-apart");
        client.setUserForTesting(QStringLiteral("u-near"), QStringLiteral("Fixture Near"), QString());
        client.setLoggedInForTesting(false);
        client.groupMembers(other);
        client.setLoggedInForTesting(true);
        client.applyGroupInfoForTesting(QJsonObject{{other, QJsonObject{{"name", "Fixture Apart"}, {"avt", "https://example.com/apart.jpg"},
            {"totalMember", 2}, {"creatorId", "u-me"}, {"memVerList", QJsonArray{"u-me_0", "u-near_0"}}}}});
        QCOMPARE(client.groupMembers(other).size(), 2);
        QVERIFY(client.groupMembersCachedForTesting(other));

        f.announce();
        QTRY_COMPARE_WITH_TIMEOUT(f.notified(), 2, 5000);
        QCOMPARE(f.asked(), (QList<int>{100, 100, 50}));
        QCOMPARE(f.named(), 249);
        QVERIFY(client.groupMembersCachedForTesting(other));
        QTest::qWait(200);
        QCOMPARE(f.notified(), 2);
        QCOMPARE(f.asked().size(), 3);
    }

    void testFailedMemberBatchKeepsTheNamesAlreadyFetched() {
        {
            MemberLookupFixture f(250);
            f.failFrom(2);
            f.announce();
            QTRY_COMPARE_WITH_TIMEOUT(f.asked().size(), 2, 5000);
            QCOMPARE(f.asked(), (QList<int>{100, 100}));
            QCOMPARE(f.named(), 100);
            QTest::qWait(200);
            QCOMPARE(f.asked().size(), 2);
            QCOMPARE(f.notified(), 1);

            f.failFrom(0);
            f.announce();
            QTRY_COMPARE_WITH_TIMEOUT(f.notified(), 2, 5000);
            QCOMPARE(f.asked(), (QList<int>{100, 100, 100, 50}));
            QCOMPARE(f.named(), 250);
        }
        {
            MemberLookupFixture f(150);
            f.failFrom(1);
            f.announce();
            QTRY_COMPARE_WITH_TIMEOUT(f.asked().size(), 1, 5000);
            QTest::qWait(200);
            QCOMPARE(f.asked().size(), 1);
            QCOMPARE(f.notified(), 0);
        }
    }

    void testLogoutDropsPicturesButKeepsTheNewSignInCode() {
        using Zalos::Core::Platform::QrImageProvider;
        QrImageProvider provider;
        const auto drawn = [&provider](const QString& url) {
            QSize size;
            const QImage image = provider.requestImage(url.mid(QStringLiteral("image://qr/").size()), &size, QSize(120, 120));
            for (int y = 0; y < image.height(); ++y) {
                for (int x = 0; x < image.width(); ++x) {
                    if (image.pixelColor(x, y) != QColor(Qt::white)) return true;
                }
            }
            return false;
        };
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setLoggedInForTesting(true);
        int cleaned = 0;
        client.storage()->setAvatarMemoryCleaner([&cleaned]() { ++cleaned; });
        QImage picture(32, 32, QImage::Format_ARGB32);
        picture.fill(Qt::black);
        const QString accountCode = QrImageProvider::publishImage(picture);
        QVERIFY(drawn(accountCode));

        QrLogin* qr = client.qrLogin();
        connect(qr, &QrLogin::stepChanged, &client, [qr]() {
            if (qr->imageUrl().isEmpty()) qr->showCode(QStringLiteral("https://example.com/code.png"), QStringLiteral("fixture-sign-in"));
        });
        client.logout();
        QCOMPARE(cleaned, 1);
        QVERIFY(!drawn(accountCode));
        QVERIFY(!qr->renderedUrl().isEmpty());
        QVERIFY(drawn(qr->renderedUrl()));
        QrImageProvider::clearRegistry();
    }

    void testDisbandingAGroupKeepsItsSavedMedia() {
        const QString group = QStringLiteral("g-disband");
        const QString url = QStringLiteral("https://f9-zpcloud.zdn.vn/fixture-disband.jpg");
        QTemporaryDir base;
        QTemporaryDir cache;
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            return TestSupport::jsonEnvelope(r.target.contains(QStringLiteral("/api/group/disperse")) ? 0 : 1, QJsonObject{});
        });
        ZaloClient client;
        auto* archive = client.mediaArchive();
        archive->setBaseDirectoryForTesting(base.path());
        archive->setCacheDirectoryForTesting(cache.path());
        archive->setAutoSavePhotos(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.offlineStore()->bindOwner(QStringLiteral("u-me"));
        client.openOfflineCacheForTesting(QStringLiteral("u-me"));
        QVERIFY(archive->isBound());
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setLoggedInForTesting(true);

        ConversationItem chat;
        chat.id = group;
        chat.name = QStringLiteral("Fixture Disband Group");
        chat.isGroup = true;
        chat.lastTs = 1700000000000LL;
        client.conversationModel()->upsertConversation(chat);
        client.offlineStore()->saveConversation(chat);
        client.setGroupForTesting(group, chat.name, QString());

        QVERIFY(QDir().mkpath(cache.path() + QStringLiteral("/avatars")));
        const QByteArray bytes("FIXTURE_PHOTO_BYTES");
        QFile source(cache.path() + QStringLiteral("/avatars/")
                     + QString::fromLatin1(QCryptographicHash::hash(QUrl(url).toEncoded(), QCryptographicHash::Md5).toHex()));
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write(bytes), qint64(bytes.size()));
        source.close();
        MessageItem photo;
        photo.id = QStringLiteral("8801");
        photo.senderId = QStringLiteral("u-peer");
        photo.setMessageType(MessageType::Image);
        photo.setMediaUrl(url);
        photo.setHref(url);
        photo.ts = chat.lastTs;
        QVERIFY(client.offlineStore()->saveMessage(group, photo, QJsonObject{{"msgId", photo.id}}, true));
        archive->enqueueMessage(group, photo);
        QTRY_VERIFY_WITH_TIMEOUT(!archive->localPathForUrl(url).isEmpty(), 5000);
        const QString saved = archive->localPathForUrl(url);
        QCOMPARE(client.offlineStore()->loadMessages(group).size(), 1);

        client.groupAdmin()->disperseGroup(group);
        QTRY_VERIFY_WITH_TIMEOUT(!client.conversationModel()->contains(group), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(client.offlineStore()->loadMessages(group).isEmpty(), 5000);
        QCOMPARE(archive->localPathForUrl(url), saved);
        QFile kept(saved);
        QVERIFY(kept.open(QIODevice::ReadOnly));
        QCOMPARE(kept.readAll(), bytes);
        const auto usage = archive->conversationUsage();
        QVERIFY(std::any_of(usage.cbegin(), usage.cend(), [&group](const auto& row) { return row.convId == group && row.files == 1; }));
    }

    void testGroupMembersCacheIsBoundedByMembers() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        const auto group = [](const QString& prefix, int count) {
            QJsonArray members;
            for (int i = 0; i < count; ++i) members.append(QStringLiteral("%1-%2_0").arg(prefix).arg(i));
            return QJsonObject{{"name", prefix}, {"totalMember", count}, {"creatorId", prefix + "-0"}, {"memVerList", members}};
        };
        client.applyGroupInfoForTesting(QJsonObject{{"g-small", group(QStringLiteral("s"), 3)},
                                                    {"g-large", group(QStringLiteral("l"), 1200)},
                                                    {"g-huge", group(QStringLiteral("h"), 2000)}});
        QCOMPARE(client.groupMembers(QStringLiteral("g-small")).size(), 3);
        QCOMPARE(client.groupMembers(QStringLiteral("g-large")).size(), 1200);
        QCOMPARE(client.groupMembersCacheCountForTesting(), 1);
        QVERIFY(client.groupMembersCachedForTesting(QStringLiteral("g-large")));
        QCOMPARE(client.groupMembers(QStringLiteral("g-huge")).size(), 2000);
        QCOMPARE(client.groupMembersCacheCountForTesting(), 1);
        QVERIFY(client.groupMembersCachedForTesting(QStringLiteral("g-huge")));
    }

    void testGroupMembersCacheKeepsRecentGroups() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-gm-a"), QStringLiteral("Fixture A"), QString());
        client.setUserForTesting(QStringLiteral("u-gm-b"), QStringLiteral("Fixture B"), QString());
        QJsonObject info;
        for (int g = 0; g < 6; ++g) {
            info.insert(QStringLiteral("g-lru-%1").arg(g), QJsonObject{
                {"name", QStringLiteral("Fixture Group %1").arg(g)}, {"totalMember", 3}, {"creatorId", "u-gm-a"},
                {"memVerList", QJsonArray{"u-gm-a_0", "u-gm-b_0", "u-me_0"}}});
        }
        client.applyGroupInfoForTesting(info);
        const QVariantList first = client.groupMembers(QStringLiteral("g-lru-0"));
        QCOMPARE(first.size(), 3);
        QCOMPARE(first.at(0).toMap().value("name").toString(), QStringLiteral("Fixture A"));
        QVERIFY(client.groupMembersCachedForTesting(QStringLiteral("g-lru-0")));
        for (int g = 1; g < 6; ++g) QCOMPARE(client.groupMembers(QStringLiteral("g-lru-%1").arg(g)).size(), 3);
        QCOMPARE(client.groupMembersCacheCountForTesting(), 4);
        QVERIFY(!client.groupMembersCachedForTesting(QStringLiteral("g-lru-0")));
        QVERIFY(!client.groupMembersCachedForTesting(QStringLiteral("g-lru-1")));
        QVERIFY(client.groupMembersCachedForTesting(QStringLiteral("g-lru-5")));
        QCOMPARE(client.groupMembers(QStringLiteral("g-lru-2")).size(), 3);
        QCOMPARE(client.groupMembers(QStringLiteral("g-lru-0")), first);
        QCOMPARE(client.groupMembersCacheCountForTesting(), 4);
        QVERIFY(client.groupMembersCachedForTesting(QStringLiteral("g-lru-0")));
        QVERIFY(client.groupMembersCachedForTesting(QStringLiteral("g-lru-2")));
        QVERIFY(!client.groupMembersCachedForTesting(QStringLiteral("g-lru-3")));
        client.applyGroupInfoForTesting(QJsonObject{{"g-lru-0", QJsonObject{
            {"name", "Fixture Group 0"}, {"totalMember", 2}, {"creatorId", "u-gm-a"},
            {"memVerList", QJsonArray{"u-gm-a_1", "u-me_1"}}}}});
        QCOMPARE(client.groupMembers(QStringLiteral("g-lru-0")).size(), 2);
    }

    void testAliasesAndPicturesReachTheOpenGroup() {
        ZaloClient client;
        const QString group = QStringLiteral("g-open");
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-far"), QStringLiteral("Fixture Far"), QString());
        client.applyGroupInfoForTesting(QJsonObject{{group, QJsonObject{{"name", "Fixture Open Group"}, {"totalMember", 2},
            {"creatorId", "u-far"}, {"memVerList", QJsonArray{"u-far_0", "u-me_0"}}}}});
        selectConversationSettled(client, group, QStringLiteral("Fixture Open Group"), QString());
        const auto ownerName = [&] { return client.groupMembers(group).first().toMap().value(QStringLiteral("name")).toString(); };
        QCOMPARE(ownerName(), QStringLiteral("Fixture Far"));
        client.applyAliasesForTesting({{QStringLiteral("u-far"), QStringLiteral("Fixture Alias")}});
        QCOMPARE(ownerName(), QStringLiteral("Fixture Alias"));
        client.applyAliasesForTesting({});
        QCOMPARE(ownerName(), QStringLiteral("Fixture Far"));

        QSignalSpy details(&client, &ZaloClient::currentConversationDetailsChanged);
        const QVariantList faces{QVariantMap{{"name", "Fixture Far"}, {"avatar", "https://example.com/far.jpg"}}};
        client.conversationModel()->setMemberAvatars(group, faces);
        QCOMPARE(details.count(), 1);
        QCOMPARE(client.groupComposite(group), faces);
        client.conversationModel()->setMemberAvatars(group, faces);
        client.conversationModel()->setMemberAvatars(QStringLiteral("g-other"), faces);
        QCOMPARE(details.count(), 1);
    }

    void testPendingApproveCountShapes() {
        using Zalos::Core::Network::GroupAdmin;
        QCOMPARE(GroupAdmin::pendingApproveCount(QJsonObject{{"time", 1700000000}, {"uids", QJsonArray{"u-pa", "u-pb"}}}), 2);
        QCOMPARE(GroupAdmin::pendingApproveCount(QJsonObject{{"time", 0}, {"uids", QJsonValue::Null}}), 0);
        QCOMPARE(GroupAdmin::pendingApproveCount(QJsonObject{{"totalPending", 4}, {"uids", QJsonArray{"u-pa"}}}), 4);
        QCOMPARE(GroupAdmin::pendingApproveCount(QJsonValue(3)), 3);
        QCOMPARE(GroupAdmin::pendingApproveCount(QJsonValue(-2)), 0);
        QCOMPARE(GroupAdmin::pendingApproveCount(QJsonValue()), 0);
    }

    void testJoinRequestRefreshesPendingCountForAdmins() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/group/pending-mems/list"))) {
                return TestSupport::jsonEnvelope(0, QJsonObject{{"users", QJsonArray{
                    QJsonObject{{"uid", "u-pa"}, {"dpn", "Fixture Pending A"}, {"avatar", ""}},
                    QJsonObject{{"uid", "u-pb"}, {"dpn", "Fixture Pending B"}, {"avatar", ""}}}}});
            }
            if (r.target.contains(QStringLiteral("/api/group/pending-mems/review"))) return TestSupport::jsonEnvelope(0, QJsonObject{});
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.applyGroupInfoForTesting(QJsonObject{
            {"g-pend", QJsonObject{{"name", "Fixture Pending Group"}, {"totalMember", 2}, {"creatorId", "u-me"},
                                   {"memVerList", QJsonArray{"u-me_0", "u-peer_0"}},
                                   {"pendingApprove", QJsonObject{{"time", 1700000000}, {"uids", QJsonArray{"u-pa"}}}}}},
            {"g-memb", QJsonObject{{"name", "Fixture Member Group"}, {"totalMember", 2}, {"creatorId", "u-owner"},
                                   {"memVerList", QJsonArray{"u-owner_0", "u-me_0"}},
                                   {"pendingApprove", QJsonObject{{"time", 1700000000}, {"uids", QJsonArray{"u-pa", "u-pb", "u-pc"}}}}}}});

        client.selectConversation(QStringLiteral("g-memb"), QStringLiteral("Fixture Member Group"), QString());
        QCOMPARE(client.currentGroupPendingCount(), 0);
        QCOMPARE(client.groupAdmin()->pendingCountFor(QStringLiteral("g-memb")), 0);
        client.handleGroupControlForTesting(QStringLiteral("join_request"), QJsonObject{
            {"groupId", "g-memb"}, {"uids", QJsonArray{"u-pd"}}, {"totalPending", 4}, {"time", "1700000001"}});
        QTest::qWait(200);
        QCOMPARE(api.count(QStringLiteral("/api/group/pending-mems/list")), 0);
        QCOMPARE(client.currentGroupPendingCount(), 0);

        client.selectConversation(QStringLiteral("g-pend"), QStringLiteral("Fixture Pending Group"), QString());
        QCOMPARE(client.currentGroupPendingCount(), 1);

        QSignalSpy changed(&client, &ZaloClient::currentGroupPendingCountChanged);
        client.handleGroupControlForTesting(QStringLiteral("join_request"), QJsonObject{
            {"groupId", "g-pend"}, {"uids", QJsonArray{"u-pb"}}, {"totalPending", 9}, {"time", "1700000002"}});
        QTRY_COMPARE_WITH_TIMEOUT(client.currentGroupPendingCount(), 2, 3000);
        QCOMPARE(api.count(QStringLiteral("/api/group/pending-mems/list")), 1);
        QVERIFY(changed.count() >= 1);

        client.groupAdmin()->openManage(QStringLiteral("g-pend"), QStringLiteral("pending"));
        QCOMPARE(client.groupAdmin()->manageFocus(), QStringLiteral("pending"));
        QTRY_VERIFY_WITH_TIMEOUT(client.groupAdmin()->pendingLoaded(), 3000);
        client.groupAdmin()->reviewRequest(QStringLiteral("u-pa"), false);
        QTRY_COMPARE_WITH_TIMEOUT(client.currentGroupPendingCount(), 1, 3000);
        client.groupAdmin()->closeManage();
        QVERIFY(client.groupAdmin()->manageFocus().isEmpty());
    }

    void testLargeGroupListsBuildOnlyVisibleRows() {
        const auto people = [](const QString& prefix, const QString& idKey, const QString& nameKey) {
            QJsonArray out;
            for (int i = 0; i < 200; ++i) {
                out.append(QJsonObject{{idKey, QStringLiteral("%1-%2").arg(prefix).arg(i)},
                                       {nameKey, QStringLiteral("Fixture Person %1").arg(i)}, {"avatar", ""}});
            }
            return out;
        };
        TestSupport::LoopbackApi api([&people](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/group/pending-mems/list"))) {
                return TestSupport::jsonEnvelope(0, QJsonObject{{"users", people(QStringLiteral("u-pend"), QStringLiteral("uid"), QStringLiteral("dpn"))}});
            }
            if (r.target.contains(QStringLiteral("/api/group/pending-mems/review"))) return TestSupport::jsonEnvelope(0, QJsonObject{});
            if (r.target.contains(QStringLiteral("/api/group/blockedmems/list"))) {
                return TestSupport::jsonEnvelope(0, QJsonObject{{"blocked_members", people(QStringLiteral("u-block"), QStringLiteral("id"), QStringLiteral("dName"))}});
            }
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.applyGroupInfoForTesting(QJsonObject{
            {"g-large", QJsonObject{{"name", "Fixture Large Group"}, {"totalMember", 2}, {"creatorId", "u-me"},
                                    {"memVerList", QJsonArray{"u-me_0", "u-peer_0"}}}}});

        QQmlEngine engine;
        prepareEngine(engine);
        engine.rootContext()->setContextProperty(QStringLiteral("ZaloClient"), &client);
        QQmlComponent comp(&engine);
        comp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("GroupManageModal"));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));

        QQuickWindow win;
        win.setWidth(960);
        win.setHeight(640);
        client.groupAdmin()->openManage(QStringLiteral("g-large"));
        std::unique_ptr<QObject> dialog(comp.createWithInitialProperties({{QStringLiteral("parent"), QVariant::fromValue(win.contentItem())}}));
        QVERIFY2(dialog != nullptr, qPrintable(comp.errorString()));
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));

        const auto rowsIn = [](QQuickItem* list) {
            QList<QQuickItem*> rows;
            auto* content = list->property("contentItem").value<QQuickItem*>();
            if (!content) return rows;
            for (QQuickItem* child : content->childItems()) {
                if (child->objectName() == QLatin1String("groupPersonRow")) rows.append(child);
            }
            return rows;
        };
        for (const char* name : {"groupPendingList", "groupBlockedList"}) {
            auto* list = dialog->findChild<QQuickItem*>(QString::fromLatin1(name));
            QVERIFY2(list != nullptr, name);
            QTRY_COMPARE_WITH_TIMEOUT(list->property("count").toInt(), 200, 3000);
            QTRY_VERIFY2(!rowsIn(list).isEmpty(), name);
            QTRY_VERIFY2(list->height() > 0.0 && list->height() <= 320.0, name);
            QTest::qWait(100);
            QVERIFY2(rowsIn(list).size() < 40, qPrintable(QStringLiteral("%1 built %2 rows").arg(QLatin1String(name)).arg(rowsIn(list).size())));
        }

        auto* pending = dialog->findChild<QQuickItem*>(QStringLiteral("groupPendingList"));
        QVERIFY(QMetaObject::invokeMethod(pending, "positionViewAtIndex", Q_ARG(int, 100), Q_ARG(int, 0)));
        QTRY_VERIFY(pending->property("contentY").toReal() > 1000.0);
        const qreal before = pending->property("contentY").toReal();
        client.groupAdmin()->reviewRequest(QStringLiteral("u-pend-102"), true);
        QTRY_COMPARE_WITH_TIMEOUT(pending->property("count").toInt(), 199, 3000);
        QTest::qWait(50);
        QVERIFY2(qAbs(pending->property("contentY").toReal() - before) < 1.0,
                 qPrintable(QStringLiteral("scrolled from %1 to %2").arg(before).arg(pending->property("contentY").toReal())));
    }

    void testMemberCountOpensMembersDetail() {
        Zalos::Core::Platform::UiState ui;
        QSignalSpy requested(&ui, &Zalos::Core::Platform::UiState::conversationInfoSectionRequested);
        ui.openConversationInfoSection(QStringLiteral("members"));
        QVERIFY(ui.showConversationInfo());
        QCOMPARE(ui.pendingInfoSection(), QStringLiteral("members"));
        QVERIFY(requested.count() >= 1);
        QCOMPARE(ui.takeConversationInfoSection(), QStringLiteral("members"));
        QVERIFY(ui.takeConversationInfoSection().isEmpty());

        ui.openConversationInfoSection(QStringLiteral("members"));
        ui.setShowConversationInfo(false);
        QVERIFY(ui.pendingInfoSection().isEmpty());
    }

    void testEveryOverlayIsTrackedAndClosedInOrder() {
        using Zalos::Core::Platform::UiState;
        for (const bool stacked : {false, true}) {
            ZaloClient client;
            UiState* ui = client.ui();
            client.setMyUidForTesting(QStringLiteral("u-modal-owner"));
            QVERIFY(client.offlineStore());
            client.offlineStore()->bindOwner(QStringLiteral("u-modal-owner"));
            client.offlineStore()->clearCache();
            Zalos::Core::Models::ConversationItem group;
            group.id = QStringLiteral("g-modal");
            group.name = QStringLiteral("Fixture Modal Group");
            group.isGroup = true;
            client.conversationModel()->upsertConversation(group);

            struct Step {
                std::function<void()> open;
                std::function<bool()> isOpen;
                std::function<void()> dialogClose;
                QSignalSpy* request;
            };
            QSignalSpy changed(ui, &UiState::modalStateChanged);
            QSignalSpy profileClose(ui, &UiState::profileCloseRequested);
            QSignalSpy pollClose(ui, &UiState::pollCloseRequested);
            const QList<Step> closeOrder{
                {[&] {
                     QImage capture(16, 16, QImage::Format_ARGB32);
                     capture.fill(Qt::white);
                     client.screenshot()->captureFromImageForTesting(capture);
                 },
                 [&] { return client.screenshot()->previewOpen(); }, {}, nullptr},
                {[&] {
                     client.setLoggedInForTesting(true);
                     client.maybeOfferMobileSync();
                     client.setLoggedInForTesting(false);
                 },
                 [&] { return client.showSyncPrompt(); }, {}, nullptr},
                {[&] { ui->setShowShortcutsHelp(true); }, [&] { return ui->showShortcutsHelp(); }, {}, nullptr},
                {[&] { ui->setShowUserProfileModal(true); }, [&] { return ui->showUserProfileModal(); },
                 [&] { client.ui()->setShowUserProfileModal(false); }, &profileClose},
                {[&] { ui->setShowMyDocsProfileModal(true); }, [&] { return ui->showMyDocsProfileModal(); }, {}, nullptr},
                {[&] { client.polls()->openDialog(41, QStringLiteral("g-modal")); }, [&] { return client.polls()->dialogId() > 0; },
                 [&] { client.polls()->closeDialog(); }, &pollClose},
                {[&] { ui->openBankAccounts(); }, [&] { return ui->showBankAccountsModal(); }, {}, nullptr},
                {[&] { ui->setShowBusinessToolsModal(true); }, [&] { return ui->showBusinessToolsModal(); }, {}, nullptr},
                {[&] { client.labels()->setManageOpen(true); }, [&] { return client.labels()->manageOpen(); }, {}, nullptr},
                {[&] { client.groupAdmin()->openJoin(); }, [&] { return client.groupAdmin()->joinOpen(); }, {}, nullptr},
                {[&] { client.groupAdmin()->openManage(QStringLiteral("g-modal")); },
                 [&] { return client.groupAdmin()->manageOpen(); }, {}, nullptr},
                {[&] { ui->openGroupCallPicker(QStringLiteral("g-modal")); },
                 [&] { return !ui->groupCallPickerId().isEmpty(); }, {}, nullptr},
                {[&] { ui->openCreatePollModal(); }, [&] { return ui->showCreatePollModal(); }, {}, nullptr},
                {[&] { ui->setShowForwardModal(true); }, [&] { return ui->showForwardModal(); }, {}, nullptr},
                {[&] { ui->setShowCreateGroupModal(true); }, [&] { return ui->showCreateGroupModal(); }, {}, nullptr},
                {[&] { ui->setShowAddFriendModal(true); }, [&] { return ui->showAddFriendModal(); }, {}, nullptr},
                {[&] { ui->setShowSettingsModal(true); }, [&] { return ui->showSettingsModal(); }, {}, nullptr}};

            const auto openStep = [&](const Step& step) {
                const qsizetype before = changed.count();
                step.open();
                QVERIFY(step.isOpen());
                QVERIFY(changed.count() > before);
                QVERIFY(ui->anyModalOpen());
            };
            const auto closeStep = [&](const Step& step) {
                const qsizetype before = changed.count();
                const qsizetype requested = step.request ? step.request->count() : 0;
                ui->closeTopModal();
                if (step.request) {
                    QCOMPARE(step.request->count(), requested + 1);
                    QVERIFY(step.isOpen());
                    step.dialogClose();
                }
                QVERIFY(!step.isOpen());
                QVERIFY(changed.count() > before);
            };

            QVERIFY(!ui->anyModalOpen());
            if (!stacked) {
                for (const Step& step : closeOrder) {
                    openStep(step);
                    closeStep(step);
                    QVERIFY(!ui->anyModalOpen());
                }
                continue;
            }
            const qsizetype beforeMembers = changed.count();
            ui->setLabelMembers(3);
            QVERIFY(changed.count() > beforeMembers);
            QVERIFY(ui->anyModalOpen());
            for (qsizetype i = closeOrder.size() - 1; i >= 0; --i) openStep(closeOrder.at(i));
            for (qsizetype i = 0; i < closeOrder.size(); ++i) {
                closeStep(closeOrder.at(i));
                for (qsizetype below = i + 1; below < closeOrder.size(); ++below) QVERIFY(closeOrder.at(below).isOpen());
            }
            ui->closeTopModal();
            QCOMPARE(ui->labelMembersId(), 3);
            QVERIFY(ui->anyModalOpen());
            ui->closeLabelMembers();
            QVERIFY(!ui->anyModalOpen());
        }
    }

    void testNicknameChangeRefreshesGroupSender() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(0, QJsonObject{}); });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setUserForTesting(QStringLiteral("u-al-peer"), QStringLiteral("Fixture Old"), QString());
        client.setGroupForTesting(QStringLiteral("g-alias"), QStringLiteral("Fixture Alias Group"), QString());
        emit client.apiClient()->session()->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "71001"}, {"cliMsgId", "71001"}, {"uidFrom", "u-al-peer"}, {"idTo", "g-alias"},
            {"dName", "Fixture Old"}, {"msgType", "webchat"}, {"content", "Fixture group line"},
            {"ts", QString::number(1700000600000LL)}}}, true, false);
        QCOMPARE(client.conversationModel()->conversation(QStringLiteral("g-alias")).senderPrefix, QStringLiteral("Fixture Old: "));

        client.changeFriendAlias(QStringLiteral("u-al-peer"), QStringLiteral("Fixture Alias"));
        QTRY_COMPARE_WITH_TIMEOUT(client.conversationModel()->conversation(QStringLiteral("g-alias")).senderPrefix,
                                  QStringLiteral("Fixture Alias: "), 3000);
        QCOMPARE(api.count(QStringLiteral("/api/alias/update")), 1);
    }

    void testStickerRequestsStayWithinSessionLimit() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("sticker_detail"))) return QByteArray();
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        ZaloSession* session = client.apiClient()->session();
        auto emitStickers = [session](int from, int to) {
            QJsonArray batch;
            for (int id = from; id < to; ++id) {
                batch.append(QJsonObject{
                    {"msgId", QString::number(70100 + id)}, {"cliMsgId", QString::number(70100 + id)},
                    {"uidFrom", "u-stk-peer"}, {"idTo", "u-me"}, {"msgType", "chat.sticker"},
                    {"ts", QString::number(1700000500000LL + id)},
                    {"content", QJsonObject{{"id", 9100 + id}, {"catId", 10}, {"type", 7}}}});
            }
            emit session->messagesReceived(batch, false, false);
        };

        emitStickers(1, 7);
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("sticker_detail")), 4, 3000);
        QTest::qWait(200);
        QCOMPARE(api.count(QStringLiteral("sticker_detail")), 4);

        client.logout();
        QTest::qWait(100);
        api.answerHeld(TestSupport::jsonEnvelope(1));
        QTest::qWait(300);

        client.setLoggedInForTesting(true);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        emitStickers(7, 13);
        QTest::qWait(500);
        QCOMPARE(api.count(QStringLiteral("sticker_detail")), 8);
        QCOMPARE(api.held(), 4);
    }

    void testCompositeLookupDebouncesAndCapsRetries() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(1); });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        const QJsonObject group{{"name", "Fixture Composite"}, {"totalMember", 3}, {"creatorId", "u-me"},
                                {"memVerList", QJsonArray{"u-me_0", "u-c1_0", "u-c2_0"}}};
        for (int i = 0; i < 10; ++i) {
            client.applyGroupInfoForTesting(QJsonObject{{"g-comp", group}});
            QTest::qWait(10);
        }
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/social/group/members")), 1, 3000);
        QTest::qWait(150);
        QCOMPARE(api.count(QStringLiteral("/api/social/group/members")), 1);
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/social/group/members")), 4, 8000);
        QTest::qWait(1500);
        QCOMPARE(api.count(QStringLiteral("/api/social/group/members")), 4);
    }

    void testEscapeClosesLabelMembersDialog() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.labels()->applyServer(QJsonObject{{"version", 1}, {"labelData", QJsonArray{
            QJsonObject{{"id", 1}, {"text", "Fixture A"}, {"color", "#D91B1B"}, {"offset", 0}, {"conversations", QJsonArray{}}}}}});

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();

        client.ui()->setLabelMembers(1);
        QTRY_VERIFY(window->findChild<QObject*>(QStringLiteral("labelMembersDialog")) != nullptr);
        QObject* dialog = window->findChild<QObject*>(QStringLiteral("labelMembersDialog"));
        QTRY_VERIFY(dialog->property("activeFocus").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_COMPARE(client.ui()->labelMembersId(), 0);
    }

    void testConversationMuteOptionsLiveInASubmenu() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);

        QObject* menus = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((menus = window->findChild<QObject*>(QStringLiteral("conversationContextMenus"))) != nullptr, 3000);
        QVERIFY(findVisible(window->contentItem(), QStringLiteral("selectManyRow")) == nullptr);
        QVERIFY(QMetaObject::invokeMethod(menus, "openConvMenu",
            Q_ARG(QString, QStringLiteral("u-peer")), Q_ARG(bool, false), Q_ARG(bool, false), Q_ARG(bool, false),
            Q_ARG(int, 0), Q_ARG(bool, false), Q_ARG(double, 120.0), Q_ARG(double, 120.0)));

        QObject* selectManyRow = findVisible(window->contentItem(), QStringLiteral("selectManyRow"));
        QVERIFY(selectManyRow != nullptr && selectManyRow->property("visible").toBool());
        QObject* parentRow = findVisible(window->contentItem(), QStringLiteral("muteParentRow"));
        QVERIFY(parentRow != nullptr);
        QTRY_VERIFY(parentRow->property("visible").toBool());
        QVERIFY(parentRow->property("hasSubmenu").toBool());
        QVERIFY(window->findChild<QObject*>(QStringLiteral("muteSubMenu")) == nullptr);

        QVERIFY(QMetaObject::invokeMethod(parentRow, "trigger"));
        QObject* subMenu = parentRow->findChild<QObject*>(QStringLiteral("muteSubMenu"));
        QVERIFY(subMenu != nullptr);
        QTRY_VERIFY(subMenu->property("opened").toBool());
        QObject* labelSub = window->findChild<QObject*>(QStringLiteral("labelSubMenu"));
        QVERIFY(labelSub == nullptr || !labelSub->property("visible").toBool());
        auto* content = subMenu->property("contentItem").value<QQuickItem*>();
        QVERIFY(content != nullptr);
        QStringList labels;
        QTRY_COMPARE_WITH_TIMEOUT(([&]() {
            labels.clear();
            for (QQuickItem* child : content->childItems()) {
                const QString label = child->property("label").toString();
                if (child->isVisible() && !label.isEmpty()) labels << label;
            }
            return labels.size();
        }()), 4, 2000);
        QVERIFY2(labels.contains(QStringLiteral("1 giờ")) || labels.contains(QStringLiteral("For 1 hour")), qPrintable(labels.join(u'|')));
    }

    void testConversationInfoViewFlagsFollowRoleAndSettings() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        const auto group = [](const QString& owner, const QJsonArray& admins) {
            return QJsonObject{{"name", "Fixture Flag Group"}, {"totalMember", 3}, {"creatorId", owner}, {"adminIds", admins},
                               {"memVerList", QJsonArray{"u-owner_1", "u-me_2", "u-peer_0"}}};
        };
        client.applyGroupInfoForTesting(QJsonObject{{"g-info-own", group("u-me", QJsonArray{})},
                                                    {"g-info-adm", group("u-owner", QJsonArray{"u-me"})},
                                                    {"g-info-mem", group("u-owner", QJsonArray{})}});

        Zalos::Core::Views::ConversationInfoView view;
        view.setClient(&client);
        view.setActive(true);
        Zalos::Core::Views::InfoActionModel actions;
        const auto cell = [&actions](int row, const char* role) { return actions.index(row).data(actions.roleNames().key(role)); };
        const auto shown = [&] {
            QStringList names;
            for (int row = 0; row < actions.count(); ++row) names << cell(row, "name").toString();
            return names;
        };
        QCOMPARE(view.hasConversation(), false);
        QCOMPARE(shown(), QStringList({"infoMuteAction", "infoPinAction"}));
        QCOMPARE(cell(0, "usable").toBool(), false);
        QCOMPARE(actions.gridColumns(), 2);

        client.selectConversation(QStringLiteral("u-peer"), QStringLiteral("Fixture Peer"), QString());
        QTRY_COMPARE(shown(), QStringList({"infoMuteAction", "infoPinAction", "infoHideRow", "infoBlockAction",
                                           "infoDeleteHistoryAction", "infoReportAction"}));
        QCOMPARE(view.canRename(), true);
        QCOMPARE(cell(0, "usable").toBool(), true);
        QCOMPARE(actions.gridColumns(), 3);

        QSignalSpy resets(&actions, &QAbstractItemModel::modelReset);
        QSignalSpy changes(&actions, &QAbstractItemModel::dataChanged);
        const QString blockCaption = cell(3, "caption").toString();
        QVERIFY(client.blockList()->note(QStringLiteral("u-peer"), true));
        emit client.blockList()->userChanged(QStringLiteral("u-peer"), true);
        QCOMPARE(cell(3, "lit").toBool(), true);
        QVERIFY(cell(3, "caption").toString() != blockCaption);
        QCOMPARE(changes.count(), 1);
        QCOMPARE(changes.first().first().toModelIndex().row(), 3);
        const QString before = cell(0, "caption").toString();
        client.setAppLanguage(client.appLanguage() == QLatin1String("vi") ? QStringLiteral("en") : QStringLiteral("vi"));
        QVERIFY(cell(0, "caption").toString() != before);

        client.selectConversation(QStringLiteral("g-info-own"), QStringLiteral("Fixture Flag Group"), QString());
        QTRY_COMPARE(view.myRole(), QStringLiteral("owner"));
        QCOMPARE(shown(), QStringList({"infoMuteAction", "infoPinAction", "infoHideRow", "infoAddMemberAction", "infoManageGroupAction",
                                       "infoDeleteHistoryAction", "infoDisbandGroupAction", "infoLeaveGroupAction"}));
        QCOMPARE(view.canRename(), true);
        QCOMPARE(actions.gridColumns(), 3);

        client.selectConversation(QStringLiteral("g-info-adm"), QStringLiteral("Fixture Flag Group"), QString());
        QTRY_COMPARE(view.myRole(), QStringLiteral("admin"));
        QCOMPARE(shown(), QStringList({"infoMuteAction", "infoPinAction", "infoHideRow", "infoAddMemberAction", "infoManageGroupAction",
                                       "infoDeleteHistoryAction", "infoLeaveGroupAction"}));

        client.selectConversation(QStringLiteral("g-info-mem"), QStringLiteral("Fixture Flag Group"), QString());
        QTRY_COMPARE(view.myRole(), QStringLiteral("member"));
        QCOMPARE(shown(), QStringList({"infoMuteAction", "infoPinAction", "infoHideRow", "infoDeleteHistoryAction", "infoLeaveGroupAction"}));
        QCOMPARE(view.canRename(), false);
        client.groupAdmin()->rememberSettings(QStringLiteral("g-info-mem"),
                                              QJsonObject{{"blockName", 0}, {"addMemberOnly", 0}});
        QCOMPARE(shown(), QStringList({"infoMuteAction", "infoPinAction", "infoHideRow", "infoAddMemberAction",
                                       "infoDeleteHistoryAction", "infoLeaveGroupAction"}));
        QCOMPARE(view.canRename(), true);

        QSignalSpy ttl(&view, &Zalos::Core::Views::ConversationInfoView::ttlChanged);
        client.handleGroupControlForTesting(QStringLiteral("update_ttl"),
            QJsonObject{{"groupId", "g-info-mem"}, {"sourceId", "u-owner"}, {"ttl", 604800000}});
        QCOMPARE(view.ttlIndex(), 2);
        QCOMPARE(ttl.count(), 1);

        QCOMPARE(cell(2, "icon").toString(), QStringLiteral("eye_off"));
        client.setHiddenThreadsForTesting({QStringLiteral("g-info-mem")});
        QCOMPARE(cell(2, "name").toString(), QStringLiteral("infoHideRow"));
        QCOMPARE(cell(2, "icon").toString(), QStringLiteral("eye"));
        client.setHiddenThreadsForTesting({});
        QCOMPARE(cell(2, "icon").toString(), QStringLiteral("eye_off"));
        QCOMPARE(resets.count(), 0);
    }

    void testConversationInfoViewRefreshesOnlyWhileActive() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        const QString conv = QStringLiteral("g-info-refresh");
        QJsonObject info{{"name", "Fixture Refresh Group"}, {"totalMember", 6}, {"creatorId", "u-me"},
                         {"memVerList", QJsonArray{"u-me_1", "u-a_0", "u-b_0", "u-c_0", "u-d_0", "u-e_0"}}};
        client.applyGroupInfoForTesting(QJsonObject{{conv, info}});
        client.selectConversation(conv, QStringLiteral("Fixture Refresh Group"), QString());
        const auto image = [](const QString& id) {
            MessageItem item;
            item.id = id;
            item.cliMsgId = id;
            item.senderId = QStringLiteral("u-a");
            item.ts = 1710000000000LL + id.toLongLong();
            item.setMessageType(MessageType::Image);
            item.setMediaUrl(QStringLiteral("https://media.example.invalid/%1.jpg").arg(id));
            return item;
        };

        Zalos::Core::Views::ConversationInfoView view;
        QSignalSpy shared(&view, &Zalos::Core::Views::ConversationInfoView::sharedChanged);
        QSignalSpy viewer(&view, &Zalos::Core::Views::ConversationInfoView::viewerRequested);
        view.setClient(&client);
        QCOMPARE(view.membersCount(), 0);
        QCOMPARE(shared.count(), 0);

        view.setActive(true);
        QCOMPARE(view.membersCount(), 6);
        QCOMPARE(view.memberPreview().size(), Zalos::Core::Views::ConversationInfoView::kMemberPreviewLimit);
        QCOMPARE(view.myRole(), QStringLiteral("owner"));

        client.messageModel()->mergeMessages(conv, {image(QStringLiteral("81001"))});
        QTRY_COMPARE(view.sharedMediaCount(), 1);
        view.openViewer(QStringLiteral("81001"));
        QCOMPARE(viewer.count(), 1);
        QCOMPARE(viewer.at(0).at(1).toInt(), 0);
        view.openAvatar();
        QCOMPARE(viewer.count(), 1);

        info.insert("desc", "Fixture description");
        client.applyGroupInfoForTesting(QJsonObject{{conv, info}});
        QCOMPARE(view.groupDesc(), QStringLiteral("Fixture description"));

        view.setDetailSection(QStringLiteral("members"));
        view.setActive(false);
        QVERIFY(view.detailSection().isEmpty());
        QCOMPARE(view.membersCount(), 0);
        QVERIFY(view.myRole().isEmpty());
        shared.clear();
        client.messageModel()->mergeMessages(conv, {image(QStringLiteral("81002"))});
        QTest::qWait(Zalos::Core::Views::ConversationInfoView::kSharedRefreshDelayMs + 200);
        QCOMPARE(shared.count(), 0);
        QCOMPARE(view.sharedMediaCount(), 0);

        view.setActive(true);
        QCOMPARE(view.sharedMediaCount(), 2);
        QCOMPARE(view.mediaPreview()->count(), 2);
        QCOMPARE(view.filePreview()->count(), 0);
        const auto previewCell = [&view](int row, const char* role) {
            auto* preview = view.mediaPreview();
            return preview->data(preview->index(row), preview->roleNames().key(role));
        };
        QCOMPARE(previewCell(0, "msgId").toString(), QStringLiteral("81002"));
        QCOMPARE(previewCell(1, "thumb").toString(), QStringLiteral("https://media.example.invalid/81001.jpg"));
        QCOMPARE(previewCell(0, "isVideo").toBool(), false);
        auto* rows = view.detailModel();
        QCOMPARE(rows->count(), 0);
        client.ui()->openConversationInfoSection(QStringLiteral("media"));
        QCOMPARE(rows->count(), 2);
        QCOMPARE(rows->data(rows->index(0), Zalos::Core::Models::ConversationSharedModel::CategoryRole).toString(), QStringLiteral("media"));
        client.messageModel()->mergeMessages(conv, {image(QStringLiteral("81003"))});
        QTRY_COMPARE(rows->count(), 3);
        QCOMPARE(rows->data(rows->index(0), Zalos::Core::Models::ConversationSharedModel::MsgIdRole).toString(), QStringLiteral("81003"));
        QCOMPARE(rows->data(rows->index(0), Zalos::Core::Models::ConversationSharedModel::UrlRole).toString(),
                 QStringLiteral("https://media.example.invalid/81003.jpg"));
        view.setDetailSection(QStringLiteral("members"));
        QCOMPARE(rows->count(), 6);
        QCOMPARE(rows->data(rows->index(0), Zalos::Core::Models::ConversationSharedModel::CategoryRole).toString(), QStringLiteral("members"));
        client.ui()->openConversationInfoSection(QStringLiteral("files"));
        QCOMPARE(view.detailSection(), QStringLiteral("files"));
        QCOMPARE(view.emptyIcon(), QStringLiteral("file"));
        QVERIFY(!view.sectionTitle().isEmpty() && !view.searchHint().isEmpty());
        QVERIFY(!view.emptyTitle().isEmpty() && !view.emptySubtitle().isEmpty());
        QCOMPARE(rows->count(), 0);
        client.selectConversation(QStringLiteral("u-peer"), QStringLiteral("Fixture Peer"), QString());
        QTRY_VERIFY(view.detailSection().isEmpty());
        QCOMPARE(view.membersCount(), 0);
        QVERIFY(view.groupDesc().isEmpty());
    }

    void testConversationInfoPanelNoOverlapAtHighScales() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.applyGroupInfoForTesting(QJsonObject{{"g-scale", QJsonObject{
            {"name", "Fixture Scale Group"},
            {"totalMember", 3},
            {"creatorId", "u-owner"},
            {"adminIds", QJsonArray{"u-me"}},
            {"memVerList", QJsonArray{"u-owner_1", "u-me_2", "u-peer_0"}}
        }}});
        client.selectConversation(QStringLiteral("g-scale"), QStringLiteral("Fixture Scale Group"), QString());
        QVERIFY(client.currentConversationIsGroup());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 1040, 1000);
        const int origThemeMode = themeMgr.themeMode();
        themeMgr.setThemeMode(0);
        QCOMPARE(themeMgr.borderColor(), themeMgr.popupBorderColor());
        QVERIFY(themeMgr.dividerColor().alpha() <= 0x18);
        themeMgr.setThemeMode(origThemeMode);

        if (!client.ui()->showConversationInfo()) client.ui()->toggleConversationInfo();
        QCOMPARE(client.ui()->showConversationInfo(), true);

        auto sceneRect = [](QQuickItem* item) {
            return QRectF(item->mapToScene(QPointF(0, 0)), QSizeF(item->width(), item->height()));
        };

        QList<QQuickItem*> avatarBoxes;
        QTRY_COMPARE_WITH_TIMEOUT(([&]() {
            avatarBoxes.clear();
            findVisual(window->contentItem(), QStringLiteral("infoAvatarBox"), avatarBoxes);
            return avatarBoxes.size();
        }()), 1, 2000);

        for (const int pct : {100, 125, 150}) {
            themeMgr.setInterfaceScalePercent(pct);
            const qreal expectedAvatarBox = std::round(88.0 * ThemeManager::scaleFactorForPercent(pct));
            QTRY_VERIFY_WITH_TIMEOUT(qAbs(avatarBoxes.first()->width() - expectedAvatarBox) <= 1.5, 2000);
            QTest::qWait(30);

            QCOMPARE(qAbs(avatarBoxes.first()->width() - expectedAvatarBox) <= 1.5, true);
            QCOMPARE(qAbs(avatarBoxes.first()->height() - expectedAvatarBox) <= 1.5, true);

            QList<QQuickItem*> scrolls;
            findVisual(window->contentItem(), QStringLiteral("infoScroll"), scrolls);
            QCOMPARE(scrolls.size(), 1);
            const QRectF panelRect = sceneRect(scrolls.first());

            QList<QQuickItem*> captions;
            findVisual(window->contentItem(), QStringLiteral("quickActionCaption"), captions);
            QVERIFY(captions.size() >= 2);
            QList<QRectF> captionRects;
            captionRects.reserve(captions.size());
            for (QQuickItem* cap : std::as_const(captions)) {
                const QRectF r = sceneRect(cap);
                QVERIFY2(r.left() >= panelRect.left() + 4.0 && r.right() <= panelRect.right() - 4.0,
                         qPrintable(QStringLiteral("scale=%1 caption '%2' [%3, %4] outside panel [%5, %6]")
                                    .arg(pct).arg(cap->property("text").toString())
                                    .arg(r.left()).arg(r.right()).arg(panelRect.left()).arg(panelRect.right())));
                captionRects.append(r);
            }
            std::sort(captionRects.begin(), captionRects.end(), [](const QRectF& a, const QRectF& b) {
                if (qAbs(a.top() - b.top()) > 1.0) return a.top() < b.top();
                return a.left() < b.left();
            });
            for (int i = 0; i + 1 < captionRects.size(); ++i) {
                if (qAbs(captionRects.at(i).top() - captionRects.at(i + 1).top()) > 1.0) continue;
                QVERIFY2(captionRects.at(i).right() <= captionRects.at(i + 1).left() + 0.5,
                         qPrintable(QStringLiteral("scale=%1 quickActionCaption[%2] right=%3 > [%4] left=%5")
                                    .arg(pct).arg(i).arg(captionRects.at(i).right())
                                    .arg(i + 1).arg(captionRects.at(i + 1).left())));
            }

            QList<QQuickItem*> circles;
            findVisual(window->contentItem(), QStringLiteral("quickActionCircle"), circles);
            QVERIFY(circles.size() >= 2);
            QList<QRectF> circleRects;
            circleRects.reserve(circles.size());
            for (QQuickItem* circle : std::as_const(circles)) circleRects.append(sceneRect(circle));
            std::sort(circleRects.begin(), circleRects.end(), [](const QRectF& a, const QRectF& b) {
                if (qAbs(a.top() - b.top()) > 1.0) return a.top() < b.top();
                return a.left() < b.left();
            });
            for (int i = 0; i + 1 < circleRects.size(); ++i) {
                if (qAbs(circleRects.at(i).top() - circleRects.at(i + 1).top()) > 1.0) continue;
                QVERIFY2(circleRects.at(i).right() < circleRects.at(i + 1).left(),
                         qPrintable(QStringLiteral("scale=%1 quickActionCircle[%2] right=%3 >= [%4] left=%5")
                                    .arg(pct).arg(i).arg(circleRects.at(i).right())
                                    .arg(i + 1).arg(circleRects.at(i + 1).left())));
            }

            QList<QQuickItem*> memberRows;
            QList<QQuickItem*> memberAvatars;
            QTRY_COMPARE_WITH_TIMEOUT(([&]() {
                memberRows.clear();
                findVisual(window->contentItem(), QStringLiteral("infoMemberRow"), memberRows);
                return memberRows.size();
            }()), 3, 2000);
            findVisual(window->contentItem(), QStringLiteral("personAvatar"), memberAvatars);
            QCOMPARE(memberAvatars.size(), 3);

            QList<QRectF> rowRects;
            QList<QRectF> avatarRects;
            for (QQuickItem* row : std::as_const(memberRows)) rowRects.append(sceneRect(row));
            for (QQuickItem* av : std::as_const(memberAvatars)) avatarRects.append(sceneRect(av));
            std::sort(rowRects.begin(), rowRects.end(), [](const QRectF& a, const QRectF& b) {
                return a.top() < b.top();
            });
            std::sort(avatarRects.begin(), avatarRects.end(), [](const QRectF& a, const QRectF& b) {
                return a.top() < b.top();
            });

            for (int i = 0; i < rowRects.size(); ++i) {
                QVERIFY2(rowRects.at(i).height() >= avatarRects.at(i).height() - 0.5,
                         qPrintable(QStringLiteral("scale=%1 infoMemberRow[%2] height=%3 < avatar=%4")
                                    .arg(pct).arg(i).arg(rowRects.at(i).height()).arg(avatarRects.at(i).height())));
            }
            for (int i = 0; i + 1 < avatarRects.size(); ++i) {
                QVERIFY2(avatarRects.at(i).bottom() <= avatarRects.at(i + 1).top() + 0.5,
                         qPrintable(QStringLiteral("scale=%1 infoMemberAvatar[%2] bottom=%3 > [%4] top=%5")
                                    .arg(pct).arg(i).arg(avatarRects.at(i).bottom())
                                    .arg(i + 1).arg(avatarRects.at(i + 1).top())));
            }
        }

        themeMgr.setInterfaceScalePercent(100);
        if (client.ui()->showConversationInfo()) client.ui()->toggleConversationInfo();
    }

    void testGroupInfoPanelLongRosterScreenshot() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QJsonArray memVer;
        for (int i = 0; i < 14; ++i) memVer.append(QStringLiteral("u-m%1_0").arg(i, 2, 10, QLatin1Char('0')));
        memVer.append(QStringLiteral("u-me_2"));
        client.applyGroupInfoForTesting(QJsonObject{{"g-long", QJsonObject{
            {"name", "Fixture Long Roster Group"},
            {"totalMember", 15},
            {"creatorId", "u-m00"},
            {"adminIds", QJsonArray{"u-me"}},
            {"memVerList", memVer}
        }}});
        client.selectConversation(QStringLiteral("g-long"), QStringLiteral("Fixture Long Roster Group"), QString());
        QVERIFY(client.currentConversationIsGroup());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 1040, 1000);
        if (!client.ui()->showConversationInfo()) client.ui()->toggleConversationInfo();
        QTest::qWait(300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/test_group_info_long_roster.png"));
        auto* scroll = window->findChild<QQuickItem*>("infoScroll");
        QVERIFY(scroll != nullptr);
        auto* flick = scroll->property("contentItem").value<QQuickItem*>();
        QVERIFY(flick != nullptr);
        flick->setProperty("contentY", 520);
        QTest::qWait(300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/test_group_info_long_roster_scrolled.png"));
        flick->setProperty("contentY", 1400);
        QTest::qWait(300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/test_group_info_long_roster_bottom.png"));
        if (client.ui()->showConversationInfo()) client.ui()->toggleConversationInfo();
    }

    void testClientConnectsOnlyExistingServices() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("invalid nullptr parameter")));
        ZaloClient client;
        QVERIFY(client.notificationCenter() != nullptr);
    }

    void testNotificationCenterFollowsReminders() {
        const QJsonObject reminder{{"id", "rem-new"}, {"creatorId", "u-peer"},
            {"startTime", double(QDateTime::currentMSecsSinceEpoch() + 86400000)}, {"params", QJsonObject{{"title", "Fixture reminder"}}}};
        bool added = false;
        int listed = 0;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("listReminder"))) {
                ++listed;
                return TestSupport::jsonEnvelope(0, added ? QJsonArray{reminder} : QJsonArray{});
            }
            return TestSupport::jsonEnvelope(0, QJsonArray{});
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.applyGroupInfoForTesting(QJsonObject{{"g-reminders", QJsonObject{{"name", "Fixture Group"}, {"totalMember", 2},
            {"creatorId", "u-peer"}, {"memVerList", QJsonArray{"u-peer_0", "u-me_0"}}}}});
        client.selectConversation(QStringLiteral("g-reminders"), QStringLiteral("Fixture Group"), QString());
        QTRY_VERIFY_WITH_TIMEOUT(listed > 0, 3000);
        QTest::qWait(400);
        auto* center = client.notificationCenter();
        QCOMPARE(center->count(), 0);

        added = true;
        client.reminderBoard()->load();
        QTRY_COMPARE_WITH_TIMEOUT(center->count(), 1, 3000);
        QCOMPARE(center->unseenCount(), 1);

        added = false;
        client.reminderBoard()->load();
        QTRY_COMPARE_WITH_TIMEOUT(center->count(), 0, 3000);
    }

    void testReminderDetailAndFlatInfoSections() {
        const double due = double(QDateTime(QDate(2024, 3, 5), QTime(12, 0)).toMSecsSinceEpoch());
        const QJsonObject reminder{{"id", "rem-1"}, {"creatorId", "u-m00"}, {"emoji", QStringLiteral("⏰")}, {"startTime", due},
            {"params", QJsonObject{{"title", "Fixture reminder with a long title that wraps over several lines inside the narrow dialog card"}}},
            {"responseMem", QJsonObject{{"acceptMember", 12}, {"rejectMember", 0}, {"myResp", 0}}}};
        QJsonArray joined;
        for (int i = 0; i < 12; ++i) joined.append(QStringLiteral("u-m%1").arg(i, 2, 10, QLatin1Char('0')));
        TestSupport::LoopbackApi api([reminder, joined](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("listResponseEvent")))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"acceptMember", joined}, {"rejectMember", QJsonArray{}}});
            if (r.target.contains(QStringLiteral("getReminder"))) return TestSupport::jsonEnvelope(0, reminder);
            if (r.target.contains(QStringLiteral("listReminder"))) return TestSupport::jsonEnvelope(0, QJsonArray{reminder});
            return TestSupport::jsonEnvelope(0, QJsonArray{});
        });
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        QJsonArray memVer;
        for (int i = 0; i < 14; ++i) memVer.append(QStringLiteral("u-m%1_0").arg(i, 2, 10, QLatin1Char('0')));
        memVer.append(QStringLiteral("u-me_2"));
        client.applyGroupInfoForTesting(QJsonObject{{"g-flat", QJsonObject{
            {"name", "Fixture Flat Group"}, {"totalMember", 15}, {"creatorId", "u-m00"},
            {"adminIds", QJsonArray{"u-me"}}, {"memVerList", memVer}}}});
        const QString conv = QStringLiteral("g-flat");
        client.selectConversation(conv, QStringLiteral("Fixture Flat Group"), QString());
        QTRY_COMPARE_WITH_TIMEOUT(client.reminderBoard()->items().size(), 1, 3000);
        QVector<MessageItem> items;
        for (int i = 0; i < 9; ++i) {
            MessageItem item;
            item.id = QString::number(73000 + i);
            item.cliMsgId = item.id;
            item.senderId = QStringLiteral("u-m01");
            item.ts = QDateTime(QDate(2024, i < 4 ? 2 : 3, 10 + i), QTime(9, 30)).toMSecsSinceEpoch();
            if (i % 3 == 0) {
                item.setMessageType(MessageType::File);
                item.text = QStringLiteral("fixture-report-%1.pdf").arg(i);
                item.setHref(QStringLiteral("https://files.example.invalid/%1.pdf").arg(i));
                item.setFileSize(48000 + i);
            } else if (i % 3 == 1) {
                item.setMessageType(MessageType::Image);
                item.setMediaUrl(QStringLiteral("https://media.example.invalid/%1.jpg").arg(i));
            } else {
                item.setMessageType(i == 8 ? MessageType::Text : MessageType::Link);
                item.setHref(i == 8 ? QString() : QStringLiteral("https://link.example.invalid/page/%1").arg(i));
                item.text = QStringLiteral("Fixture first line\nsecond line\nhttps://link.example.invalid/page/%1").arg(i);
            }
            items.append(item);
        }
        client.messageModel()->mergeMessages(conv, items);

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 1040, 1000);
        if (!client.ui()->showConversationInfo()) client.ui()->toggleConversationInfo();
        TestSupport::waitForUiSettled(window, 400);
        QList<QQuickItem*> links;
        QTRY_VERIFY((links.clear(), findVisual(window->contentItem(), QStringLiteral("infoLinkPreview"), links), !links.isEmpty()));
        int labels = 0;
        for (QQuickItem* row : std::as_const(links)) {
            const auto* tile = qobject_cast<Zalos::Core::Paint::TileItem*>(row);
            QVERIFY(tile != nullptr);
            ++labels;
            const QRectF drawn = tile->layoutParts().text;
            QVERIFY(!tile->text().isEmpty() && !tile->text().contains(QLatin1Char('\n')));
            QVERIFY(drawn.height() > 0.0 && drawn.height() <= row->height());
            QVERIFY(drawn.width() > 0.0 && drawn.right() <= row->width());
        }
        QCOMPARE(labels, links.size());
        for (QQuickItem* up = links.first()->parentItem(); up; up = up->parentItem()) {
            if (!up->property("contentY").isValid()) continue;
            up->setProperty("contentY", links.first()->mapToItem(up->property("contentItem").value<QQuickItem*>(), QPointF()).y() - 200);
            break;
        }
        TestSupport::waitForUiSettled(window, 400);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_info_panel_links.png"));
        for (const char* section : {"reminders", "members", "media", "files", "links"}) {
            client.ui()->openConversationInfoSection(QString::fromLatin1(section));
            TestSupport::waitForUiSettled(window, 400);
            QVERIFY(window->findChild<QQuickItem*>(QStringLiteral("infoDetailBack")) != nullptr);
            for (const auto& [owner, name] : {std::pair{"files", "infoFileRow"}, std::pair{"links", "infoLinkRow"}}) {
                QList<QQuickItem*> rows;
                findVisual(window->contentItem(), QString::fromLatin1(name), rows);
                QCOMPARE(rows.size(), qstrcmp(owner, section) == 0 ? 3 : 0);
            }
            window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_info_detail_%1.png").arg(QString::fromLatin1(section)));
        }

        client.reminderBoard()->openDetail(QStringLiteral("rem-1"));
        QObject* dialog = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((dialog = window->findChild<QObject*>(QStringLiteral("reminderDetailDialog"))) != nullptr
                                 && dialog->property("opened").toBool(), 3000);
        auto* content = dialog->property("contentItem").value<QQuickItem*>();
        QVERIFY(content != nullptr);
        const auto item = [window](const char* name) { return window->findChild<QQuickItem*>(QString::fromLatin1(name)); };
        QTRY_VERIFY_WITH_TIMEOUT(item("reminderMore") != nullptr && item("reminderMore")->isVisible(), 3000);
        TestSupport::waitForUiSettled(window, 400);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_reminder_detail.png"));
        auto* accept = item("reminderAccept");
        auto* reject = item("reminderReject");
        QVERIFY(accept != nullptr && reject != nullptr);
        QVERIFY(qAbs(accept->width() - reject->width()) <= 1.0);
        auto* emoji = item("reminderDetailEmoji");
        auto* title = item("reminderDetailTitle");
        QVERIFY(emoji != nullptr && title != nullptr);
        QVERIFY(title->height() > emoji->height());
        QVERIFY(qAbs(emoji->mapToItem(content, QPointF()).y() - title->mapToItem(content, QPointF()).y()) <= 4.0);
        QCOMPARE(dialog->property("visiblePeople").toInt(), 7);
        QCOMPARE(dialog->property("acceptedShown").toInt(), 7);
        QCOMPARE(dialog->property("hiddenPeople").toInt(), 5);
        QVERIFY(!item("reminderPeople")->property("overflowing").toBool());
        dialog->setProperty("peopleExpanded", true);
        TestSupport::waitForUiSettled(window, 200);
        QCOMPARE(dialog->property("acceptedShown").toInt(), 12);
        QVERIFY(item("reminderPeople")->property("overflowing").toBool());
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_reminder_detail_all.png"));
        dialog->setProperty("peopleExpanded", false);
        for (const char* name : {"reminderEdit", "reminderDelete"}) QVERIFY(item(name) != nullptr);
        window->resize(360, 480);
        TestSupport::waitForUiSettled(window, 400);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_reminder_detail_small.png"));
        QVERIFY(dialog->property("height").toDouble() <= 480.0);
        QVERIFY(dialog->property("visiblePeople").toInt() >= 3);
        client.reminderBoard()->closeDetail();
        if (client.ui()->showConversationInfo()) client.ui()->toggleConversationInfo();
    }

    void testPollDialogFitsContent() {
        const auto option = [](int id, const char* text, const QJsonArray& voters) {
            return QJsonObject{{"option_id", id}, {"content", text}, {"votes", voters.size()}, {"voted", false}, {"voters", voters}};
        };
        const QJsonObject poll{{"poll_id", 9901}, {"question", "Fixture poll question"}, {"creator", "u-a"}, {"num_vote", 3},
                               {"options", QJsonArray{option(1, "Option A", {"u-a", "u-b"}), option(2, "Option B", {"u-c"})}}};
        QJsonObject closedPoll = poll;
        closedPoll["poll_id"] = 9902;
        closedPoll["closed"] = true;
        bool serveClosed = false;
        TestSupport::LoopbackApi api([poll, closedPoll, &serveClosed](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/poll/detail"))) return TestSupport::jsonEnvelope(0, serveClosed ? closedPoll : poll);
            return TestSupport::jsonEnvelope(0, QJsonArray{});
        });
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setGroupForTesting(QStringLiteral("g-poll-fit"), QStringLiteral("Fixture Poll Group"), QString());
        client.selectConversation(QStringLiteral("g-poll-fit"), QStringLiteral("Fixture Poll Group"), QString());
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        for (const bool voters : {false, true}) {
            client.polls()->openDialog(9901, QStringLiteral("g-poll-fit"), voters);
            QQuickItem* card = nullptr;
            QTRY_VERIFY_WITH_TIMEOUT((card = window->findChild<QQuickItem*>(QStringLiteral("pollVoteCard"))) != nullptr, 3000);
            QTRY_VERIFY_WITH_TIMEOUT(client.polls()->object(9901)->property("loaded").toBool(), 3000);
            TestSupport::waitForUiSettled(window, 400);
            window->grabWindow().save(voters ? QStringLiteral(ZALOS_BUILD_DIR "/ui_poll_voters.png") : QStringLiteral(ZALOS_BUILD_DIR "/ui_poll_dialog.png"));
            QVERIFY2(card->height() > 150 && card->height() < 460, qPrintable(QString::number(card->height())));
            if (!voters) {
                auto* actions = window->findChild<QQuickItem*>(QStringLiteral("pollActions"));
                QVERIFY(actions != nullptr && actions->isVisible());
                auto* share = window->findChild<QQuickItem*>(QStringLiteral("pollShareButton"));
                QVERIFY(share != nullptr && share->isVisible());
                QVERIFY(share->mapToItem(card, QPointF()).y() < 50);
                QVERIFY(qAbs(actions->mapToItem(card, QPointF(actions->width() / 2, 0)).x() - card->width() / 2) <= 1.5);
                QList<QQuickItem*> rows;
                findVisual(window->contentItem(), QStringLiteral("pollDialogOption"), rows);
                QCOMPARE(rows.size(), 2);
                QCOMPARE(rows.at(0)->property("text").toString(), QStringLiteral("Option A"));
                QCOMPARE(rows.at(0)->height(), qRound(42.0 * themeMgr.uiScale()));
                for (const int picked : {0, 1}) {
                    const QPointF middle(rows.at(picked)->width() / 2.0, rows.at(picked)->height() / 2.0);
                    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, rows.at(picked)->mapToScene(middle).toPoint());
                    QTRY_VERIFY(rows.at(picked)->property("checked").toBool());
                    QVERIFY(!rows.at(1 - picked)->property("checked").toBool());
                }
            }
            auto* openBadge = window->findChild<QQuickItem*>(QStringLiteral("modalTitleBadge"));
            QVERIFY(openBadge != nullptr && !openBadge->isVisible());
            client.polls()->closeDialog();
            QTest::qWait(100);
        }
        serveClosed = true;
        client.polls()->openDialog(9902, QStringLiteral("g-poll-fit"));
        QTRY_VERIFY_WITH_TIMEOUT(client.polls()->object(9902)->property("loaded").toBool(), 3000);
        QCOMPARE(client.polls()->object(9902)->property("lockReason").toString(), QStringLiteral("closed"));
        QQuickItem* badge = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((badge = window->findChild<QQuickItem*>(QStringLiteral("modalTitleBadge"))) != nullptr && badge->isVisible(), 3000);
        TestSupport::waitForUiSettled(window, 400);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_poll_closed.png"));
        client.polls()->closeDialog();
        QTest::qWait(100);
    }

    void testPollOptionRowMarksResultsAndClicks() {
        using Zalos::Core::Paint::PollOptionItem;
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        ZaloClient client;
        ThemeManager themeMgr;
        const auto restore = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        themeMgr.setInterfaceScalePercent(100);
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.setData(R"(
import QtQuick
import Zalos
Item {
    id: page
    width: 400; height: 400
    property var log: []
    function note(what) { log = log.concat([what]); }
    MouseArea { anchors.fill: parent; onClicked: page.note("behind") }
    ZPollOptionRow { objectName: "card"; x: 10; y: 10; width: 300; compact: true; text: "Alpha"; checked: true
        showResult: true; weight: 0.5; votes: 3; onClicked: page.note("card") }
    ZPollOptionRow { objectName: "radio"; x: 10; y: 80; width: 300; mark: ZPollOptionRow.Radio; text: "Beta"
        showResult: true; weight: 0.4; votes: 2; percent: 40; onClicked: page.note("radio") }
    ZPollOptionRow { id: fresh; objectName: "added"; x: 10; y: 160; width: 300; added: true; mark: ZPollOptionRow.CheckBox; text: "Gamma"
        trailingWidth: 40; onClicked: page.note("added")
        ZIconButton { objectName: "remove"; anchors.right: fresh.right; anchors.rightMargin: 6; anchors.verticalCenter: fresh.verticalCenter
            width: 26; height: 26; iconName: "close"; onClicked: page.note("remove") } }
    ZPollOptionRow { objectName: "locked"; x: 10; y: 240; width: 300; enabled: false; text: "Delta"; onClicked: page.note("locked") }
}
)", QUrl(QStringLiteral("qrc:/qt/qml/Zalos/src/qml/PollOptionRows.qml")));
        std::unique_ptr<QObject> object(comp.create());
        QVERIFY2(object, qPrintable(comp.errorString()));
        auto* root = qobject_cast<QQuickItem*>(object.get());
        QQuickWindow window;
        window.resize(400, 400);
        root->setParentItem(window.contentItem());
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        const auto item = [root](const char* name) { return root->findChild<QQuickItem*>(QLatin1String(name)); };
        const auto row = [&item](const char* name) { return qobject_cast<PollOptionItem*>(item(name)); };
        const auto clicked = [&](const char* name, const QPointF& point) {
            root->setProperty("log", QVariantList());
            QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, item(name)->mapToScene(point).toPoint());
            return root->property("log").toStringList().join(QLatin1Char('|'));
        };

        QCOMPARE(row("card")->height(), qRound(36.0 * themeMgr.uiScale()));
        for (const char* name : {"radio", "added", "locked"}) QCOMPARE(row(name)->height(), qRound(42.0 * themeMgr.uiScale()));
        QCOMPARE(row("card")->resultText(), QStringLiteral("3"));
        QCOMPARE(row("radio")->resultText(), QStringLiteral("2 · 40%"));

        QCOMPARE(clicked("card", QPointF(150, 18)), QStringLiteral("card"));
        QCOMPARE(clicked("radio", QPointF(150, 21)), QStringLiteral("radio"));
        QCOMPARE(clicked("radio", row("radio")->layoutParts().mark.center()), QStringLiteral("radio"));
        QCOMPARE(clicked("added", QPointF(150, 21)), QStringLiteral("behind"));
        QCOMPARE(clicked("added", row("added")->layoutParts().mark.center()), QStringLiteral("added"));
        QCOMPARE(clicked("remove", QPointF(13, 13)), QStringLiteral("remove"));
        QCOMPARE(clicked("locked", QPointF(150, 21)), QStringLiteral("behind"));
        QVERIFY(row("added")->activeFocusOnTab());
        QVERIFY(!row("radio")->activeFocusOnTab());
        QVERIFY(!row("card")->activeFocusOnTab());
        root->setProperty("log", QVariantList());
        row("added")->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(&window, Qt::Key_Space);
        QCOMPARE(root->property("log").toStringList(), QStringList{QStringLiteral("added")});

        PollOptionItem* card = row("card");
        const auto shownFaces = [card] {
            QList<QQuickItem*> faces;
            findVisual(card, QStringLiteral("pollVoterAvatar"), faces);
            return faces.size();
        };
        QCOMPARE(card->findChildren<Zalos::Core::Paint::AvatarItem*>().size(), 0);
        card->setFaces({QVariantMap{{"name", "Fixture A"}, {"avatar", QString()}}, QVariantMap{{"name", "Fixture B"}, {"avatar", QString()}}});
        QCOMPARE(shownFaces(), 2);
        const PollOptionItem::Parts full = card->layoutParts();
        const qreal pad = qRound(10.0 * themeMgr.uiScale());
        QCOMPARE(full.faces.width(), qreal(qRound(34.0 * themeMgr.uiScale())));
        QCOMPARE(full.result.right(), 300.0 - pad);
        QVERIFY(full.text.left() == pad && full.text.right() < full.mark.left());
        QVERIFY(full.mark.right() < full.faces.left() && full.faces.right() < full.result.left());
        card->setAnonymous(true);
        QCOMPARE(shownFaces(), 0);
        QVERIFY(card->layoutParts().faces.isEmpty() && !card->layoutParts().result.isEmpty());

        const auto barDrawn = [&] {
            TestSupport::waitForUiSettled(&window, 300);
            const QImage shot = window.grabWindow();
            const qreal ratio = shot.width() / qreal(window.width());
            return shot.pixel((QPointF(150, 42) * ratio).toPoint()) != shot.pixel((QPointF(170, 42) * ratio).toPoint());
        };
        QVERIFY(barDrawn());
        card->setShowResult(false);
        QVERIFY(!barDrawn());
        QVERIFY(card->layoutParts().result.isEmpty());
        QCOMPARE(card->layoutParts().mark.right(), 300.0 - pad);
        card->setChecked(false);
        QCOMPARE(card->layoutParts().text.right(), 300.0 - pad);

        themeMgr.setInterfaceScalePercent(140);
        QTRY_COMPARE(card->height(), 54.0);
        QCOMPARE(row("radio")->height(), 63.0);
        QCOMPARE(row("radio")->layoutParts().mark.width(), 36.0);
    }

    void testCreatePollSwitchRowsToggleOnce() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setGroupForTesting(QStringLiteral("g-poll-new"), QStringLiteral("Fixture Poll Group"), QString());
        client.selectConversation(QStringLiteral("g-poll-new"), QStringLiteral("Fixture Poll Group"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 860));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        client.ui()->openCreatePollModal();

        const auto shown = [window](const char* name) { return findVisible(window->contentItem(), QLatin1String(name)); };
        QTRY_VERIFY(shown("pollPinRow") != nullptr);
        TestSupport::waitForUiSettled(window, 300);
        const auto checked = [&shown](const char* name) { return shown(name)->property("checked").toBool(); };
        const auto clickLabel = [&](const char* name) {
            QQuickItem* row = shown(name);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, row->mapToScene(QPointF(40, row->height() / 2.0)).toPoint());
        };
        const auto clickSwitch = [&](const char* name) {
            QQuickItem* toggle = nullptr;
            const QList<QQuickItem*> parts = shown(name)->childItems();
            for (QQuickItem* part : parts) {
                if (part->inherits("Zalos::Core::Paint::ToggleItem")) toggle = part;
            }
            QVERIFY(toggle != nullptr);
            const QPointF middle(toggle->width() / 2.0, toggle->height() / 2.0);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, toggle->mapToScene(middle).toPoint());
        };

        QSignalSpy pinToggles(shown("pollPinRow"), SIGNAL(toggled(bool)));
        QVERIFY(pinToggles.isValid());
        QVERIFY(!checked("pollPinRow"));
        clickSwitch("pollPinRow");
        QCOMPARE(pinToggles.count(), 1);
        QVERIFY(checked("pollPinRow"));
        clickLabel("pollPinRow");
        QCOMPARE(pinToggles.count(), 2);
        QVERIFY(!checked("pollPinRow"));

        QSignalSpy addToggles(shown("pollAddOptionRow"), SIGNAL(toggled(bool)));
        QVERIFY(addToggles.isValid());
        QVERIFY(checked("pollAddOptionRow"));
        clickLabel("pollHideResultsRow");
        QVERIFY(checked("pollHideResultsRow"));
        QVERIFY(!shown("pollAddOptionRow")->isEnabled());
        QVERIFY(!checked("pollAddOptionRow"));
        clickSwitch("pollAddOptionRow");
        clickLabel("pollAddOptionRow");
        QCOMPARE(addToggles.count(), 0);
        clickSwitch("pollHideResultsRow");
        QVERIFY(!checked("pollHideResultsRow"));
        QVERIFY(checked("pollAddOptionRow"));

        QQuickItem* deadline = shown("pollDeadlineBox");
        QVERIFY(deadline != nullptr);
        QCOMPARE(shown("pollPinRow")->height(), qRound(42.0 * themeMgr.uiScale()));
        client.ui()->closeCreatePollModal();
    }

    void testMutualGroupsFitAtScales() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QVariantList groups;
        for (int i = 0; i < 9; ++i) {
            groups.append(QVariantMap{{"id", QStringLiteral("g-mut%1").arg(i)},
                                      {"name", QStringLiteral("Fixture Mutual %1").arg(i)},
                                      {"avatar", QString()},
                                      {"memberCount", 10}});
        }
        client.viewProfile(QStringLiteral("u-mutual"));
        client.profile()->setRelatedGroupsForTesting(groups);

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 1040, 1000);

        QQuickItem* box = nullptr;
        QQuickItem* list = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT(([&]() {
            QList<QQuickItem*> boxes;
            QList<QQuickItem*> lists;
            findVisual(window->contentItem(), QStringLiteral("mutualGroupsBox"), boxes);
            findVisual(window->contentItem(), QStringLiteral("mutualGroupsList"), lists);
            if (boxes.size() == 1 && lists.size() == 1) {
                box = boxes.first();
                list = lists.first();
            }
            return list != nullptr;
        }()), 2000);

        for (const int pct : {100, 125, 150}) {
            themeMgr.setInterfaceScalePercent(pct);
            QTest::qWait(60);
            const qreal rowH = std::round(36.0 * ThemeManager::scaleFactorForPercent(pct));
            const qreal gap = std::round(4.0 * ThemeManager::scaleFactorForPercent(pct));

            for (const bool expanded : {false, true}) {
                box->setProperty("mutualExpanded", expanded);
                QTest::qWait(60);
                const int expectedRows = box->property(expanded ? "expandedRows" : "collapsedRows").toInt();
                QVERIFY(expectedRows >= 1 && expectedRows <= (expanded ? 5 : 3));
                if (pct == 100 && !expanded) QCOMPARE(expectedRows, 3);
                const qreal expectedHeight = expectedRows * rowH + (expectedRows - 1) * gap;
                QVERIFY2(qAbs(list->height() - expectedHeight) <= 1.5,
                         qPrintable(QStringLiteral("scale=%1 expanded=%2 list height %3 != %4")
                                    .arg(pct).arg(expanded).arg(list->height()).arg(expectedHeight)));

                QList<QQuickItem*> rows;
                findVisual(window->contentItem(), QStringLiteral("mutualGroupRow"), rows);
                QVERIFY2(rows.size() >= expectedRows,
                         qPrintable(QStringLiteral("scale=%1 expanded=%2 only %3 rows").arg(pct).arg(expanded).arg(rows.size())));
                for (QQuickItem* row : std::as_const(rows)) {
                    const qreal top = row->mapToItem(list, QPointF(0, 0)).y();
                    if (top >= list->height() - 0.5) continue;
                    QVERIFY2(top + row->height() <= list->height() + 0.5,
                             qPrintable(QStringLiteral("scale=%1 expanded=%2 row bottom %3 > list %4")
                                        .arg(pct).arg(expanded).arg(top + row->height()).arg(list->height())));
                }
            }
        }

        box->setProperty("mutualExpanded", false);
        client.profile()->setRelatedGroupsForTesting(QVariantList());
        client.ui()->setShowUserProfileModal(false);
        themeMgr.setInterfaceScalePercent(100);
    }

    void testFriendRequestNotificationsAndContactsUi() {
        QJsonArray items;
        TestSupport::LoopbackApi api([&items](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/friend/recommendsv2/list"))) {
                return TestSupport::jsonEnvelope(0, QJsonObject{{QStringLiteral("recommItems"), items}});
            }
            return TestSupport::jsonEnvelope(0, QJsonObject{});
        });

        ZaloClient client;
        ThemeManager themeMgr;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        QSettings().remove(QStringLiteral("friendRequests/seen/u-me"));
        client.settings()->setNotifyFriendRequests(true);

        QSignalSpy arrivedSpy(&client, &ZaloClient::friendRequestArrived);
        QSignalSpy openedSpy(&client, &ZaloClient::friendRequestsOpened);

        items = QJsonArray{
            QJsonObject{
                {QStringLiteral("recommType"), 2},
                {QStringLiteral("dataInfo"), QJsonObject{
                    {QStringLiteral("userId"), QStringLiteral("u-seed")},
                    {QStringLiteral("displayName"), QStringLiteral("Fixture Seed")},
                    {QStringLiteral("recommType"), 2},
                    {QStringLiteral("recommInfo"), QJsonObject{{QStringLiteral("message"), QStringLiteral("Xin chào")}}}
                }}
            }
        };
        client.friendRequests()->refresh();
        QTRY_COMPARE_WITH_TIMEOUT(client.contactModel()->inviteCount(), 1, 3000);
        QCOMPARE(arrivedSpy.count(), 0);
        QCOMPARE(client.friendRequests()->unreadCount(), 1);
        client.friendRequests()->markSeen();
        QCOMPARE(client.friendRequests()->unreadCount(), 0);
        QCOMPARE(client.contactModel()->inviteCount(), 1);

        items.append(QJsonObject{
            {QStringLiteral("recommType"), 2},
            {QStringLiteral("dataInfo"), QJsonObject{
                {QStringLiteral("userId"), QStringLiteral("u-req")},
                {QStringLiteral("displayName"), QStringLiteral("Fixture Requester")},
                {QStringLiteral("recommType"), 2},
                {QStringLiteral("recommInfo"), QJsonObject{{QStringLiteral("message"), QStringLiteral("Kết bạn nhé")}}}
            }}
        });
        client.friendRequests()->refresh();
        QTRY_COMPARE_WITH_TIMEOUT(arrivedSpy.count(), 1, 3000);
        QCOMPARE(client.contactModel()->inviteCount(), 2);
        QCOMPARE(client.friendRequests()->unreadCount(), 1);
        QCOMPARE(arrivedSpy.last().at(0).toString(), QStringLiteral("u-req"));
        QCOMPARE(arrivedSpy.last().at(1).toString(), QStringLiteral("Fixture Requester"));

        client.triggerNotificationActionForTesting(QStringLiteral("friend_request:u-req"), QStringLiteral("default"), QString());
        QCOMPARE(client.currentNavigationTab(), QStringLiteral("contacts"));
        QCOMPARE(client.contactModel()->activeCategory(), QStringLiteral("invites"));
        QCOMPARE(openedSpy.count(), 1);
        QCOMPARE(client.friendRequests()->unreadCount(), 0);
        QCOMPARE(client.contactModel()->inviteCount(), 2);

        QQmlEngine engine;
        prepareEngine(engine);
        engine.rootContext()->setContextProperty(QStringLiteral("ZaloClient"), &client);
        QQmlComponent comp(&engine);
        comp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("ContactsView"));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
        std::unique_ptr<QObject> viewObj(comp.create());
        auto* viewItem = qobject_cast<QQuickItem*>(viewObj.get());
        QVERIFY(viewItem != nullptr);
        viewItem->setWidth(720);
        viewItem->setHeight(600);
        auto* contactsList = viewItem->findChild<QQuickItem*>(QStringLiteral("contactsList"));
        QVERIFY(contactsList != nullptr);
        QCOMPARE(contactsList->property("section").value<QObject*>()->property("property").toString(), QStringLiteral("name"));
        auto* catBadge = itemNamed(viewItem, QStringLiteral("catBadge_invites"));
        auto* catCount = itemNamed(viewItem, QStringLiteral("catCountText_invites"));
        QVERIFY(catBadge != nullptr && catCount != nullptr);
        QVERIFY(!catBadge->isVisible());
        QVERIFY(catCount->isVisible());
        QCOMPARE(catCount->property("text").toString(), QStringLiteral("2"));
        auto* receivedTab = itemNamed(viewItem, QStringLiteral("inviteSubTab_received"));
        QVERIFY(receivedTab != nullptr);
        QVERIFY(receivedTab->property("text").toString().endsWith(QStringLiteral(" (2)")));
        QSettings().remove(QStringLiteral("friendRequests/seen/u-me"));
    }

    void testContactsCategorySwitchDoesNotCrash() {
        ZaloClient client;
        client.setLoggedInForTesting(true);

        QVector<Zalos::Core::Models::ContactItem> baseContacts;
        for (int i = 0; i < 30; ++i) {
            Zalos::Core::Models::ContactItem c;
            c.id = QStringLiteral("u-f-%1").arg(i);
            c.name = QString(QChar('A' + (i % 26))) + QStringLiteral(" Friend %1").arg(i);
            c.category = QStringLiteral("friends");
            baseContacts.append(c);
        }
        for (int i = 0; i < 10; ++i) {
            Zalos::Core::Models::ContactItem c;
            c.id = QStringLiteral("g-c-%1").arg(i);
            c.name = QStringLiteral("Group %1").arg(i);
            c.isGroup = true;
            c.memberCount = 5;
            c.category = QStringLiteral("groups");
            baseContacts.append(c);
        }
        client.contactModel()->setContacts(baseContacts);
        client.contactModel()->setCategoryFilter(QStringLiteral("friends"));

        QQmlEngine engine;
        prepareEngine(engine);
        engine.rootContext()->setContextProperty(QStringLiteral("ZaloClient"), &client);

        QQmlComponent comp(&engine);
        comp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("ContactsView"));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));

        QQuickWindow win;
        win.setWidth(960);
        win.setHeight(640);
        std::unique_ptr<QObject> viewObj(comp.create());
        auto* viewItem = qobject_cast<QQuickItem*>(viewObj.get());
        QVERIFY(viewItem != nullptr);
        viewItem->setParentItem(win.contentItem());
        viewItem->setWidth(win.width());
        viewItem->setHeight(win.height());
        QObject::connect(&win, &QQuickWindow::widthChanged, viewItem, [viewItem](int w) { viewItem->setWidth(w); });
        QObject::connect(&win, &QQuickWindow::heightChanged, viewItem, [viewItem](int h) { viewItem->setHeight(h); });

        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        QCoreApplication::processEvents();

        auto findVisual = [](QQuickItem* root, const QString& name) -> QQuickItem* {
            std::function<QQuickItem*(QQuickItem*)> walk = [&](QQuickItem* item) -> QQuickItem* {
                if (!item) return nullptr;
                if (item->objectName() == name) return item;
                for (QQuickItem* child : item->childItems()) {
                    if (auto* found = walk(child)) return found;
                }
                return nullptr;
            };
            return walk(root);
        };
        auto clickItem = [&](const QString& name) {
            QQuickItem* item = findVisual(viewItem, name);
            QVERIFY2(item != nullptr, qPrintable(QStringLiteral("Missing item %1").arg(name)));
            QVERIFY2(item->isVisible(), qPrintable(QStringLiteral("Hidden item %1").arg(name)));
            const QPoint pt = item->mapToScene(QPointF(item->width() * 0.5, item->height() * 0.5)).toPoint();
            QTest::mouseClick(&win, Qt::LeftButton, Qt::NoModifier, pt);
            QCoreApplication::processEvents();
        };

        auto* contactsList = findVisual(viewItem, QStringLiteral("contactsList"));
        QVERIFY(contactsList != nullptr);
        contactsList->setProperty("contentY", 400.0);
        QTest::qWait(50);
        contactsList->setProperty("contentY", 0.0);
        QTest::qWait(50);

        clickItem(QStringLiteral("contactCategory_invites"));
        QCOMPARE(client.contactModel()->activeCategory(), QStringLiteral("invites"));

        QVector<Zalos::Core::Models::ContactItem> withInvites = baseContacts;
        for (int i = 0; i < 5; ++i) {
            Zalos::Core::Models::ContactItem c;
            c.id = QStringLiteral("u-inv-%1").arg(i);
            c.name = QString(QChar('A' + i)) + QStringLiteral(" Inviter %1").arg(i);
            c.category = QStringLiteral("invites");
            c.subtitle = QStringLiteral("Xin chào");
            withInvites.append(c);
        }
        client.contactModel()->setContacts(withInvites);

        clickItem(QStringLiteral("contactCategory_friends"));
        QCOMPARE(client.contactModel()->activeCategory(), QStringLiteral("friends"));
        contactsList->setProperty("contentY", 400.0);
        QTest::qWait(50);
        contactsList->setProperty("contentY", 0.0);
        QTest::qWait(50);

        clickItem(QStringLiteral("contactCategory_invites"));
        QCOMPARE(client.contactModel()->activeCategory(), QStringLiteral("invites"));

        clickItem(QStringLiteral("contactCategory_groups"));
        clickItem(QStringLiteral("contactCategory_invites"));
        clickItem(QStringLiteral("contactCategory_friends"));
        clickItem(QStringLiteral("contactCategory_invites"));

        for (const QString& tab : {QStringLiteral("sent"), QStringLiteral("group_invites"),
                                   QStringLiteral("recommended"), QStringLiteral("received")}) {
            clickItem(QStringLiteral("inviteSubTab_") + tab);
        }

        win.resize(480, 640);
        QCoreApplication::processEvents();
        QTest::qWait(50);
        clickItem(QStringLiteral("contactCategoryChip_friends"));
        clickItem(QStringLiteral("contactCategoryChip_invites"));
        QCOMPARE(client.contactModel()->activeCategory(), QStringLiteral("invites"));

        QCOMPARE(contactsList->property("section").value<QObject*>()->property("property").toString(),
                 QStringLiteral("name"));

        auto* contentItem = contactsList->property("contentItem").value<QQuickItem*>();
        QVERIFY(contentItem != nullptr);
        auto* subTabsBar = findVisual(viewItem, QStringLiteral("inviteSubTabsBar"));
        QVERIFY(subTabsBar != nullptr);
        QTest::qWait(100);
        const qreal barBottom = subTabsBar->mapToScene(QPointF(0, subTabsBar->height())).y();

        std::function<void(QQuickItem*)> checkChildren = [&](QQuickItem* item) {
            if (!item) return;
            if (item->objectName() == QLatin1String("contactSectionHeader")) {
                QVERIFY(!item->isVisible());
                QCOMPARE(item->height(), 0.0);
                QVERIFY(item->property("text").toString().isEmpty());
            } else if (item->objectName() == QLatin1String("contactListRow") && item->isVisible()) {
                const qreal rowTop = item->mapToScene(QPointF(0, 0)).y();
                QVERIFY2(rowTop >= barBottom - 1.0,
                         qPrintable(QStringLiteral("Invite row top %1 overlaps subTabsBar bottom %2").arg(rowTop).arg(barBottom)));
            }
            for (QQuickItem* child : item->childItems()) checkChildren(child);
        };
        checkChildren(contentItem);
    }

    void testBankAccountDraftReadsHintsAndRejectsDuplicates() {
        using Zalos::Core::Network::BankAccounts;
        using Zalos::Core::Network::BankDirectory;
        BankDirectory directory;
        BankAccounts accounts(Zalos::Core::Network::ServiceHooks{}, &directory);
        Zalos::Core::Views::BankAccountDraft draft;
        draft.setAccounts(&accounts);
        draft.setDirectory(&directory);

        draft.prefill(QStringLiteral("ACB 9489627\nFIXTURE HOLDER"));
        QVERIFY(draft.hintFound() && !draft.hintMissed());
        QCOMPARE(draft.pasteText(), QStringLiteral("ACB 9489627 FIXTURE HOLDER"));
        QCOMPARE(draft.bin(), 970416);
        QCOMPARE(draft.number(), QStringLiteral("9489627"));
        QCOMPARE(draft.holder(), QStringLiteral("FIXTURE HOLDER"));
        QVERIFY(draft.canSave() && !draft.editing());

        accounts.setAccountsForTesting({QVariantMap{
            {QStringLiteral("accountId"), 7},
            {QStringLiteral("bin"), 970416},
            {QStringLiteral("bankName"), QStringLiteral("ACB")},
            {QStringLiteral("numAccBank"), QStringLiteral("948 9627")},
            {QStringLiteral("nameAccBank"), QStringLiteral("FIXTURE HOLDER")}}});
        QVERIFY(draft.duplicate());
        QVERIFY(!draft.canSave() && !draft.submit());
        draft.setNumber(QStringLiteral("94896"));
        QVERIFY(!draft.duplicate() && !draft.canSave());
        QCOMPARE(draft.qrBin(), 0);
        draft.setNumber(QStringLiteral("94896271"));
        QVERIFY(draft.canSave());
        draft.setNumber(QString(20, QLatin1Char('1')));
        QVERIFY(!draft.canSave());

        draft.edit(accounts.list()->at(0));
        QVERIFY(draft.editing() && !draft.duplicate() && draft.canSave());
        QVERIFY(!draft.hintFound() && !draft.hintMissed());

        draft.clear();
        draft.setBankQuery(QStringLiteral("ACB"));
        QCOMPARE(draft.bankQuery(), QStringLiteral("ACB"));
        QCOMPARE(draft.bin(), 0);
        draft.setBankQuery(QStringLiteral("ACB 9489627"));
        QCOMPARE(draft.bankQuery(), QString());
        QCOMPARE(draft.bin(), 970416);

        draft.clear();
        draft.setPasteText(QStringLiteral("Fixture Late 4455667788"));
        QVERIFY(draft.hintMissed());
        QCOMPARE(draft.number(), QString());
        directory.setBanks(QJsonArray{QJsonObject{{"bin", 999999}, {"short_name", "Fixture Late"}}});
        QVERIFY(draft.hintFound());
        QCOMPARE(draft.bin(), 999999);
        QCOMPARE(draft.number(), QStringLiteral("4455667788"));
        draft.setNumber(QStringLiteral("4455667799"));
        directory.setBanks(QJsonArray{QJsonObject{{"bin", 999999}, {"short_name", "Fixture Late"}}});
        QCOMPARE(draft.number(), QStringLiteral("4455667799"));
    }

    void testContactsSearchFollowsWindowWidth() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        const auto contact = [](const QString& id, const QString& name, const QString& category) {
            Zalos::Core::Models::ContactItem c;
            c.id = id;
            c.name = name;
            c.category = category;
            c.isGroup = category == QLatin1String("groups");
            return c;
        };
        client.contactModel()->setContacts({
            contact(QStringLiteral("u-one"), QStringLiteral("Fixture Alpha"), QStringLiteral("friends")),
            contact(QStringLiteral("u-two"), QStringLiteral("Fixture Beta"), QStringLiteral("friends")),
            contact(QStringLiteral("g-one"), QStringLiteral("Fixture Group"), QStringLiteral("groups")),
        });
        client.contactModel()->setCategoryFilter(QStringLiteral("friends"));

        QQmlEngine engine;
        prepareEngine(engine);
        engine.rootContext()->setContextProperty(QStringLiteral("ZaloClient"), &client);
        QQmlComponent comp(&engine);
        comp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("ContactsView"));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));

        QQuickWindow win;
        win.resize(960, 640);
        std::unique_ptr<QObject> viewObj(comp.create());
        auto* viewItem = qobject_cast<QQuickItem*>(viewObj.get());
        QVERIFY(viewItem != nullptr);
        viewItem->setParentItem(win.contentItem());
        viewItem->setSize(QSizeF(960, 640));
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));

        std::function<QQuickItem*(QQuickItem*, const QString&)> findShown = [&](QQuickItem* item, const QString& name) -> QQuickItem* {
            if (!item || !item->isVisible()) return nullptr;
            if (item->objectName() == name) return item;
            for (QQuickItem* child : item->childItems()) {
                if (auto* found = findShown(child, name)) return found;
            }
            return nullptr;
        };
        const QString wide = QStringLiteral("contactsSearch");
        const QString narrow = QStringLiteral("contactsCompactSearch");

        QQuickItem* field = findShown(viewItem, wide);
        QVERIFY(field != nullptr);
        QVERIFY(findShown(viewItem, narrow) == nullptr);
        field->setProperty("text", QStringLiteral("Beta"));
        QTRY_COMPARE_WITH_TIMEOUT(client.contactModel()->searchQuery(), QStringLiteral("Beta"), 2000);
        QCOMPARE(client.contactModel()->count(), 1);

        viewItem->setSize(QSizeF(480, 640));
        QTRY_VERIFY_WITH_TIMEOUT((field = findShown(viewItem, narrow)) != nullptr, 2000);
        QVERIFY(findShown(viewItem, wide) == nullptr);
        QCOMPARE(field->property("text").toString(), QStringLiteral("Beta"));
        QTRY_VERIFY_WITH_TIMEOUT(field->width() > 300.0, 2000);
        field->setProperty("text", QString());
        QCOMPARE(client.contactModel()->searchQuery(), QString());
        QCOMPARE(client.contactModel()->count(), 2);

        client.contactModel()->setCategoryFilter(QStringLiteral("groups"));
        QVERIFY(findShown(viewItem, narrow) != nullptr);
        client.contactModel()->setCategoryFilter(QStringLiteral("invites"));
        QVERIFY(findShown(viewItem, narrow) != nullptr);
        QVERIFY(findShown(viewItem, QStringLiteral("inviteSubTabsBar")) != nullptr);
        viewItem->setProperty("invitesTab", QStringLiteral("sent"));
        QVERIFY(findShown(viewItem, narrow) == nullptr);

        client.contactModel()->setCategoryFilter(QStringLiteral("friends"));
        field = findShown(viewItem, narrow);
        QVERIFY(field != nullptr);
        field->setProperty("text", QStringLiteral("Alpha"));
        QTRY_COMPARE_WITH_TIMEOUT(client.contactModel()->searchQuery(), QStringLiteral("Alpha"), 2000);
        viewItem->setSize(QSizeF(960, 640));
        QTRY_VERIFY_WITH_TIMEOUT((field = findShown(viewItem, wide)) != nullptr, 2000);
        QCOMPARE(field->property("text").toString(), QStringLiteral("Alpha"));
    }

    void testFriendRecommendationRowOpensProfile() {
        ZaloClient client;
        const auto person = [](const char* uid, const char* name, bool sent) {
            return QJsonObject{{"dataInfo", QJsonObject{{"userId", uid}, {"displayName", name}, {"isSeenFriendReq", sent},
                                                         {"recommInfo", QJsonObject{{"message", "Fixture reason"}}}}}};
        };
        const QJsonObject reply{{"recommItems", QJsonArray{person("u-rec", "Fixture Suggested", false), person("u-sent", "Fixture Asked", true)}}};
        TestSupport::LoopbackApi api([&reply](const auto& request) {
            return request.target.contains(QStringLiteral("recommendsv2")) ? TestSupport::jsonEnvelope(0, reply) : TestSupport::jsonEnvelope(0);
        });
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setLoggedInForTesting(true);
        client.friendRequests()->refreshRecommendations();
        QTRY_COMPARE(client.friendRequests()->recommendations().size(), 2);

        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("ContactsView"));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
        QQuickWindow win;
        win.resize(960, 640);
        std::unique_ptr<QObject> view(comp.create());
        auto* item = qobject_cast<QQuickItem*>(view.get());
        QVERIFY(item != nullptr);
        item->setParentItem(win.contentItem());
        item->setSize(win.size());
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        client.contactModel()->setCategoryFilter(QStringLiteral("invites"));
        item->setProperty("invitesTab", QStringLiteral("recommended"));

        QList<QQuickItem*> rows;
        QTRY_VERIFY(([&]() {
            rows.clear();
            findVisual(item, QStringLiteral("friendRecommendationRow"), rows);
            return rows.size() == 2;
        }()));
        TestSupport::waitForUiSettled(&win, 300);
        win.grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_friend_recommendations.png"));
        const auto clickAt = [&win](QQuickItem* target, qreal x) {
            QTest::mouseClick(&win, Qt::LeftButton, Qt::NoModifier, target->mapToScene(QPointF(x, target->height() / 2)).toPoint());
        };
        for (QQuickItem* row : std::as_const(rows)) {
            for (const qreal x : {42.0, row->width() / 2}) {
                clickAt(row, x);
                QVERIFY(client.ui()->showUserProfileModal());
                client.ui()->setShowUserProfileModal(false);
            }
        }
        QList<QQuickItem*> buttons;
        findVisual(rows.first(), QStringLiteral("friendRecommendationAdd"), buttons);
        QCOMPARE(buttons.size(), 1);
        clickAt(buttons.first(), buttons.first()->width() / 2);
        QVERIFY(!client.ui()->showUserProfileModal());
    }

    void testRemovedFriendRecommendationStaysGone() {
        const auto person = [](const QString& uid, int type) {
            return QJsonObject{{"recommItemType", 1},
                               {"dataInfo", QJsonObject{{"userId", uid}, {"displayName", QStringLiteral("Fixture ") + uid},
                                                        {"recommSrc", 4}, {"recommType", type}}}};
        };
        const QByteArray people = TestSupport::jsonEnvelope(0, QJsonObject{
            {"recommItems", QJsonArray{person(QStringLiteral("u-one"), 1), person(QStringLiteral("u-two"), 1), person(QStringLiteral("u-asks"), 2)}}});
        QByteArray removal;
        bool holdList = false;
        QList<QJsonObject> sent;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("recommendsv2/remove"))) return removal;
            if (r.target.contains(QStringLiteral("recommendsv2/list"))) return holdList ? QByteArray() : people;
            return TestSupport::jsonEnvelope(0);
        });
        ZaloClient client;
        client.setAppLanguage("vi");
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.apiClient()->session()->setApiPostObserverForTesting([&sent](const QString& target, const QJsonObject& params) {
            if (target.contains(QStringLiteral("recommendsv2/remove"))) sent.append(params);
        });
        client.setLoggedInForTesting(true);
        FriendRequests* requests = client.friendRequests();
        const auto shown = [requests, &client]() {
            QStringList ids;
            for (const QVariant& row : requests->recommendations()) ids.append(row.toMap().value(QStringLiteral("id")).toString());
            if (client.social()->friendRecommendations()->count() != ids.size()) return QStringLiteral("views differ");
            return ids.join(QLatin1Char(' '));
        };
        const auto reload = [requests]() {
            requests->refreshRecommendations();
            return QTest::qWaitFor([requests]() { return !requests->recommendationsLoading(); }, 3000);
        };
        QVERIFY(reload());
        QCOMPARE(shown(), QStringLiteral("u-one u-two"));

        QSignalSpy notices(&client, &ZaloClient::notice);
        requests->removeRecommendation(QStringLiteral("u-unknown"));
        requests->removeRecommendation(QStringLiteral("u-one"));
        QCOMPARE(shown(), QStringLiteral("u-two"));
        requests->removeRecommendation(QStringLiteral("u-one"));
        requests->removeRecommendation(QStringLiteral("u-two"));
        QCOMPARE(shown(), QStringLiteral("u-two"));
        QTRY_COMPARE_WITH_TIMEOUT(api.held(), 1, 3000);
        QVERIFY(reload());
        QCOMPARE(shown(), QStringLiteral("u-two"));
        QCOMPARE(sent.size(), 1);
        QVERIFY(sent.first() == (QJsonObject{{"uid", "u-one"}, {"src", 4}, {"type", 1}}));
        QCOMPARE(notices.count(), 0);

        api.answerHeld(TestSupport::jsonEnvelope(1));
        QTRY_COMPARE_WITH_TIMEOUT(shown(), QStringLiteral("u-one u-two"), 3000);
        QCOMPARE(notices.count(), 1);
        QVERIFY(notices.first().first().toString().startsWith(QStringLiteral("Không xóa được gợi ý kết bạn: ")));

        QTest::qWait(450);
        holdList = true;
        requests->refreshRecommendations();
        QTRY_COMPARE_WITH_TIMEOUT(api.held(), 1, 3000);
        removal = TestSupport::jsonEnvelope(0);
        requests->removeRecommendation(QStringLiteral("u-one"));
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("recommendsv2/remove")), 2, 3000);
        QTest::qWait(100);
        QCOMPARE(shown(), QStringLiteral("u-two"));
        api.answerHeld(people);
        QTRY_VERIFY_WITH_TIMEOUT(!requests->recommendationsLoading(), 3000);
        QCOMPARE(shown(), QStringLiteral("u-two"));
        holdList = false;
        QVERIFY(reload());
        QCOMPARE(shown(), QStringLiteral("u-two"));

        QTest::qWait(450);
        removal = QByteArray();
        requests->removeRecommendation(QStringLiteral("u-two"));
        QTRY_COMPARE_WITH_TIMEOUT(api.held(), 1, 3000);
        requests->reset();
        api.answerHeld(TestSupport::jsonEnvelope(1));
        QTest::qWait(100);
        QCOMPARE(shown(), QString());
        QCOMPARE(notices.count(), 1);
        client.apiClient()->session()->setApiPostObserverForTesting({});
    }

    void testFriendRecommendationRemoveButtonKeepsThePlace() {
        QJsonArray items;
        for (int i = 0; i < 30; ++i) {
            items.append(QJsonObject{{"dataInfo", QJsonObject{{"userId", QStringLiteral("u-%1").arg(i)}, {"displayName", QStringLiteral("Fixture Person %1").arg(i)},
                                                              {"recommSrc", 4}, {"recommType", 1}}}});
        }
        TestSupport::LoopbackApi api([&items](const TestSupport::LoopbackApi::Request& r) {
            return r.target.contains(QStringLiteral("recommendsv2/list")) ? TestSupport::jsonEnvelope(0, QJsonObject{{"recommItems", items}})
                                                                          : TestSupport::jsonEnvelope(0);
        });
        ZaloClient client;
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setLoggedInForTesting(true);
        client.friendRequests()->refreshRecommendations();
        QTRY_COMPARE(client.friendRequests()->recommendations().size(), 30);

        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("ContactsView"));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
        QQuickWindow win;
        win.resize(960, 640);
        std::unique_ptr<QObject> view(comp.create());
        auto* item = qobject_cast<QQuickItem*>(view.get());
        QVERIFY(item != nullptr);
        item->setParentItem(win.contentItem());
        item->setSize(win.size());
        win.show();
        QVERIFY(QTest::qWaitForWindowActive(&win));
        client.contactModel()->setCategoryFilter(QStringLiteral("invites"));
        item->setProperty("invitesTab", QStringLiteral("recommended"));

        auto* list = item->findChild<QQuickItem*>(QStringLiteral("friendRecommendationList"));
        QVERIFY(list != nullptr);
        QTRY_COMPARE(list->property("count").toInt(), 30);
        TestSupport::waitForUiSettled(&win, 300);
        QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex", Q_ARG(int, 10), Q_ARG(int, 0)));
        TestSupport::waitForUiSettled(&win, 300);
        const auto rowAt = [list](int index) {
            QQuickItem* row = nullptr;
            QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem*, row), Q_ARG(int, index));
            return row;
        };
        const auto uidAt = [&rowAt](int index) {
            QQuickItem* row = rowAt(index);
            return row ? row->property("uid").toString() : QString();
        };
        const qreal place = list->property("contentY").toReal();
        QVERIFY(place > 300.0);
        QCOMPARE(uidAt(12), QStringLiteral("u-12"));
        QQuickItem* button = itemNamed(rowAt(12), QStringLiteral("friendRecommendationRemove"));
        QVERIFY(button != nullptr);
        QTest::mouseDClick(&win, Qt::LeftButton, Qt::NoModifier,
                           button->mapToScene(QPointF(button->width() / 2, button->height() / 2)).toPoint());
        QTRY_COMPARE(list->property("count").toInt(), 29);
        QTRY_COMPARE(uidAt(12), QStringLiteral("u-13"));
        QTRY_COMPARE(api.count(QStringLiteral("recommendsv2/remove")), 1);
        QVERIFY(!client.ui()->showUserProfileModal());
        QVERIFY(qAbs(list->property("contentY").toReal() - place) < 1.0);

        QTest::qWait(450);
        button = itemNamed(rowAt(12), QStringLiteral("friendRecommendationRemove"));
        QVERIFY(button != nullptr);
        button->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(&win, Qt::Key_Space);
        QTRY_COMPARE(list->property("count").toInt(), 28);
        QTRY_COMPARE(uidAt(12), QStringLiteral("u-14"));

        win.resize(360, 640);
        item->setSize(QSizeF(360, 640));
        TestSupport::waitForUiSettled(&win, 500);
        auto* row = qobject_cast<PersonRowItem*>(rowAt(12));
        QVERIFY(row != nullptr);
        button = itemNamed(row, QStringLiteral("friendRecommendationRemove"));
        QVERIFY(button != nullptr);
        const QRectF spot = button->mapRectToItem(item, QRectF(0, 0, button->width(), button->height()));
        QVERIFY(spot.left() > 0.0 && spot.right() <= item->width());
        QVERIFY2(row->layoutParts().title.width() >= 60.0, qPrintable(QString::number(row->layoutParts().title.width())));
        win.grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_friend_recommendations_narrow.png"));
    }

    void testContactRowInviteAndShareActions() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        const auto contact = [](const QString& id, const QString& name, const QString& category) {
            Zalos::Core::Models::ContactItem c;
            c.id = id;
            c.name = name;
            c.category = category;
            c.isGroup = category == QLatin1String("groups");
            c.memberCount = c.isGroup ? 5 : 0;
            return c;
        };
        client.contactModel()->setContacts({
            contact(QStringLiteral("u-friend"), QStringLiteral("Fixture Friend With A Longer Name"), QStringLiteral("friends")),
            contact(QStringLiteral("u-stranger"), QStringLiteral("Fixture Stranger"), QStringLiteral("strangers")),
            contact(QStringLiteral("u-oa"), QStringLiteral("Fixture Official"), QStringLiteral("oa")),
            contact(QStringLiteral("u-deleted"), QStringLiteral("Fixture Deleted"), QStringLiteral("deleted")),
            contact(QStringLiteral("g-one"), QStringLiteral("Fixture Group"), QStringLiteral("groups")),
        });

        QQmlEngine engine;
        prepareEngine(engine);
        engine.rootContext()->setContextProperty(QStringLiteral("ZaloClient"), &client);
        QQmlComponent comp(&engine);
        comp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("ContactsView"));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));

        QQuickWindow win;
        win.resize(960, 640);
        std::unique_ptr<QObject> viewObj(comp.create());
        auto* viewItem = qobject_cast<QQuickItem*>(viewObj.get());
        QVERIFY(viewItem != nullptr);
        viewItem->setParentItem(win.contentItem());
        viewItem->setSize(win.size());
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));

        std::function<QQuickItem*(QQuickItem*, const QString&)> findShown = [&](QQuickItem* item, const QString& name) -> QQuickItem* {
            if (!item || !item->isVisible()) return nullptr;
            if (item->objectName() == name) return item;
            for (QQuickItem* child : item->childItems()) {
                if (auto* found = findShown(child, name)) return found;
            }
            return nullptr;
        };
        const auto centerOf = [](QQuickItem* item) {
            return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
        };
        const auto hoverRow = [&](const QString& category) {
            QTest::mouseMove(&win, QPoint(2, 2));
            client.contactModel()->setCategoryFilter(category);
            QTest::qWait(50);
            QQuickItem* row = findShown(viewItem, QStringLiteral("contactListRow"));
            if (row) QTest::mouseMove(&win, centerOf(row));
            QTest::qWait(50);
            return row;
        };
        const auto shows = [&](const QString& name) { return findShown(viewItem, name) != nullptr; };
        const QString invite = QStringLiteral("contactAddToGroups");
        const QString share = QStringLiteral("contactShareCard");
        const QString profile = QStringLiteral("contactViewProfile");

        QVERIFY(hoverRow(QStringLiteral("groups")) != nullptr);
        QVERIFY(!shows(profile) && !shows(invite) && !shows(share));
        QVERIFY(hoverRow(QStringLiteral("deleted")) != nullptr);
        QVERIFY(!shows(profile) && !shows(invite) && !shows(share));
        QVERIFY(hoverRow(QStringLiteral("oa")) != nullptr);
        QVERIFY(!shows(profile) && !shows(invite) && shows(share));
        QVERIFY(hoverRow(QStringLiteral("strangers")) != nullptr);
        QVERIFY(shows(profile) && shows(invite) && shows(share));
        QVERIFY(hoverRow(QStringLiteral("friends")) != nullptr);
        QVERIFY(shows(profile) && shows(invite) && shows(share));
        QVERIFY(findShown(viewItem, profile)->mapToScene(QPointF(0, 0)).x() < findShown(viewItem, invite)->mapToScene(QPointF(0, 0)).x());
        win.grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_contact_row_actions.png"));

        QTest::mouseMove(&win, centerOf(findShown(viewItem, share)));
        QTest::qWait(50);
        QVERIFY(shows(share) && findShown(viewItem, share)->property("hovered").toBool());
        QTest::mouseClick(&win, Qt::LeftButton, Qt::NoModifier, centerOf(findShown(viewItem, share)));
        QCOMPARE(client.ui()->forwardMode(), QStringLiteral("card"));
        QCOMPARE(client.ui()->forwardCardUid(), QStringLiteral("u-friend"));
        QVERIFY(client.currentConversationId().isEmpty());

        const auto closeProfile = [&client]() {
            client.ui()->setShowUserProfileModal(false);
            return client.currentConversationId().isEmpty();
        };
        QTest::mouseClick(&win, Qt::LeftButton, Qt::NoModifier, centerOf(findShown(viewItem, profile)));
        QVERIFY(client.ui()->showUserProfileModal());
        QVERIFY(closeProfile());
        for (const QString& category : {QStringLiteral("friends"), QStringLiteral("strangers")}) {
            QQuickItem* personRow = hoverRow(category);
            QVERIFY(personRow != nullptr);
            QTest::mouseClick(&win, Qt::LeftButton, Qt::NoModifier,
                              personRow->mapToScene(QPointF(personRow->width() / 2, personRow->height() / 2)).toPoint());
            QVERIFY2(client.ui()->showUserProfileModal(), qPrintable(category));
            QVERIFY2(closeProfile(), qPrintable(category));
        }
        client.contactModel()->setCategoryFilter(QStringLiteral("friends"));
        client.openContactAtRow(0);
        QVERIFY(client.ui()->showUserProfileModal());
        QVERIFY(closeProfile());

        win.resize(360, 640);
        viewItem->setSize(win.size());
        QQuickItem* row = hoverRow(QStringLiteral("friends"));
        QVERIFY(row != nullptr);
        QQuickItem* inviteButton = findShown(viewItem, invite);
        QVERIFY(inviteButton != nullptr);
        QVERIFY(inviteButton->mapToItem(row, QPointF(0, 0)).x() >= 100.0);
        win.grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_contact_row_actions_small.png"));

        QTest::mouseClick(&win, Qt::LeftButton, Qt::NoModifier, centerOf(inviteButton));
        QObject* popup = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((popup = viewItem->findChild<QObject*>(QStringLiteral("addToGroupsPopup"))) != nullptr, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(popup->property("opened").toBool(), 3000);
        QCOMPARE(popup->property("userId").toString(), QStringLiteral("u-friend"));
        QVERIFY(client.currentConversationId().isEmpty());
        QMetaObject::invokeMethod(popup, "close");

        const QList<QPair<QString, QString>> chats{{QStringLiteral("groups"), QStringLiteral("g-one")},
                                                   {QStringLiteral("oa"), QStringLiteral("u-oa")},
                                                   {QStringLiteral("deleted"), QStringLiteral("u-deleted")}};
        for (const auto& [category, id] : chats) {
            client.contactModel()->setContacts({contact(id, QStringLiteral("Fixture Chat"), category)});
            client.contactModel()->setCategoryFilter(category);
            client.openContactAtRow(0);
            QVERIFY2(!client.ui()->showUserProfileModal(), qPrintable(category));
            QCOMPARE(client.currentConversationId(), id);
        }
    }

    void testChatWithSelfOpensMyDocuments() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        QSignalSpy notices(&client, &ZaloClient::notice);
        client.openConversationWithContact(QStringLiteral("u-me"), QStringLiteral("Fixture Me"), QString());
        QCOMPARE(notices.count(), 1);
        QVERIFY(client.currentConversationId().isEmpty());
        QVERIFY(!client.conversationModel()->contains(QStringLiteral("u-me")));

        client.apiClient()->session()->setLoginInfoForTesting(QJsonObject{{"send2me_id", QStringLiteral("u-cloud")}});
        client.openConversationWithContact(QStringLiteral("u-me"), QStringLiteral("Fixture Me"), QString());
        QCOMPARE(client.currentConversationId(), QStringLiteral("u-cloud"));
        QCOMPARE(client.currentConversationName(), QStringLiteral("My Documents"));
        QVERIFY(!client.conversationModel()->contains(QStringLiteral("u-me")));

        client.openConversationWithContact(QStringLiteral("u-friend"), QStringLiteral("Fixture Friend"), QString());
        QCOMPARE(client.currentConversationId(), QStringLiteral("u-friend"));

        QQmlEngine engine;
        prepareEngine(engine);
        engine.rootContext()->setContextProperty(QStringLiteral("ZaloClient"), &client);
        QQmlComponent comp(&engine);
        comp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("AddFriendModal"));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
        QQuickWindow win;
        win.resize(960, 640);
        std::unique_ptr<QObject> modalObj(comp.create());
        auto* modal = qobject_cast<QQuickItem*>(modalObj.get());
        QVERIFY(modal != nullptr);
        modal->setParentItem(win.contentItem());
        modal->setSize(win.size());
        client.ui()->openAddFriend();
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));

        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/friend/profile/get"))) return TestSupport::jsonEnvelope(1);
            return TestSupport::jsonEnvelope(0, QJsonObject{
                {"uid", QStringLiteral("u-stranger")}, {"displayName", QStringLiteral("Fixture User")}, {"avatar", QString()}});
        });
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        auto* input = modal->findChild<QQuickItem*>(QStringLiteral("addFriendSearchInput"));
        auto* button = modal->findChild<QQuickItem*>(QStringLiteral("addFriendRequestButton"));
        QVERIFY(input && button);
        FriendSearch* search = client.people()->addFriend();
        const auto resultShown = [&](const QString& myUid) {
            client.setMyUidForTesting(myUid);
            input->setProperty("text", QStringLiteral("0900 000 012"));
            search->search();
            return QTest::qWaitFor([&] { return search->hasResult(); }, 3000);
        };
        QVERIFY(resultShown(QStringLiteral("u-me")));
        QCOMPARE(search->user()->subtitle(), QStringLiteral("0900000012"));
        QVERIFY(button->isVisible());
        QVERIFY(resultShown(QStringLiteral("u-stranger")));
        QVERIFY(search->foundIsSelf());
        QVERIFY(!button->isVisible());
        QVERIFY(!client.people()->sidebar()->hasResult());

        client.ui()->closeAddFriend();
        modalObj.reset();
        client.ui()->openAddFriend();
        modalObj.reset(comp.create());
        QVERIFY(modalObj != nullptr);
        QVERIFY(!search->hasResult());
        QVERIFY(search->query().isEmpty());
        client.ui()->closeAddFriend();
    }

    void testLinkedDevicesParsingAndAextFallback() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/devices/linked"))) return TestSupport::jsonEnvelope(1);
            return TestSupport::jsonEnvelope(0, QJsonObject{
                {"devices", QJsonObject{
                    {"masterId", QStringLiteral("master-1")},
                    {"lastUpdateTs", 1735689600000LL},
                    {"companions", QJsonArray{
                        QJsonObject{{"id", 42}, {"platform", 2}, {"status", 1}, {"expireTs", 1767225600000LL}},
                        QJsonObject{{"id", 43}, {"platform", 1}, {"status", 0}, {"expireTs", 1767225600000LL}},
                        QJsonObject{{"id", 44}, {"platform", 0}, {"status", 2}},
                    }},
                }},
            });
        });

        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QJsonObject info = api.loginInfo(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(info);

        QJsonObject noAextInfo = info;
        QJsonObject svcMap = noAextInfo.value(QStringLiteral("zpw_service_map_v3")).toObject();
        svcMap.remove(QStringLiteral("aext"));
        noAextInfo.insert(QStringLiteral("zpw_service_map_v3"), svcMap);
        client.apiClient()->session()->setLoginInfoForTesting(noAextInfo);
        const QStringList aextFallback = client.apiClient()->session()->serviceUrls(QStringLiteral("aext"));
        QCOMPARE(aextFallback, QStringList{QStringLiteral("https://aextra-wpa.chat.zalo.me")});

        client.apiClient()->session()->setLoginInfoForTesting(info);
        client.devices()->refresh(false);
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/devices/linked")), 1, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(client.devices()->items().size(), 4, 3000);

        const QVariantList devs = client.devices()->items();
        QCOMPARE(devs.at(0).toMap().value(QStringLiteral("id")).toString(), QStringLiteral("master-1"));
        QCOMPARE(devs.at(0).toMap().value(QStringLiteral("isCompanion")).toBool(), false);
        QCOMPARE(devs.at(0).toMap().value(QStringLiteral("platformKind")).toString(), QStringLiteral("mobile"));

        QCOMPARE(devs.at(1).toMap().value(QStringLiteral("id")).toString(), QStringLiteral("42"));
        QCOMPARE(devs.at(1).toMap().value(QStringLiteral("isCompanion")).toBool(), true);
        QCOMPARE(devs.at(1).toMap().value(QStringLiteral("platformKind")).toString(), QStringLiteral("pc"));
        QCOMPARE(devs.at(1).toMap().value(QStringLiteral("statusKind")).toString(), QStringLiteral("active"));
        QVERIFY(!devs.at(1).toMap().value(QStringLiteral("expireText")).toString().isEmpty());

        QCOMPARE(devs.at(2).toMap().value(QStringLiteral("platformKind")).toString(), QStringLiteral("web"));
        QCOMPARE(devs.at(2).toMap().value(QStringLiteral("statusKind")).toString(), QStringLiteral("stale"));

        QCOMPARE(devs.at(3).toMap().value(QStringLiteral("platformKind")).toString(), QStringLiteral("mobile"));
        QCOMPARE(devs.at(3).toMap().value(QStringLiteral("statusKind")).toString(), QStringLiteral("deactivated"));

        client.devices()->refresh(false);
        QTest::qWait(50);
        QCOMPARE(api.count(QStringLiteral("/api/devices/linked")), 1);

        client.devices()->refresh(true);
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/devices/linked")), 2, 3000);
    }

    void testSmartUserSearchAndSidebarLookup() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/friend/profile/get"))) {
                if (r.target.contains(QStringLiteral("limit"))) {
                    return TestSupport::jsonEnvelope(312);
                }
                return TestSupport::jsonEnvelope(0, QJsonObject{
                    {"uid", QStringLiteral("u-phone-99")},
                    {"displayName", QStringLiteral("Fixture Phone User")},
                    {"avatar", QString()},
                });
            }
            if (r.target.contains(QStringLiteral("/api/friend/search/by-user-name"))) {
                return TestSupport::jsonEnvelope(0, QJsonObject{
                    {"uid", QStringLiteral("u-uname-99")},
                    {"displayName", QStringLiteral("Fixture Username User")},
                    {"avatar", QString()},
                });
            }
            return TestSupport::jsonEnvelope(1);
        });

        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));

        QCOMPARE(ZaloSession::normalizePhoneForSearch(QStringLiteral("0901234567")), QStringLiteral("84901234567"));
        QCOMPARE(ZaloSession::normalizePhoneForSearch(QStringLiteral("901234567")), QStringLiteral("84901234567"));
        QCOMPARE(ZaloSession::normalizePhoneForSearch(QStringLiteral("(090) 123-4567")), QStringLiteral("84901234567"));
        QCOMPARE(ZaloSession::normalizePhoneForSearch(QStringLiteral("901 234 567")), QStringLiteral("84901234567"));
        QCOMPARE(ZaloSession::normalizePhoneForSearch(QStringLiteral("+84 901 234 567")), QStringLiteral("84901234567"));
        QCOMPARE(ZaloSession::normalizePhoneForSearch(QStringLiteral("+84 0901234567")), QStringLiteral("84901234567"));
        QCOMPARE(ZaloSession::normalizePhoneForSearch(QStringLiteral("84901234567")), QStringLiteral("84901234567"));
        QCOMPARE(ZaloSession::normalizePhoneForSearch(QStringLiteral("0084901234567")), QStringLiteral("84901234567"));
        QCOMPARE(ZaloSession::normalizePhoneForSearch(QStringLiteral("+1 555 123 4567")), QStringLiteral("15551234567"));

        QVERIFY(client.social()->looksLikePhone(QStringLiteral("0901234567")));
        QVERIFY(client.social()->looksLikePhone(QStringLiteral("901234567")));
        QVERIFY(client.social()->looksLikePhone(QStringLiteral("+84 90-123-4567")));
        QVERIFY(!client.social()->looksLikePhone(QStringLiteral("12345")));
        QVERIFY(!client.social()->looksLikePhone(QStringLiteral("Nguyen Van A")));
        QCOMPARE(client.social()->normalizeUsernameQuery(QStringLiteral("  @@alice_dev ")), QStringLiteral("alice_dev"));

        client.setUserForTesting(QStringLiteral("u-fr-1"), QString::fromUtf8("Nguyễn Văn An"), QString());
        client.setUserForTesting(QStringLiteral("u-fr-hidden"), QString::fromUtf8("Nguyễn Ẩn"), QString());
        client.setFriendsForTesting(QSet<QString>{QStringLiteral("u-fr-1"), QStringLiteral("u-fr-hidden")});
        client.setHiddenThreadsForTesting(QSet<QString>{QStringLiteral("u-fr-hidden")});
        const QVariantList localHits = client.people()->searchLocal(QStringLiteral("nguyen van"));
        QCOMPARE(localHits.size(), 1);
        QCOMPARE(localHits.first().toMap().value(QStringLiteral("uid")).toString(), QStringLiteral("u-fr-1"));
        QCOMPARE(localHits.first().toMap().value(QStringLiteral("isFriend")).toBool(), true);

        FriendSearch* search = client.people()->addFriend();
        UserLookup* sidebar = client.people()->sidebar();
        search->setText(QStringLiteral("  @alice_dev "));
        search->search();
        QVERIFY(search->busy());
        QVERIFY(!sidebar->busy());
        QTRY_VERIFY_WITH_TIMEOUT(search->hasResult(), 3000);
        QCOMPARE(search->user()->uid(), QStringLiteral("u-uname-99"));
        QCOMPARE(search->user()->subtitle(), QStringLiteral("@alice_dev"));
        QVERIFY(!search->foundIsSelf());
        QVERIFY(!sidebar->hasResult());

        sidebar->find(QStringLiteral("0901 234 567"));
        QTRY_VERIFY_WITH_TIMEOUT(sidebar->hasResult(), 3000);
        QCOMPARE(sidebar->user()->uid(), QStringLiteral("u-phone-99"));
        QCOMPARE(sidebar->user()->name(), QStringLiteral("Fixture Phone User"));
        QCOMPARE(sidebar->user()->subtitle(), QStringLiteral("0901 234 567"));
        QCOMPARE(search->user()->uid(), QStringLiteral("u-uname-99"));

        sidebar->find(QStringLiteral("901234567"));
        QTRY_VERIFY_WITH_TIMEOUT(sidebar->hasResult(), 3000);
        QCOMPARE(api.count(QStringLiteral("/api/friend/profile/get")), 2);
        QCOMPARE(sidebar->user()->uid(), QStringLiteral("u-phone-99"));

        sidebar->clear();
        QVERIFY(!sidebar->hasResult());
        QVERIFY(sidebar->user()->uid().isEmpty());
        QVERIFY(search->hasResult());
    }

    void testFriendSearchPicksPhoneUsernameOrLocalMatches() {
        int phoneCode = 0;
        TestSupport::LoopbackApi api([&phoneCode](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/friend/profile/get"))) return TestSupport::jsonEnvelope(phoneCode);
            if (r.target.contains(QStringLiteral("/api/friend/search/by-user-name"))) return TestSupport::jsonEnvelope(216);
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setUserForTesting(QStringLiteral("u-fr-1"), QString::fromUtf8("Nguyễn Văn An"), QString());
        client.setFriendsForTesting(QSet<QString>{QStringLiteral("u-fr-1")});
        FriendSearch* search = client.people()->addFriend();
        const QString byPhone = QStringLiteral("/api/friend/profile/get");
        const QString byName = QStringLiteral("/api/friend/search/by-user-name");
        const auto errorFor = [&](const QString& mode, const QString& text) {
            search->setMode(mode);
            search->setText(text);
            search->search();
            return QTest::qWaitFor([&] { return !search->busy(); }, 3000) ? search->error() : QStringLiteral("timeout");
        };
        const QString autoMode = QStringLiteral("auto");
        const QString phoneMode = QStringLiteral("phone");
        const QString nameMode = QStringLiteral("username");

        QCOMPARE(errorFor(autoMode, QStringLiteral("  ")), QString::fromUtf8("Nhập tên, số điện thoại hoặc @username để tìm."));
        QCOMPARE(errorFor(phoneMode, QString()), QString::fromUtf8("Vui lòng nhập số điện thoại để tìm kiếm."));
        QCOMPARE(errorFor(nameMode, QStringLiteral("@")), QString::fromUtf8("Vui lòng nhập tên người dùng để tìm kiếm."));
        QCOMPARE(errorFor(phoneMode, QStringLiteral("09012345")), QString::fromUtf8("Số điện thoại không hợp lệ (cần ít nhất 9 số)."));
        QCOMPARE(errorFor(autoMode, QStringLiteral("nguyen van")), QString());
        QCOMPARE(search->matches()->count(), 1);
        QCOMPARE(api.count(byPhone) + api.count(byName), 0);

        const QString noPhone = QString::fromUtf8("Số điện thoại chưa đăng ký Zalo hoặc không cho phép tìm kiếm.");
        const QString limited = QString::fromUtf8("Bạn đã vượt quá giới hạn tìm kiếm theo số điện thoại trong giờ. Vui lòng thử lại sau.");
        phoneCode = 216;
        QCOMPARE(errorFor(autoMode, QStringLiteral("0901234567")), noPhone);
        phoneCode = 312;
        QCOMPARE(errorFor(autoMode, QStringLiteral("0901234567")), limited);
        phoneCode = 313;
        QCOMPARE(errorFor(phoneMode, QStringLiteral("0901234567")), limited);
        QCOMPARE(api.count(byName), 0);

        const QString noName = QString::fromUtf8("Không tìm thấy người dùng với tên này.");
        QCOMPARE(errorFor(autoMode, QStringLiteral("fixture_nobody")), noName);
        QCOMPARE(errorFor(nameMode, QStringLiteral("nguyen van")), noName);
        QCOMPARE(api.count(byPhone), 3);
        QCOMPARE(api.count(byName), 2);
    }

    void testPeopleFinderDropsStaleReplies() {
        const auto person = [](const QString& uid) {
            return TestSupport::jsonEnvelope(0, QJsonObject{{"uid", uid}, {"displayName", QStringLiteral("Fixture User")}, {"avatar", QString()}});
        };
        bool hold = true;
        TestSupport::LoopbackApi api([&hold, person](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/friend/sendreq"))) return QByteArray();
            if (r.target.contains(QStringLiteral("/api/friend/profile/get"))) return hold ? QByteArray() : person(QStringLiteral("u-new"));
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        FriendSearch* search = client.people()->addFriend();
        UserLookup* sidebar = client.people()->sidebar();
        const auto searchPhone = [&] {
            search->setText(QStringLiteral("0901234567"));
            search->search();
        };

        searchPhone();
        QTRY_COMPARE_WITH_TIMEOUT(api.held(), 1, 3000);
        hold = false;
        search->reset();
        QVERIFY(!search->busy());
        searchPhone();
        QTRY_VERIFY_WITH_TIMEOUT(search->hasResult(), 3000);
        api.answerHeld(person(QStringLiteral("u-old")));
        QTest::qWait(200);
        QCOMPARE(search->user()->uid(), QStringLiteral("u-new"));
        hold = true;

        QSignalSpy finished(client.people(), &PeopleFinder::friendRequestFinished);
        search->sendRequest(QStringLiteral("hello"));
        QVERIFY(search->requestPending());
        QTRY_COMPARE_WITH_TIMEOUT(api.held(), 1, 3000);
        api.answerHeld(TestSupport::jsonEnvelope(0));
        QTRY_VERIFY_WITH_TIMEOUT(search->requestOk(), 3000);
        QVERIFY(!search->requestPending());
        QCOMPARE(search->requestMessage(), QString::fromUtf8("Đã gửi lời mời kết bạn."));
        QCOMPARE(finished.count(), 1);

        search->sendRequest(QStringLiteral("hello"));
        sidebar->find(QStringLiteral("0901234567"));
        QTRY_COMPARE_WITH_TIMEOUT(api.held(), 2, 3000);
        QSignalSpy searchChanged(search, &UserLookup::changed);
        QSignalSpy requestChanged(search, &FriendSearch::requestChanged);
        QSignalSpy sidebarChanged(sidebar, &UserLookup::changed);
        client.logout();
        QCOMPARE(searchChanged.count(), 1);
        QCOMPARE(requestChanged.count(), 1);
        QCOMPARE(sidebarChanged.count(), 1);
        QVERIFY(!search->hasResult() && !search->requestPending() && search->query().isEmpty());
        QVERIFY(search->user()->uid().isEmpty());
        QVERIFY(!sidebar->busy());

        client.setLoggedInForTesting(true);
        api.answerHeld(person(QStringLiteral("u-late")));
        QTest::qWait(200);
        QVERIFY(!sidebar->hasResult() && sidebar->user()->uid().isEmpty());
        QVERIFY(!search->requestOk() && search->requestMessage().isEmpty());
        QCOMPARE(finished.count(), 1);
    }

    void testLogoutClearsComposerSuggestions() {
        const auto person = [](const QString& uid) {
            return TestSupport::jsonEnvelope(0, QJsonObject{{"uid", uid}, {"displayName", QStringLiteral("Fixture User")}, {"avatar", QString()}});
        };
        const QString byPhone = QStringLiteral("/api/friend/profile/get");
        const QString bySticker = QStringLiteral("/sticker/suggest/stickers");
        bool hold = false;
        TestSupport::LoopbackApi api([&hold, person, byPhone, bySticker](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(byPhone)) return hold ? QByteArray() : person(QStringLiteral("u-card"));
            if (r.target.contains(bySticker))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"sugg_sticker", QJsonArray{QJsonObject{{"sticker_id", 9301}}}}});
            if (r.target.contains(QStringLiteral("sticker_detail")))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"id", 9301}, {"cateId", 10}, {"type", 1},
                                                                {"stickerUrl", "https://f.invalid/9301.png"}});
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        ComposerSuggestions* suggestions = client.suggestions();

        suggestions->updateStickers(QStringLiteral("hello"));
        QTRY_COMPARE_WITH_TIMEOUT(suggestions->stickers().size(), 1, 3000);
        const int stickerSearches = api.count(bySticker);

        suggestions->updatePhoneCard(QStringLiteral("0901234567"));
        QTRY_COMPARE_WITH_TIMEOUT(suggestions->phoneCardUid(), QStringLiteral("u-card"), 3000);
        suggestions->dismissPhoneCard();
        suggestions->updatePhoneCard(QStringLiteral("0901234567"));
        QVERIFY(suggestions->phoneCardUid().isEmpty());

        hold = true;
        suggestions->updatePhoneCard(QStringLiteral("0907654321"));
        QTRY_COMPARE_WITH_TIMEOUT(api.held(), 1, 3000);
        suggestions->updateStickers(QStringLiteral("fixture"));
        QSignalSpy cardChanged(suggestions, &ComposerSuggestions::phoneCardChanged);
        QSignalSpy stickersChanged(suggestions, &ComposerSuggestions::stickersChanged);
        client.logout();
        QCOMPARE(cardChanged.count(), 1);
        QCOMPARE(stickersChanged.count(), 1);
        QVERIFY(suggestions->stickers().isEmpty());
        QVERIFY(suggestions->phoneCardUid().isEmpty());

        client.setLoggedInForTesting(true);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        api.answerHeld(person(QStringLiteral("u-late")));
        QTest::qWait(500);
        QVERIFY(suggestions->phoneCardUid().isEmpty());
        QCOMPARE(api.count(bySticker), stickerSearches);

        hold = false;
        suggestions->updatePhoneCard(QStringLiteral("0907654321"));
        QTRY_COMPARE_WITH_TIMEOUT(suggestions->phoneCardUid(), QStringLiteral("u-card"), 3000);
        suggestions->updatePhoneCard(QStringLiteral("0901234567"));
        QTRY_COMPARE_WITH_TIMEOUT(suggestions->phoneCardUid(), QStringLiteral("u-card"), 3000);
        QCOMPARE(api.count(byPhone), 4);
    }

    void testDeepLinkWaitsForLoginAndUnlock() {
        ZaloClient client;
        LinkOpener* links = client.links();
        QVERIFY(!links->openDeepLink(QStringLiteral("https://example.com/creategroup")));
        QVERIFY(!links->hasPendingDeepLink());

        QVERIFY(links->openDeepLink(QStringLiteral("zalo://zalo.me/creategroup")));
        QVERIFY(links->hasPendingDeepLink());
        client.logout();
        QVERIFY(links->hasPendingDeepLink());

        QVERIFY(client.appLock()->setPasscode(QString(), QStringLiteral("4321")));
        client.appLock()->lock();
        client.setLoggedInForTesting(true);
        QCoreApplication::processEvents();
        QVERIFY(links->hasPendingDeepLink());
        QVERIFY(!client.ui()->showCreateGroupModal());

        QVERIFY(client.appLock()->unlock(QStringLiteral("4321")));
        QVERIFY(!links->hasPendingDeepLink());
        QVERIFY(client.ui()->showCreateGroupModal());
        QVERIFY(client.appLock()->removePasscode(QStringLiteral("4321")));
    }

    void testFlaggedLinkIsNotOpened() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/message/scanurl")))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"isSafe", false}});
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setAppLanguage(QStringLiteral("en"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        QSignalSpy notices(&client, &ZaloClient::notice);
        client.links()->scanAndOpenUrl(QStringLiteral("https://fixture.invalid/page"));
        QTRY_VERIFY_WITH_TIMEOUT(notices.contains(QVariantList{QStringLiteral("Warning: Zalo flagged this link as potentially unsafe.")}), 2000);
    }

    void testPriorityInbox() {
        bool archiveShouldFail = true;
        TestSupport::LoopbackApi api([&archiveShouldFail](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/archivedchat/update"))) {
                return archiveShouldFail ? TestSupport::jsonEnvelope(1)
                                         : TestSupport::jsonEnvelope(0);
            }
            if (r.target.contains(QStringLiteral("/api/setting/update"))) {
                return TestSupport::jsonEnvelope(0);
            }
            return TestSupport::jsonEnvelope(1);
        });

        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));

        ConversationItem conv1;
        conv1.id = QStringLiteral("u-other-1");
        conv1.name = QStringLiteral("Other User");
        conv1.unreadCount = 4;
        client.conversationModel()->upsertConversation(conv1);

        QCOMPARE(client.serverSettings()->splitPriorityInbox(), true);
        client.conversationActions()->archiveConversation(QStringLiteral("u-other-1"), true);
        QCOMPARE(client.conversationActions()->isConversationArchived(QStringLiteral("u-other-1")), true);
        QCOMPARE(client.conversationModel()->archivedUnreadCount(), 4);

        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/archivedchat/update")), 1, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(client.conversationActions()->isConversationArchived(QStringLiteral("u-other-1")), false, 3000);
        QCOMPARE(client.conversationModel()->archivedUnreadCount(), 0);

        archiveShouldFail = false;
        client.conversationActions()->archiveConversation(QStringLiteral("u-other-1"), true);
        QCOMPARE(client.conversationActions()->isConversationArchived(QStringLiteral("u-other-1")), true);
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/archivedchat/update")), 2, 3000);
        QCOMPARE(client.conversationActions()->isConversationArchived(QStringLiteral("u-other-1")), true);
        QCOMPARE(client.conversationModel()->archivedUnreadCount(), 4);

        client.serverSettings()->applyServerSettings(QJsonObject{{"archivedChatStatus", 0}});
        QCOMPARE(client.serverSettings()->splitPriorityInbox(), false);
        QCOMPARE(client.conversationModel()->archivedUnreadCount(), 0);

        client.serverSettings()->setSplitPriorityInbox(true);
        QCOMPARE(client.serverSettings()->splitPriorityInbox(), true);
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/setting/update")), 1, 3000);
    }

    void testMemoryTrimEndsShownTyping() {
        ZaloClient client;
        Zalos::Core::Models::ConversationItem chat;
        chat.id = QStringLiteral("u-peer-test");
        chat.name = QStringLiteral("Fixture Peer");
        auto* model = client.conversationModel();
        model->setConversations({chat});
        model->setCategoryFilter(QString());
        const auto shownTyping = [model]() {
            return model->data(model->index(0, 0), Zalos::Core::Models::ConversationModel::IsTypingRole).toBool();
        };
        client.presence()->handleTyping(chat.id, chat.id, false);
        QVERIFY(shownTyping());
        client.presence()->trimMemory();
        QVERIFY(!client.presence()->isTyping(chat.id));
        QVERIFY(!shownTyping());
    }

    void testLogoutForgetsConversationPresenceAndSettingState() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            return r.target.contains(QStringLiteral("/api/archivedchat/update")) ? QByteArray() : TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        const QString peer = QStringLiteral("u-peer-test");
        auto* actions = client.conversationActions();
        auto* presence = client.presence();
        auto* settings = client.serverSettings();

        actions->applyRemoteMute(QStringLiteral("set"), QJsonObject{{"toId", peer}, {"duration", -1}, {"muteMode", 1}});
        actions->noteAutoDelete(peer, 86400000);
        actions->archiveConversation(peer, true);
        presence->setOnlineIds({peer});
        presence->handleTyping(peer, peer, false);
        settings->applyServerSettings(QJsonObject{{"show_online_status", 0}});
        QVERIFY(actions->isMuted(peer));
        QVERIFY(actions->isConversationArchived(peer));
        QCOMPARE(actions->conversationAutoDelete(peer), qint64(86400000));
        QVERIFY(presence->isOnline(peer));
        QVERIFY(presence->isTyping(peer));
        QVERIFY(!settings->showOnlineStatus());
        QTRY_COMPARE_WITH_TIMEOUT(api.held(), 1, 5000);

        client.logout();
        const auto isForgotten = [&]() {
            return !actions->isMuted(peer) && !actions->isConversationArchived(peer) && actions->conversationAutoDelete(peer) == 0
                && !presence->isOnline(peer) && !presence->isTyping(peer) && settings->showOnlineStatus();
        };
        QVERIFY(isForgotten());

        client.setLoggedInForTesting(true);
        QSignalSpy flags(actions, &ConversationActions::flagsChanged);
        api.answerHeld(TestSupport::jsonEnvelope(1));
        QTest::qWait(200);
        QCOMPARE(flags.count(), 0);
        QVERIFY(isForgotten());
    }

    void testGroupAvatarShowsAtMostFourMembers() {
        const QVariantMap named{{QStringLiteral("name"), QStringLiteral("Member One")}};
        const QVariantMap unnamed{{QStringLiteral("name"), QString()}, {QStringLiteral("avatar"), QString()}};
        const auto shown = [](const QVariantList& members, int memberCount) {
            Zalos::Core::Paint::AvatarItem avatar;
            avatar.setMemberCount(memberCount);
            avatar.setMemberAvatars(members);
            return avatar.isComposite() ? avatar.shownMembers() : 0;
        };
        QCOMPARE(shown({named, unnamed}, 2), 2);
        QCOMPARE(shown({named, named, named, named, named, named}, 6), 3);
        QCOMPARE(shown({named, named, named, named, named, named}, 4), 4);
        QCOMPARE(shown({}, 6), 0);
    }

    void testGroupListsSurviveAFailedReload() {
        bool failing = true;
        TestSupport::LoopbackApi api([&failing](const TestSupport::LoopbackApi::Request& r) {
            if (failing) return TestSupport::jsonEnvelope(1);
            if (r.target.contains(QStringLiteral("/api/group/pending-mems/list")))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"users", QJsonArray{QJsonObject{{"uid", "u-asker"}, {"dpn", "Fixture Asker"}}}}});
            if (r.target.contains(QStringLiteral("/api/group/blockedmems/list")))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"blocked_members", QJsonArray{QJsonObject{{"id", "u-barred"}, {"dName", "Fixture Barred"}}}}});
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setAppLanguage("en");
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.applyGroupInfoForTesting(QJsonObject{{"g-lists", QJsonObject{
            {"name", "Fixture Lists Group"}, {"totalMember", 2}, {"creatorId", "u-me"},
            {"memVerList", QJsonArray{"u-me_0", "u-peer_0"}}}}});
        int notices = 0;
        connect(&client, &ZaloClient::notice, &client, [&notices](const QString& text) {
            if (text.contains(QStringLiteral("group's lists"))) ++notices;
        });
        GroupAdmin* admin = client.groupAdmin();

        admin->openManage(QStringLiteral("g-lists"));
        QTRY_VERIFY_WITH_TIMEOUT(admin->pendingFailed() && admin->blockedFailed(), 5000);
        QVERIFY(!admin->pendingLoaded());
        QVERIFY(!admin->blockedLoaded());
        QCOMPARE(notices, 1);

        failing = false;
        admin->reload();
        QTRY_VERIFY_WITH_TIMEOUT(admin->pendingLoaded() && admin->blockedLoaded(), 5000);
        QVERIFY(!admin->pendingFailed() && !admin->blockedFailed());

        failing = true;
        admin->reload();
        QTRY_VERIFY_WITH_TIMEOUT(admin->pendingFailed() && admin->blockedFailed(), 5000);
        QCOMPARE(admin->pending().size(), 1);
        QCOMPARE(admin->blocked().size(), 1);
        QCOMPARE(notices, 2);
    }

    void testRemindersSurviveAFailedReload() {
        const QJsonObject reminder{{"id", "rem-kept"}, {"creatorId", "u-peer"},
            {"startTime", double(QDateTime::currentMSecsSinceEpoch() + 86400000)}, {"params", QJsonObject{{"title", "Fixture reminder"}}}};
        bool failing = false;
        int refused = 0;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("listReminder"))) return TestSupport::jsonEnvelope(0, QJsonArray{});
            if (!failing) return TestSupport::jsonEnvelope(0, QJsonArray{reminder});
            ++refused;
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.applyGroupInfoForTesting(QJsonObject{{"g-kept", QJsonObject{{"name", "Fixture Group"}, {"totalMember", 2},
            {"creatorId", "u-peer"}, {"memVerList", QJsonArray{"u-peer_0", "u-me_0"}}}}});
        client.selectConversation(QStringLiteral("g-kept"), QStringLiteral("Fixture Group"), QString());
        QTRY_COMPARE_WITH_TIMEOUT(client.reminderBoard()->items().size(), 1, 3000);

        failing = true;
        client.reminderBoard()->load();
        QCOMPARE(client.reminderBoard()->items().size(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(refused > 0, 3000);
        QTest::qWait(200);
        QCOMPARE(client.reminderBoard()->items().size(), 1);
    }

    void testScheduledMessagesAreNotResentAfterARestart() {
        using Zalos::Core::Network::MessageScheduler;
        const QString uid = QStringLiteral("u-sched-restart");
        const QString conv = QStringLiteral("u-peer");
        const auto forget = qScopeGuard([&uid]() {
            MessageScheduler scheduler;
            scheduler.setAccount(uid);
            for (const QVariant& entry : scheduler.entriesFor(QStringLiteral("u-peer"))) scheduler.cancel(entry.toMap().value("id").toString());
        });
        const qint64 due = QDateTime::currentMSecsSinceEpoch() + 60000;
        QList<MessageScheduler::Done> replies;
        {
            MessageScheduler scheduler;
            scheduler.setAccount(uid);
            QCOMPARE(scheduler.entriesFor(conv).size(), 0);
            scheduler.setSender([&replies](const QString&, bool, const QString&, const QJsonArray&, int, MessageScheduler::Done done) {
                replies.append(std::move(done));
            });
            QVERIFY(scheduler.schedule(conv, false, QStringLiteral("fixture first"), due));
            QVERIFY(scheduler.schedule(conv, false, QStringLiteral("fixture second"), due));
            scheduler.runDue(due);
            QCOMPARE(replies.size(), 2);
            replies.first()(true, QString(), 1);
        }

        int resent = 0;
        MessageScheduler restarted;
        restarted.setSender([&resent](const QString&, bool, const QString&, const QJsonArray&, int, MessageScheduler::Done) { ++resent; });
        restarted.setAccount(uid);
        restarted.runDue(due + 60000);
        QCOMPARE(resent, 0);
        const QVariantList left = restarted.entriesFor(conv);
        QCOMPARE(left.size(), 1);
        QCOMPARE(left.first().toMap().value("text").toString(), QStringLiteral("fixture second"));
        QCOMPARE(left.first().toMap().value("state").toString(), QStringLiteral("failed"));
    }

    void testPollDraftBuildsTheRequest() {
        ZaloClient client;
        PollCreateDraft draft;
        const QVariantMap plain = draft.requestSettings(1000);
        QCOMPARE(plain.value("allowMultiChoices").toBool(), true);
        QCOMPARE(plain.value("allowAddNewOption").toBool(), true);
        QCOMPARE(plain.value("hideVotePreview").toBool(), false);
        QCOMPARE(plain.value("isAnonymous").toBool(), false);
        QCOMPARE(plain.value("pinAct").toBool(), false);
        QCOMPARE(plain.value("expiredTime").toLongLong(), qint64(0));

        const int revision = draft.revision();
        draft.setHideResults(true);
        draft.setHideVoters(true);
        draft.setPinToTop(true);
        draft.setMultiChoice(false);
        draft.setDeadlineIndex(1);
        QCOMPARE(draft.revision(), revision);
        const QVariantMap changed = draft.requestSettings(1000);
        QCOMPARE(changed.value("allowMultiChoices").toBool(), false);
        QCOMPARE(changed.value("allowAddNewOption").toBool(), false);
        QCOMPARE(changed.value("hideVotePreview").toBool(), true);
        QCOMPARE(changed.value("isAnonymous").toBool(), true);
        QCOMPARE(changed.value("pinAct").toBool(), true);
        QCOMPARE(changed.value("expiredTime").toLongLong(), qint64(3601000));
        draft.setDeadlineIndex(99);
        QCOMPARE(draft.requestSettings(1000).value("expiredTime").toLongLong(), qint64(0));

        QSignalSpy notices(&client, &ZaloClient::notice);
        client.polls()->createFromDraft(QStringLiteral("g-draft"), QString(), &draft);
        QCOMPARE(notices.count(), 1);
        QVERIFY(!draft.submitting());
        draft.setOption(0, QStringLiteral("One"));
        draft.setOption(1, QStringLiteral("Two"));
        client.polls()->createFromDraft(QStringLiteral("g-draft"), QStringLiteral("Fixture question"), &draft);
        QCOMPARE(notices.count(), 2);
        QVERIFY(draft.submitting());
        client.polls()->createFromDraft(QStringLiteral("g-draft"), QStringLiteral("Fixture question"), &draft);
        QCOMPARE(notices.count(), 2);

        draft.reset();
        QVERIFY(!draft.submitting());
        QVERIFY(draft.multiChoice());
        QVERIFY(draft.allowAddOption());
        QVERIFY(!draft.hideResults());
        QVERIFY(!draft.hideVoters());
        QVERIFY(!draft.pinToTop());
        QCOMPARE(draft.deadlineIndex(), 0);
    }

    void testMemberFormTracksItsOwnRequest() {
        ZaloClient client;
        GroupAdmin* admin = client.groupAdmin();
        QSignalSpy done(admin, &GroupAdmin::memberFormDone);
        QSignalSpy notices(&client, &ZaloClient::notice);
        const QStringList members{QStringLiteral("u-a"), QStringLiteral("u-b")};

        admin->createGroup(QStringLiteral("Fixture Outside"), members);
        QVERIFY(admin->memberFormError().isEmpty());

        admin->submitMemberForm(QString(), QStringLiteral("Fixture Form"), members);
        QVERIFY(!admin->memberFormBusy());
        QVERIFY(!admin->memberFormError().isEmpty());
        admin->resetMemberForm();
        QVERIFY(admin->memberFormError().isEmpty());

        admin->submitMemberForm(QStringLiteral("g-form"), QString(), members);
        QVERIFY(!admin->memberFormBusy());
        QVERIFY(!admin->memberFormError().isEmpty());
        QCOMPARE(done.count(), 0);
        QCOMPARE(notices.count(), 0);
        admin->resetMemberForm();

        emit admin->groupMembersAddFinished(true, QStringLiteral("fixture ignored"));
        QCOMPARE(done.count(), 0);
        QCOMPARE(notices.count(), 0);

        admin->submitMemberForm(QStringLiteral("g-form"), QString(), {});
        QVERIFY(admin->memberFormBusy());
        emit admin->groupMembersAddFinished(true, QStringLiteral("fixture added"));
        QVERIFY(!admin->memberFormBusy());
        QVERIFY(admin->memberFormError().isEmpty());
        QCOMPARE(done.count(), 1);
        QCOMPARE(notices.count(), 1);
        QCOMPARE(notices.first().first().toString(), QStringLiteral("fixture added"));

        admin->submitMemberForm(QStringLiteral("g-form"), QString(), {});
        emit admin->groupCreateFinished(false, QString());
        QVERIFY(!admin->memberFormError().isEmpty());
        QCOMPARE(done.count(), 1);
    }

    void testConversationMenuTargets() {
        ZaloClient client;
        ConversationItem item;
        item.id = QStringLiteral("u-menu");
        item.name = QStringLiteral("Fixture Menu");
        item.isPinned = true;
        item.unreadCount = 2;
        item.labelId = 7;
        client.conversationModel()->setConversations({item});
        auto* actions = client.conversationActions();
        const Zalos::Core::Views::ConversationMenuState* state = actions->menuState();
        QSignalSpy changed(state, &Zalos::Core::Views::ConversationMenuState::changed);

        actions->showMenuFor(QStringLiteral("u-menu"), true);
        QCOMPARE(state->convId(), QStringLiteral("u-menu"));
        QVERIFY(state->pinned());
        QVERIFY(!state->muted());
        QVERIFY(state->unread());
        QVERIFY(!state->marked());
        QVERIFY(state->revealed());
        QVERIFY(!state->selectable());
        QCOMPARE(state->labelId(), 7);

        actions->showMenuForRow(QStringLiteral("u-menu"), false, true, false, 3, false);
        QVERIFY(!state->pinned());
        QVERIFY(state->muted());
        QVERIFY(!state->unread());
        QVERIFY(!state->revealed());
        QVERIFY(state->selectable());
        QCOMPARE(state->labelId(), 3);
        actions->showMenuForRow(QStringLiteral("u-menu"), false, true, false, 3, false);
        QCOMPARE(changed.count(), 3);

        QSignalSpy notices(&client, &ZaloClient::notice);
        QVERIFY(!actions->showBulkMenuFor({QStringLiteral("missing")}));
        QCOMPARE(notices.count(), 1);
        QVERIFY(actions->showBulkMenuFor({QStringLiteral("u-menu")}));
        QCOMPARE(notices.count(), 1);
        QCOMPARE(actions->bulkState()->count(), 1);
        QVERIFY(actions->bulkState()->allPinned());
    }

    void testAutoReplyDraftStartsFromTheRule() {
        using Zalos::Core::Views::BusinessAutoReplyDraft;
        using Zalos::Core::Views::BusinessAutoReplyView;
        BusinessAutoReplyDraft draft;
        QVERIFY(!draft.editing());
        QVERIFY(draft.enable());
        QCOMPARE(draft.scopeFor(1), 1);

        const QDate day(2026, 1, 5);
        BusinessAutoReplyView rule;
        rule.apply(QVariantMap{{"id", 42}, {"content", "Fixture reply"}, {"enable", false}, {"scope", 2},
                               {"startTime", QDateTime(day, QTime(8, 30)).toMSecsSinceEpoch()},
                               {"endTime", QDateTime(day, QTime(17, 0)).toMSecsSinceEpoch()}}, true);
        draft.startEdit(&rule, 30);
        QVERIFY(draft.editing());
        QCOMPARE(draft.ruleId(), qint64(42));
        QVERIFY(!draft.enable());
        QCOMPARE(draft.content(), QStringLiteral("Fixture reply"));
        QVERIFY(!draft.scopeEditable());
        QCOMPARE(draft.scopeLabel(), rule.scopeLabel());
        QCOMPARE(draft.scopeFor(1), 2);
        QCOMPARE(draft.rangeIndex(), 1);
        QCOMPARE(draft.startIndex(), rule.startMinute() / 30);
        QCOMPARE(draft.endIndex(), rule.endMinute() / 30);

        draft.startCreate();
        QVERIFY(!draft.editing());
        QVERIFY(draft.enable());
        QVERIFY(draft.content().isEmpty());
        QVERIFY(draft.scopeEditable());
        QVERIFY(draft.scopeLabel().isEmpty());
        QCOMPARE(draft.rangeIndex(), 0);
        QCOMPARE(draft.startIndex(), 0);
        QCOMPARE(draft.endIndex(), 0);
    }

    void testScrollRevealTries() {
        using Zalos::Core::Views::ScrollReveal;
        QQuickItem content;
        QQuickItem target(&content);
        ScrollReveal reveal;
        reveal.start(QString());
        QCOMPARE(reveal.triesLeft(), 0);
        QVERIFY(!reveal.revealItem(&target, &content, 0, 500));

        reveal.start(QStringLiteral("backup"));
        QCOMPARE(reveal.triesLeft(), 9);
        QVERIFY(!reveal.revealItem(nullptr, &content, 0, 500));
        QVERIFY(!reveal.revealItem(&target, &content, 0, 500));
        target.setHeight(20);
        target.setY(300);
        QVERIFY(reveal.revealItem(&target, &content, 4, 200));
        QCOMPARE(reveal.contentY(), 200.0);
        QVERIFY(reveal.triesLeft() > 0);
        QVERIFY(reveal.revealItem(&target, &content, 4, 500));
        QCOMPARE(reveal.contentY(), 296.0);
        QCOMPARE(reveal.triesLeft(), 0);
        QVERIFY(reveal.section().isEmpty());

        reveal.start(QStringLiteral("backup"));
        QVERIFY(reveal.revealItem(&target, &content, 4, 500));
        QCOMPARE(reveal.triesLeft(), 8);
        target.setY(340);
        QVERIFY(reveal.revealItem(&target, &content, 4, 500));
        QCOMPARE(reveal.triesLeft(), 7);
        QVERIFY(reveal.revealItem(&target, &content, 4, 500));
        QCOMPARE(reveal.triesLeft(), 0);
        reveal.start(QStringLiteral("backup"));
        for (int i = 0; i < 9; ++i) reveal.revealItem(nullptr, &content, 0, 500);
        QCOMPARE(reveal.triesLeft(), 0);
        QCOMPARE(reveal.section(), QStringLiteral("backup"));
        reveal.start(reveal.section());
        QCOMPARE(reveal.triesLeft(), 9);

        reveal.setTriesLeft(30);
        target.setVisible(false);
        QVERIFY(!reveal.revealHeader(&target, 100, true, false));
        QCOMPARE(reveal.triesLeft(), 29);
        target.setVisible(true);
        QVERIFY(reveal.revealHeader(&target, 100, true, false));
        QCOMPARE(reveal.contentY(), 100.0);
        QCOMPARE(reveal.triesLeft(), 28);
        QVERIFY(reveal.revealHeader(&target, 400, false, false));
        QCOMPARE(reveal.contentY(), 340.0);
        QCOMPARE(reveal.triesLeft(), 27);
        QVERIFY(reveal.revealHeader(&target, 400, true, false));
        QCOMPARE(reveal.triesLeft(), 0);
        reveal.setTriesLeft(30);
        QVERIFY(!reveal.revealHeader(&target, 400, true, true));
        QCOMPARE(reveal.triesLeft(), 0);
    }

    void testSettingsTextTables() {
        ThemeManager theme;
        const QStringList presets{"custom", "sky",  "indigo", "teal",   "emerald", "amber",
                                  "orange", "rose", "pink",   "violet", "brown",   "gray"};
        const QString blue = theme.accentPresetLabel(QStringLiteral("blue"), false);
        QSet<QString> labels{blue};
        QSet<QString> swatches{theme.accentPresetSwatch(QStringLiteral("blue"))};
        for (const QString& preset : presets) {
            labels.insert(theme.accentPresetLabel(preset, false));
            QVERIFY(theme.accentPresetLabel(preset, true) != theme.accentPresetLabel(QStringLiteral("blue"), true));
            if (preset != QLatin1String("custom")) swatches.insert(theme.accentPresetSwatch(preset));
        }
        QCOMPARE(labels.size(), presets.size() + 1);
        QCOMPARE(swatches.size(), presets.size());
        QCOMPARE(theme.accentPresetSwatch(QStringLiteral("custom")), theme.customAccentHex());
        QCOMPARE(theme.accentPresetSwatch(QStringLiteral("blue")), QStringLiteral("#0068ff"));
        QCOMPARE(theme.accentPresetSwatch(QStringLiteral("brown")), QStringLiteral("#8b5e3c"));

        Zalos::Core::Views::OptionListModel options;
        const QVariantList system{QVariantMap{{"key", "system:/fixture.oga"}, {"label", "Fixture Sound"}}};
        options.fillSounds(QStringLiteral("noti"), system, true);
        QCOMPARE(options.rowCount(), 9);
        QCOMPARE(options.valueAt(0), QStringLiteral("pop"));
        QCOMPARE(options.valueAt(8), QStringLiteral("system:/fixture.oga"));
        options.fillSounds(QStringLiteral("ringtone"), {}, true);
        QCOMPARE(options.rowCount(), 4);
        QCOMPARE(options.valueAt(3), QStringLiteral("soft"));
        options.fillSounds(QStringLiteral("ringback"), system, false);
        QCOMPARE(options.rowCount(), 6);
        QCOMPARE(options.valueAt(4), QStringLiteral("none"));

        AppLock lock;
        const QString set = QStringLiteral("set");
        const QString remove = QStringLiteral("remove");
        QVERIFY(lock.applyPasscodeAction(set, QString(), QStringLiteral("4321")));
        QVERIFY(!lock.applyPasscodeAction(QStringLiteral("change"), QStringLiteral("0000"), QStringLiteral("8765")));
        QVERIFY(lock.applyPasscodeAction(QStringLiteral("change"), QStringLiteral("4321"), QStringLiteral("8765")));
        QVERIFY(!lock.applyPasscodeAction(remove, QStringLiteral("4321"), QString()));
        QVERIFY(lock.applyPasscodeAction(remove, QStringLiteral("8765"), QString()));
        QVERIFY(!lock.hasPasscode());
        QCOMPARE(lock.passcodeActionText(remove, true, true), QStringLiteral("Passcode removed."));
        QCOMPARE(lock.passcodeActionText(set, true, true), QStringLiteral("Passcode saved."));
        QCOMPARE(lock.passcodeActionText(set, false, true), lock.passcodeActionText(remove, false, true));
    }

    void testProfileEditsAndForwardTargets() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.viewProfile(QStringLiteral("u-me"));
        const UserProfile* profile = client.profile();
        const QString name = profile->displayName();
        const QString bio = profile->bio();
        QVERIFY(!profile->hasEdits(name, profile->gender(), QString(), bio));
        QVERIFY(!profile->hasEdits(name, profile->gender(), profile->dob(), bio));
        QVERIFY(profile->hasEdits(name + QStringLiteral(" x"), profile->gender(), QString(), bio));
        QVERIFY(profile->hasEdits(name, profile->gender() + 1, QString(), bio));
        QVERIFY(profile->hasEdits(name, profile->gender(), QStringLiteral("02/03/1994"), bio));
        QVERIFY(profile->hasEdits(name, profile->gender(), QString(), bio + QStringLiteral(" x")));

        Zalos::Core::Views::ForwardSender sender;
        client.ui()->openForward({QStringLiteral("card"), {}, {}, {}, QStringLiteral("u-card"), {}});
        QVERIFY(!sender.sendTo(QString(), QString()));
        QCOMPARE(sender.sentIds()->count(), 0);
        QVERIFY(!sender.sendTo(QStringLiteral("u-one"), QStringLiteral("Fixture One")));
        QVERIFY(sender.sentIds()->contains(QStringLiteral("u-one")));
        QCOMPARE(sender.pendingIds()->count(), 0);

        QSignalSpy notices(&client, &ZaloClient::notice);
        client.setLoggedInForTesting(false);
        client.ui()->openForward({QStringLiteral("screenshot"), {}, {}, {}, {}, QStringLiteral("/fixture/picture.png")});
        QVERIFY(!sender.sendTo(QStringLiteral("u-file"), QStringLiteral("Fixture File")));
        QVERIFY(!sender.sentIds()->contains(QStringLiteral("u-file")));
        client.sendForwardToMany({QStringLiteral("u-file")});
        QCOMPARE(notices.count(), 2);
        QVERIFY(client.ui()->showForwardModal());

        client.ui()->openForward({QStringLiteral("message"), QStringLiteral("missing"), {}, {}, {}, {}});
        QVERIFY(!sender.sendTo(QStringLiteral("u-two"), QStringLiteral("Fixture Two")));
        QVERIFY(sender.pendingIds()->contains(QStringLiteral("u-two")));
        QVERIFY(!sender.sentIds()->contains(QStringLiteral("u-two")));

        client.selectConversation(QStringLiteral("u-peer"), QStringLiteral("Fixture Peer"), QString());
        client.ui()->openForward({QStringLiteral("pickContact"), {}, {}, {}, {}, {}});
        QVERIFY(sender.sendTo(QStringLiteral("u-three"), QStringLiteral("Fixture Three")));
        QVERIFY(sender.sentIds()->contains(QStringLiteral("u-three")));
        QVERIFY(!sender.sendTo(QStringLiteral("u-three"), QStringLiteral("Fixture Three")));
    }

    static void seedFriendsForToday(ZaloClient& client) {
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        const QStringList names{QStringLiteral("An Fixture"), QStringLiteral("Binh Fixture"), QStringLiteral("Chi Fixture"),
                                QStringLiteral("Dung Fixture"), QStringLiteral("Em Fixture")};
        QSet<QString> friends;
        QHash<QString, Zalos::Core::Offline::ChatActivity> activity;
        QJsonObject profiles;
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        constexpr qint64 kDay = 86400000;
        const QDate today = QDate::currentDate();
        for (int i = 0; i < names.size(); ++i) {
            const QString uid = QStringLiteral("u-today-%1").arg(i);
            friends.insert(uid);
            client.setUserForTesting(uid, names.at(i), QString());
        }
        client.setFriendsForTesting(friends);
        client.friendBook()->load();
        profiles.insert(QStringLiteral("u-today-0"), QJsonObject{{"sdob", QDate(1990, today.month(), qMin(today.day(), 28)).addDays(today.day() - qMin(today.day(), 28)).toString("dd/MM/yyyy")}});
        profiles.insert(QStringLiteral("u-today-1"), QJsonObject{{"sdob", today.addDays(1).toString("dd/MM")}});
        profiles.insert(QStringLiteral("u-today-2"), QJsonObject{{"sdob", today.addDays(40).toString("dd/MM/yyyy")}});
        profiles.insert(QStringLiteral("u-stranger"), QJsonObject{{"sdob", today.toString("dd/MM")}});
        client.friendBook()->learnBirthdays(profiles);
        activity.insert(QStringLiteral("u-today-3"), {400, now - 500 * kDay, now - 130 * kDay});
        activity.insert(QStringLiteral("u-today-4"), {300, now - 90 * kDay, now - 2 * kDay});
        activity.insert(QStringLiteral("u-today-2"), {5, now - 400 * kDay, now - 300 * kDay});
        client.friendBook()->setActivityForTesting(activity);
        client.presence()->setOnlineIds({QStringLiteral("u-today-2"), QStringLiteral("u-stranger")});
        client.rebuildContactsForTesting();
    }

    static QStringList boardPeople(const Zalos::Core::Platform::PeopleBoard& board, const QString& key) {
        QStringList ids;
        for (const auto& section : board.sections) {
            if (section.key != key) continue;
            for (const auto& person : section.people) ids << person.uid;
        }
        return ids;
    }

    void testBirthdayTextAndNextDate() {
        using Zalos::Core::Network::FriendBook;
        const auto full = FriendBook::parseBirthday(QStringLiteral("05/03/1991"));
        QVERIFY(full.has_value());
        QCOMPARE(full->onOrAfter(QDate(2026, 3, 5)), QDate(2026, 3, 5));
        QCOMPARE(full->onOrAfter(QDate(2026, 3, 6)), QDate(2027, 3, 5));
        QCOMPARE(full->ageOn(QDate(2026, 3, 5)), 35);
        const auto dayOnly = FriendBook::parseBirthday(QStringLiteral("1/12"));
        QVERIFY(dayOnly.has_value());
        QCOMPARE(dayOnly->ageOn(QDate(2026, 12, 1)), 0);
        const auto leap = FriendBook::parseBirthday(QStringLiteral("29/02/2000"));
        QVERIFY(leap.has_value());
        QCOMPARE(leap->onOrAfter(QDate(2027, 1, 1)), QDate(2027, 2, 28));
        QCOMPARE(leap->onOrAfter(QDate(2028, 1, 1)), QDate(2028, 2, 29));
        for (const char* wrong : {"", "31/02/1990", "00/01/1990", "12/13/1990", "soon"})
            QVERIFY2(!FriendBook::parseBirthday(QString::fromLatin1(wrong)).has_value(), wrong);
    }

    void testHiddenFromQuietBelongsToOneAccount() {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("friends.db"));
        ZaloOfflineStore store(path);
        store.bindOwner(QStringLiteral("u-a"));
        QVERIFY(store.saveHiddenFromQuiet(QStringLiteral("u-a"), QStringLiteral("u-1"), 10));
        QVERIFY(store.saveHiddenFromQuiet(QStringLiteral("u-a"), QStringLiteral("u-1"), 20));
        QVERIFY(store.saveHiddenFromQuiet(QStringLiteral("u-b"), QStringLiteral("u-2"), 30));
        QVERIFY(!store.saveHiddenFromQuiet(QString(), QStringLiteral("u-1"), 40));
        const QString snapshot = dir.filePath(QStringLiteral("copy.db"));
        QVERIFY(ZaloOfflineStore::snapshotAt(path, snapshot, QStringLiteral("u-a")));
        store.clearCache();
        const QHash<QString, qint64> kept{{QStringLiteral("u-1"), 20}};
        QCOMPARE(store.loadHiddenFromQuiet(QStringLiteral("u-a")), kept);
        QCOMPARE(store.loadHiddenFromQuiet(QStringLiteral("u-b")).value(QStringLiteral("u-2")), qint64(30));

        ZaloOfflineStore other(dir.filePath(QStringLiteral("other.db")));
        QVERIFY(other.mergeFromSnapshot(snapshot).ok);
        QCOMPARE(other.loadHiddenFromQuiet(QStringLiteral("u-a")), kept);
        QVERIFY(other.loadHiddenFromQuiet(QStringLiteral("u-b")).isEmpty());
    }

    void testLastSeenRefreshesWithoutTheOnlineList() {
        int asked = 0;
        const qint64 minutesAgo = QDateTime::currentMSecsSinceEpoch() - 5 * 60000;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/social/profile/lastOnline"))) return TestSupport::jsonEnvelope(404);
            ++asked;
            return TestSupport::jsonEnvelope(0, QJsonObject{{"lastOnline", minutesAgo}, {"settings", QJsonObject{{"show_online_status", true}}}});
        });
        ZaloClient client;
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.selectConversation(QStringLiteral("u-peer"), QStringLiteral("Fixture Peer"), QString());
        QTRY_COMPARE(asked, 1);
        client.presence()->refresh();
        QTRY_COMPARE(asked, 2);
        QTRY_VERIFY(client.currentConversationStatus().contains(QStringLiteral("5 phút")));
    }

    void testChatActivityCountsEachConversation() {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("activity.db"));
        ZaloOfflineStore store(path);
        for (int i = 0; i < 3; ++i) {
            Zalos::Core::Models::MessageItem item;
            item.id = QString::number(1000 + i);
            item.text = QStringLiteral("fixture");
            item.ts = 1700000000000LL + i * 1000;
            QVERIFY(store.saveMessage(QStringLiteral("u-1"), item));
        }
        const auto activity = ZaloOfflineStore::chatActivityAt(path);
        QCOMPARE(activity.value(QStringLiteral("u-1")).messages, 3);
        QCOMPARE(activity.value(QStringLiteral("u-1")).firstTs, 1700000000000LL);
        QCOMPARE(activity.value(QStringLiteral("u-1")).lastTs, 1700000002000LL);
        QVERIFY(!activity.contains(QStringLiteral("u-2")));
    }

    void testTodayBoardPicksTheRightPeople() {
        ZaloClient client;
        seedFriendsForToday(client);
        Zalos::Core::Views::FriendsToday today;
        QVERIFY(!today.quiet());
        QCOMPARE(boardPeople(today.board(), QStringLiteral("birthday")), (QStringList{QStringLiteral("u-today-0"), QStringLiteral("u-today-1")}));
        QVERIFY(today.board().sections.first().people.first().accent);
        QVERIFY(!today.board().sections.first().people.last().accent);
        QCOMPARE(boardPeople(today.board(), QStringLiteral("quiet")), QStringList{QStringLiteral("u-today-3")});
        QCOMPARE(today.board().sections.size(), 2);

        today.dismiss(QStringLiteral("quiet"), QStringLiteral("u-today-3"));
        QVERIFY(boardPeople(today.board(), QStringLiteral("quiet")).isEmpty());

        client.setHiddenThreadsForTesting({QStringLiteral("u-today-3")});
        client.friendBook()->setActivityForTesting({{QStringLiteral("u-today-3"),
            {400, 0, QDateTime::currentMSecsSinceEpoch() - 100 * qint64(86400000)}}});
        QVERIFY(boardPeople(today.board(), QStringLiteral("quiet")).isEmpty());
    }

    void testTodayBoardListsRecentSearches() {
        const QString recent = QStringLiteral("recent");
        ZaloClient client;
        seedFriendsForToday(client);
        client.setGroupForTesting(QStringLiteral("g-today"), QStringLiteral("Fixture Team"), QString());
        Zalos::Core::Views::FriendsToday today;
        QVERIFY(boardPeople(today.board(), recent).isEmpty());

        client.recentSearches()->addChat(QStringLiteral("u-today-2"));
        client.recentSearches()->addKeyword(QStringLiteral("fixture words"), QString());
        client.recentSearches()->addChat(QStringLiteral("g-today"));
        QCOMPARE(boardPeople(today.board(), recent),
                 (QStringList{QStringLiteral("chat:g-today"), QStringLiteral("chat:u-today-2"), QStringLiteral("word:fixture words")}));
        QCOMPARE(today.board().sections.at(1).key, recent);
        const auto people = today.board().sections.at(1).people;
        QVERIFY(people.at(0).isGroup);
        QVERIFY(people.at(1).online);
        QCOMPARE(people.at(2).icon, QStringLiteral("search"));

        client.setUserForTesting(QStringLiteral("u-today-2"), QStringLiteral("Chi Renamed"), QString());
        client.rebuildContactsForTesting();
        QTRY_COMPARE(today.board().sections.at(1).people.at(1).name, QStringLiteral("Chi Renamed"));

        client.setHiddenThreadsForTesting({QStringLiteral("u-today-2")});
        client.recentSearches()->syncHidden();
        QVERIFY(!boardPeople(today.board(), recent).contains(QStringLiteral("chat:u-today-2")));

        QSignalSpy searches(client.ui(), &Zalos::Core::Platform::UiState::searchRequested);
        client.setCurrentNavigationTab(QStringLiteral("contacts"));
        today.open(recent, QStringLiteral("word:fixture words"));
        QCOMPARE(searches.count(), 1);
        QCOMPARE(searches.first().first().toString(), QStringLiteral("fixture words"));
        QCOMPARE(client.currentNavigationTab(), QStringLiteral("messages"));

        today.dismiss(recent, QStringLiteral("word:fixture words"));
        QCOMPARE(boardPeople(today.board(), recent), QStringList{QStringLiteral("chat:g-today")});
        today.open(recent, QStringLiteral("chat:g-today"));
        QCOMPARE(client.currentConversationId(), QStringLiteral("g-today"));
    }

    void testTodayPageOpensARecentSearch() {
        const QString recent = QStringLiteral("recent");
        ZaloClient client;
        seedFriendsForToday(client);
        client.setGroupForTesting(QStringLiteral("g-today"), QStringLiteral("Fixture Team"), QString());
        for (const char* word : {"fixture one", "fixture two", "fixture three", "fixture four"})
            client.recentSearches()->addKeyword(QLatin1String(word), QString());
        for (const char* chat : {"u-today-0", "u-today-1", "u-today-2", "g-today"}) client.recentSearches()->addChat(QLatin1String(chat));
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 760));
        QVERIFY(window != nullptr);
        const auto openToday = [&]() {
            client.setCurrentNavigationTab(QStringLiteral("contacts"));
            client.contactModel()->setCategoryFilter(QStringLiteral("today"));
            TestSupport::waitForUiSettled(window, 400);
            return window->findChild<Zalos::Core::Paint::PeopleBoardItem*>(QStringLiteral("friendsTodayBoard"));
        };
        const auto press = [window](Zalos::Core::Paint::PersonCellItem* cell) {
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, cell->mapToScene(QPointF(30, 40)).toPoint());
        };
        const auto findCell = [&recent](Zalos::Core::Paint::PeopleBoardItem* board, const QString& id) {
            const auto cells = board->cellsForTesting(recent);
            const auto found = std::ranges::find_if(cells, [&id](const auto* cell) { return cell->person().uid == id; });
            return found == cells.cend() ? nullptr : *found;
        };
        auto* board = openToday();
        QVERIFY(board != nullptr && findCell(board, QStringLiteral("chat:g-today")) != nullptr);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_contacts_today_recent.png"));

        auto* input = window->findChild<QQuickItem*>(QStringLiteral("sidebarSearchInput"));
        QVERIFY(input != nullptr);
        auto* word = findCell(board, QStringLiteral("word:fixture four"));
        QVERIFY(word != nullptr);
        press(word);
        QTRY_COMPARE(input->property("text").toString(), QStringLiteral("fixture four"));
        QCOMPARE(client.currentNavigationTab(), QStringLiteral("messages"));
        QVERIFY(input->hasActiveFocus());

        board = openToday();
        QVERIFY(board != nullptr);
        press(findCell(board, QStringLiteral("chat:g-today")));
        QTRY_COMPARE(client.currentConversationId(), QStringLiteral("g-today"));

        window->resize(window->minimumWidth(), 760);
        QTRY_VERIFY(!input->isVisible());
        client.startSearch(QStringLiteral("fixture one"));
        QTRY_COMPARE(input->property("text").toString(), QStringLiteral("fixture one"));
        QTRY_VERIFY(input->isVisible() && input->hasActiveFocus());
        QVERIFY(client.currentConversationId().isEmpty());
    }

    void testProfileShowsSinceWhenYouChat() {
        ZaloClient client;
        client.setAppLanguage(QStringLiteral("vi"));
        seedFriendsForToday(client);
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 760));
        QVERIFY(window != nullptr);
        const QString uid = QStringLiteral("u-today-4");
        client.viewProfile(uid);
        const auto field = [window](const char* name) { return window->findChild<QQuickItem*>(QLatin1String(name)); };
        QTRY_VERIFY(field("profileChattedSince") != nullptr && field("profileChattedSince")->isVisible());
        const qint64 firstTs = client.friendBook()->activity(uid).firstTs;
        const QString value = field("profileChattedSince")->property("value").toString();
        QVERIFY2(value.startsWith(QDateTime::fromMSecsSinceEpoch(firstTs).toString(QStringLiteral("M/yyyy")) + QStringLiteral(" (300 ")), qPrintable(value));

        QCOMPARE(field("profileInfoTitle")->property("text").toString(), QStringLiteral("Thông tin cá nhân"));
        QVERIFY(field("profileInfoTitle")->isVisible());
        QVERIFY(field("profileReportAbuse")->isVisible());
        QVERIFY(field("profileBlockUser")->isVisible());
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_profile_friend.png"));

        client.viewProfile(QStringLiteral("u-today-0"));
        QTRY_VERIFY(!field("profileChattedSince")->isVisible());
        client.ui()->setShowUserProfileModal(false);
    }

    void testProfileNeverNeedsScrolling() {
        const QString peer = QStringLiteral("u-peer");
        const QString me = QStringLiteral("u-me");
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/social/friend/getprofiles/v2"))) return TestSupport::jsonEnvelope(1);
            return TestSupport::jsonEnvelope(0, QJsonObject{{"changed_profiles", QJsonObject{{peer + "_0", QJsonObject{
                {"displayName", QStringLiteral("Fixture Peer")}, {"gender", 1}, {"sdob", QStringLiteral("02/03/1994")},
                {"status", QStringLiteral("Fixture status line\n").repeated(4) + QStringLiteral("long words ").repeated(6)}}}}}});
        });
        ZaloClient client;
        ThemeManager themeMgr;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(me);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(me));
        client.setFriendsForTesting({peer});
        client.friendBook()->load();
        client.friendBook()->setActivityForTesting({{peer, {1234, 1700000000000LL, 1700000002000LL}}});
        client.viewProfile(peer);
        QTRY_VERIFY(!client.profile()->bio().isEmpty() && !client.profile()->loading());
        QVariantList groups;
        for (int i = 0; i < 9; ++i)
            groups.append(QVariantMap{{"id", QStringLiteral("g-%1").arg(i)}, {"name", QStringLiteral("Fixture Group %1").arg(i)},
                                      {"avatar", QString()}, {"memberCount", 10}});
        client.profile()->setRelatedGroupsForTesting(groups);

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        const auto field = [window](const char* name) { return window->findChild<QQuickItem*>(QLatin1String(name)); };
        QTRY_VERIFY(field("profileCard") != nullptr && field("mutualGroupsBox") != nullptr && field("profileFooter") != nullptr);
        const auto fits = [&](const char* last) {
            auto* card = field("profileCard");
            const QRectF shown = card->mapRectToScene(QRectF(0, 0, card->width(), card->height()));
            const QRectF bottom = field(last)->mapRectToItem(card, QRectF(0, 0, field(last)->width(), field(last)->height()));
            return shown.top() >= 0 && shown.bottom() <= window->height() && bottom.height() > 0 && bottom.bottom() <= card->height();
        };
        for (const int pct : {75, 100, 125, 150}) {
            themeMgr.setInterfaceScalePercent(pct);
            for (const int height : {qRound(420 * ThemeManager::scaleFactorForPercent(pct)) + 1, 680, 1000}) {
                window->resize(1040, qMax(height, window->minimumHeight()));
                for (const bool expanded : {false, true}) {
                    field("mutualGroupsBox")->setProperty("mutualExpanded", expanded);
                    TestSupport::waitForUiSettled(window, 260);
                    const QString what = QStringLiteral("scale %1 height %2 expanded %3").arg(pct).arg(height).arg(expanded);
                    QVERIFY2(fits("profileFooter"), qPrintable(what));
                    if (!expanded) window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_profile_%1_%2.png").arg(pct).arg(height));
                    if (pct == 100 && height == 1000) {
                        QCOMPARE(field("mutualGroupsBox")->property(expanded ? "expandedRows" : "collapsedRows").toInt(), expanded ? 5 : 3);
                        QCOMPARE(field("profileCard")->scale(), 1.0);
                        const auto avatars = field("profileCard")->findChildren<Zalos::Core::Paint::AvatarItem*>();
                        QVERIFY(!avatars.isEmpty());
                        const auto* avatar = avatars.first();
                        const QImage shot = window->grabWindow();
                        const auto colorAt = [&](qreal x) { return shot.pixelColor((avatar->mapToScene(QPointF(x, avatar->height() / 2.0)) * shot.devicePixelRatio()).toPoint()); };
                        QCOMPARE(colorAt(avatar->width() - 4), colorAt(4));
                    }
                }
            }
        }
        themeMgr.setInterfaceScalePercent(100);
        client.ui()->setShowUserProfileModal(false);
    }

    void testProfileStatusSitsBesideAvatarWithoutOverflowingTop() {
        const QString peer = QStringLiteral("u-status-peer");
        const QString me = QStringLiteral("u-me");
        QString currentStatus;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/social/friend/getprofiles/v2"))) return TestSupport::jsonEnvelope(1);
            return TestSupport::jsonEnvelope(0, QJsonObject{{"changed_profiles", QJsonObject{{peer + "_0", QJsonObject{
                {"displayName", QStringLiteral("Fixture Status Peer")}, {"gender", 1}, {"sdob", QStringLiteral("02/03/1994")},
                {"status", currentStatus}}}}}});
        });
        ZaloClient client;
        ThemeManager themeMgr;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(me);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(me));
        client.setFriendsForTesting({peer});

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        const auto field = [window](const char* name) { return window->findChild<QQuickItem*>(QLatin1String(name)); };

        currentStatus.clear();
        client.viewProfile(peer);
        QTRY_VERIFY(field("profileStatusCard") != nullptr && field("profileAvatarBorder") != nullptr && field("profileBody") != nullptr);
        QTRY_VERIFY(!client.profile()->loading());
        TestSupport::waitForUiSettled(window, 260);
        QVERIFY(!field("profileStatusCard")->isVisible());

        currentStatus = QStringLiteral("Đang làm việc");
        client.viewProfile(peer);
        QTRY_VERIFY(client.profile()->bio() == currentStatus && !client.profile()->loading());
        TestSupport::waitForUiSettled(window, 260);
        auto* card = field("profileStatusCard");
        auto* avatar = field("profileAvatarBorder");
        auto* body = field("profileBody");
        QVERIFY(card->isVisible());
        for (const QQuickItem* child : card->childItems()) QVERIFY(!child->inherits("Zalos::Core::Paint::IconItem"));
        QVERIFY(card->x() >= avatar->x() + avatar->width());
        QVERIFY(card->y() >= avatar->y() - 0.5);
        QVERIFY(qAbs((card->y() + card->height() / 2.0) - (avatar->y() + avatar->height() / 2.0)) <= 1.0);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_profile_status_short.png"));

        currentStatus = QStringLiteral("Trạng thái dài để kiểm tra bố cục không bao giờ vượt lên trên mép trên của ảnh đại diện.\nDòng hai.\nDòng ba.\nDòng bốn.");
        client.viewProfile(peer);
        QTRY_VERIFY(client.profile()->bio() == currentStatus && !client.profile()->loading());
        TestSupport::waitForUiSettled(window, 260);
        QVERIFY(card->isVisible());
        QVERIFY(card->height() > avatar->height());
        QVERIFY(qAbs(card->y() - avatar->y()) <= 1.0);
        QVERIFY(body->y() >= card->y() + card->height());
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_profile_status_long.png"));

        client.ui()->setShowUserProfileModal(false);
    }

    void testTodayPageShowsPeopleAndWritesAWish() {
        ZaloClient client;
        seedFriendsForToday(client);
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1040, 680));
        QVERIFY(window != nullptr);
        client.setCurrentNavigationTab(QStringLiteral("contacts"));
        client.contactModel()->setCategoryFilter(QStringLiteral("today"));
        TestSupport::waitForUiSettled(window, 600);
        auto* board = window->findChild<Zalos::Core::Paint::PeopleBoardItem*>(QStringLiteral("friendsTodayBoard"));
        QVERIFY(board != nullptr && board->height() > 0);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_contacts_today.png"));

        const auto birthdays = board->cellsForTesting(QStringLiteral("birthday"));
        QCOMPARE(birthdays.size(), 2);
        birthdays.first()->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Right);
        QVERIFY(birthdays.last()->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Down);
        QVERIFY(board->cellsForTesting(QStringLiteral("quiet")).first()->hasActiveFocus());

        const auto quiet = board->cellsForTesting(QStringLiteral("quiet"));
        QCOMPARE(quiet.size(), 1);
        const QPoint corner = quiet.first()->mapToScene(QPointF(quiet.first()->width() - 10, 10)).toPoint();
        QTest::mouseMove(window, corner);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, corner);
        QTRY_VERIFY(board->cellsForTesting(QStringLiteral("quiet")).isEmpty());

        client.contactModel()->setSearchFilter(QStringLiteral("chi"));
        QTRY_VERIFY(window->findChild<QQuickItem*>(QStringLiteral("friendsTodayBoard")) == nullptr);
        QCOMPARE(client.contactModel()->count(), 1);
        client.contactModel()->setSearchFilter(QString());
        TestSupport::waitForUiSettled(window, 300);
        board = window->findChild<Zalos::Core::Paint::PeopleBoardItem*>(QStringLiteral("friendsTodayBoard"));
        QVERIFY(board != nullptr);

        client.setDraft(QStringLiteral("u-today-0"), QString());
        auto* someone = board->cellsForTesting(QStringLiteral("birthday")).first();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, someone->mapToScene(QPointF(30, 40)).toPoint());
        QTRY_COMPARE(client.currentConversationId(), QStringLiteral("u-today-0"));
        QCOMPARE(client.currentNavigationTab(), QStringLiteral("messages"));
        QVERIFY(client.draftFor(QStringLiteral("u-today-0")).contains(QStringLiteral("🎂")));
        TestSupport::waitForUiSettled(window, 300);
        auto* input = window->findChild<QQuickItem*>(QStringLiteral("msgInput"));
        if (input) QVERIFY(input->property("text").toString().contains(QStringLiteral("🎂")));
        client.setDraft(QStringLiteral("u-today-0"), QString());
    }
};

int runSocialTests(int argc, char** argv, int shard, int shards) {
    static const QList<QByteArray> heavy{"testProfileNeverNeedsScrolling",
                                         "testLogoutClearsComposerSuggestions",
                                         "testCompositeLookupDebouncesAndCapsRetries"};
    return runShardedSuite<TestSystemSocial>(argc, argv, shard, shards, heavy);
}

#include "test_system_social.moc"
