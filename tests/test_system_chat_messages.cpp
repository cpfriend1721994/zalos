#include "test_system_chat_support.h"
#include "core/network/message_translator.h"
#include "test_support_loopback.h"
#include "core/models/message_search_model.h"
#include "core/paint/menu_row_item.h"
#include "core/views/message_selection.h"

class TestSystemChatMessages : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testPropertyExtSizeAndColorStyles() {
        ZaloClient client;
        client.setMyUidForTesting("u-pe-me");
        auto styleOf = [&client](const QJsonObject& propertyExt, const QJsonObject& props) {
            QJsonObject msg{{"msgId", "pe1"}, {"uidFrom", "u-pe-peer"}, {"idTo", "u-pe-me"}, {"msgType", "chat.text"},
                            {"ts", "1700000000000"}, {"content", "Fixture"}, {"propertyExt", propertyExt}};
            for (auto it = props.constBegin(); it != props.constEnd(); ++it) msg.insert(it.key(), it.value());
            QStringList out;
            for (const QVariant& v : client.toMessageItemForTesting(msg, false).extra.value("styles").toList()) {
                const QVariantMap m = v.toMap();
                out << QStringLiteral("%1+%2 %3").arg(m.value("start").toInt()).arg(m.value("len").toInt()).arg(m.value("st").toString());
            }
            return out.join(QStringLiteral(" | "));
        };
        const QJsonObject none;
        QCOMPARE(styleOf(QJsonObject{{"size", 256}}, none), QStringLiteral("0+7 f_20"));
        QCOMPARE(styleOf(QJsonObject{{"size", 181}}, none), QStringLiteral("0+7 f_20"));
        QCOMPARE(styleOf(QJsonObject{{"size", 180}}, none), QStringLiteral("0+7 f_18"));
        QCOMPARE(styleOf(QJsonObject{{"size", 120}}, none), QStringLiteral("0+7 f_18"));
        QCOMPARE(styleOf(QJsonObject{{"size", 119}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"size", 86}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"size", 85}}, none), QStringLiteral("0+7 f_13"));
        QCOMPARE(styleOf(QJsonObject{{"size", 1}}, none), QStringLiteral("0+7 f_13"));
        QCOMPARE(styleOf(QJsonObject{{"size", 50}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"size", -1}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"size", 0}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"color", 0xf7b503}}, none), QStringLiteral("0+7 c_f7b503"));
        QCOMPARE(styleOf(QJsonObject{{"color", 0}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"color", -1}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"color", 0x050a19}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"size", 256}, {"color", 0xf7b503}}, none), QStringLiteral("0+7 f_20,c_f7b503"));
        QCOMPARE(styleOf(QJsonObject{{"size", 100}, {"color", 0xf7b503}}, none), QStringLiteral("0+7 c_f7b503"));
        QCOMPARE(styleOf(QJsonObject{{"size", 256}, {"color", 0x050a19}}, none), QStringLiteral("0+7 f_20"));
        QCOMPARE(styleOf(QJsonObject{{"size", 50}, {"color", -1}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"size", 256}},
                         QJsonObject{{"textProperties", QJsonObject{{"styles", QJsonArray{QJsonObject{{"start", 0}, {"len", 3}, {"st", "b"}}}}}}}),
                 QStringLiteral("0+3 b"));
    }

    void testRowsBuildOnlyTheirParts() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-parts"), QStringLiteral("Fixture Parts"), QString());
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        QVector<MessageItem> items;
        auto add = [&](const QString& id, const QString& type, const QString& text) -> MessageItem& {
            MessageItem m;
            m.id = id;
            m.cliMsgId = id;
            m.ts = now - 60000 + items.size() * 1000;
            m.messageType = type;
            m.text = text;
            m.senderId = QStringLiteral("u-parts");
            items.append(m);
            return items.last();
        };
        add(QStringLiteral("99801"), QStringLiteral("text"), QStringLiteral("Fixture first"));
        add(QStringLiteral("99802"), QStringLiteral("text"), QStringLiteral("Fixture second"));
        add(QStringLiteral("99803"), QStringLiteral("system"), QStringLiteral("Fixture notice"));
        for (int i = 0; i < 3; ++i) {
            MessageItem& photo = add(QString::number(99804 + i), QStringLiteral("image"), QString());
            photo.mediaUrl = QStringLiteral("https://example.invalid/%1.jpg").arg(i);
            photo.extra.insert(QStringLiteral("groupLayoutId"), QStringLiteral("L1"));
        }
        MessageItem& sending = add(QStringLiteral("99809"), QStringLiteral("text"), QStringLiteral("Fixture sending"));
        sending.isMine = true;
        sending.senderId = QStringLiteral("u-me");
        sending.status = QStringLiteral("sending");
        client.messageModel()->mergeMessages(QStringLiteral("u-parts"), items);
        client.selectConversation(QStringLiteral("u-parts"), QStringLiteral("Fixture Parts"), QString());

        QQmlApplicationEngine engine;
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("media", new AvatarImageProvider(false));
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1100, 900);
        TestSupport::waitForUiSettled(window, 800);
        auto* list = window->findChild<QQuickItem*>(QStringLiteral("messageList"));
        QVERIFY(list != nullptr);
        auto rowOf = [list](const QString& id) -> QQuickItem* {
            for (QQuickItem* row : list->property("contentItem").value<QQuickItem*>()->childItems())
                if (row->objectName() == QLatin1String("messageRow") && row->property("msgId").toString() == id) return row;
            return nullptr;
        };
        auto objectsIn = [&](const QString& id) {
            QQuickItem* row = rowOf(id);
            return row ? int(row->findChildren<QObject*>().size()) : -1;
        };
        std::function<QQuickItem*(QQuickItem*, const QString&)> shown = [&](QQuickItem* item, const QString& name) -> QQuickItem* {
            if (item->objectName() == name && item->isVisible()) return item;
            for (QQuickItem* child : item->childItems())
                if (QQuickItem* hit = shown(child, name)) return hit;
            return nullptr;
        };
        QTRY_VERIFY(rowOf(QStringLiteral("99801")) != nullptr && rowOf(QStringLiteral("99806")) != nullptr);
        QVERIFY2(objectsIn(QStringLiteral("99802")) < 110, qPrintable(QString::number(objectsIn(QStringLiteral("99802")))));
        QVERIFY2(objectsIn(QStringLiteral("99803")) < 65, qPrintable(QString::number(objectsIn(QStringLiteral("99803")))));
        QCOMPARE(rowOf(QStringLiteral("99805"))->height(), 0.0);
        QVERIFY2(objectsIn(QStringLiteral("99805")) < 40, qPrintable(QString::number(objectsIn(QStringLiteral("99805")))));

        client.messageModel()->removeMessage(QStringLiteral("u-parts"), QStringLiteral("99804"));
        QTRY_VERIFY(rowOf(QStringLiteral("99805")) != nullptr && rowOf(QStringLiteral("99805"))->height() > 60);

        QQuickItem* sent = rowOf(QStringLiteral("99809"));
        QVERIFY(sent != nullptr);
        QTRY_COMPARE(sent->property("sendOpacity").toDouble(), 1.0);
        QTRY_COMPARE(sent->property("sendRise").toDouble(), 0.0);

        QQuickItem* row = rowOf(QStringLiteral("99802"));
        QVERIFY(shown(row, QStringLiteral("selectionOverlay")) == nullptr);
        row->setProperty("swipeOffset", 40.0);
        row->setProperty("swipeReturning", true);
        QTRY_COMPARE(row->property("swipeOffset").toDouble(), 0.0);
        const qreal plainHeight = row->height();
        row->setProperty("selectionMode", true);
        row->setProperty("selected", true);
        QQuickItem* overlay = nullptr;
        QTRY_VERIFY((overlay = shown(row, QStringLiteral("selectionOverlay"))) != nullptr);
        QCOMPARE(overlay->size(), row->size());
        QCOMPARE(row->height(), plainHeight);
        row->setProperty("selectionMode", false);
        QTRY_VERIFY(shown(row, QStringLiteral("selectionOverlay")) == nullptr);

        client.messageModel()->setStatus(QStringLiteral("u-parts"), QStringLiteral("99809"), QStringLiteral("failed"));
        QQuickItem* resend = nullptr;
        QTRY_VERIFY((resend = shown(sent, QStringLiteral("resendStatus"))) != nullptr);
        TestSupport::waitForUiSettled(window, 300);
        const QRectF link = resend->mapRectToScene(resend->boundingRect());
        const QRectF failedRow = sent->mapRectToScene(sent->boundingRect());
        QVERIFY(link.width() > 40);
        QVERIFY(failedRow.contains(link));
        const int before = client.messageModel()->rowCount();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPointF(link.right() - 8, link.center().y()).toPoint());
        QTRY_VERIFY(rowOf(QStringLiteral("99809")) == nullptr);
        QTRY_COMPARE(client.messageModel()->rowCount(), before);
        QVERIFY(client.messageModel()->message(QStringLiteral("u-parts"), QStringLiteral("99809")).id.isEmpty());
    }

    void testGroupSenderNamesResolveAtDisplayTime() {
        ZaloClient client;
        client.setMyUidForTesting("u-gs-me");
        client.applyGroupInfoForTesting(QJsonObject{{"g-gs", QJsonObject{{"name", "Fixture Sender Group"}, {"totalMember", 3}}}});
        emit client.apiClient()->session()->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "9951"}, {"cliMsgId", "9951"}, {"uidFrom", "u-gs-1"}, {"idTo", "g-gs"}, {"msgType", "webchat"},
            {"content", "fixture group hello"}, {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}}, true, true);
        client.selectConversation("g-gs", "Fixture Sender Group", "");
        auto* m = client.messageModel();
        QCOMPARE(m->rowCount(), 1);
        QVERIFY(m->data(m->index(0), MessageModel::SenderNameRole).toString().isEmpty());
        QVERIFY(client.isUserLookupPendingForTesting("u-gs-1"));
        QSignalSpy changed(m, &QAbstractItemModel::dataChanged);
        client.setUserForTesting("u-gs-1", "Fixture Member", "https://example.com/a.png");
        QVERIFY(changed.count() >= 1);
        QCOMPARE(m->data(m->index(0), MessageModel::SenderNameRole).toString(), QString("Fixture Member"));
        QCOMPARE(m->data(m->index(0), MessageModel::SenderAvatarRole).toString(), QString("https://example.com/a.png"));
    }

    void testLocationMessageCard() {
        ZaloClient client;
        client.setAppLanguage("vi");
        auto parse = [&client](const QJsonObject& params, const QString& title) {
            QJsonObject content{{"params", QString::fromUtf8(QJsonDocument(params).toJson(QJsonDocument::Compact))}};
            if (!title.isEmpty()) content.insert("title", title);
            return client.toMessageItemForTesting(QJsonObject{
                {"msgId", "9961"}, {"uidFrom", "u-loc-1"}, {"idTo", "u-loc-me"}, {"msgType", "chat.location.new"},
                {"ts", "1700000000000"}, {"content", content}}, false);
        };
        const MessageItem a = parse(QJsonObject{{"latitude", "10.762622"}, {"longitude", "106.660172"},
                                                {"description", "Fixture street"}}, "Fixture place");
        QCOMPARE(a.messageType, QString("location"));
        QCOMPARE(a.text, QString("Fixture place"));
        QCOMPARE(a.href, QString("https://www.google.com/maps?q=10.762622,106.660172"));
        QCOMPARE(a.extra.value("desc").toString(), QString("Fixture street"));
        const MessageItem b = parse(QJsonObject{{"latitude", 21.0285}, {"longitude", 105.8542}}, "");
        QCOMPARE(b.text, QString::fromUtf8("Vị trí được chia sẻ"));
        QCOMPARE(b.extra.value("coords").toString(), QString("21.028500, 105.854200"));
        const MessageItem c = parse(QJsonObject{{"latitude", "abc"}}, "");
        QVERIFY(c.href.isEmpty());
        QVERIFY(ZaloClient::isReparsedOnLoad("chat.location.new"));
    }

    void testMessageTranslationFlow() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("ChatTranslationBlock|ChatMessageMenu|ChatMessageRow|bound component")));
        TestSupport::LoopbackApi api([](const auto&) {
            return QByteArray(R"({"sentences":[{"trans":"Cuộc họp mẫu bắt đầu lúc chín giờ ngày mai."}],"src":"en"})");
        });
        Zalos::Core::AppSettings::removeKey(QStringLiteral("settings/messageTranslation"));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-tr"), QStringLiteral("Fixture Sender"), QString());
        auto* translator = client.translator();
        translator->setEndpointsForTesting(QUrl(api.baseUrl()), QUrl(api.baseUrl()));
        const QString text = QStringLiteral("The fixture meeting starts at nine tomorrow.");
        emit client.apiClient()->session()->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "99710"}, {"cliMsgId", "99710"}, {"uidFrom", "u-tr"}, {"idTo", "u-me"}, {"msgType", "webchat"},
            {"content", text}, {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}}, false, true);
        client.selectConversation(QStringLiteral("u-tr"), QStringLiteral("Fixture Sender"), QString());

        QQmlApplicationEngine engine;
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("media", new AvatarImageProvider(false));
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1100, 700);
        TestSupport::waitForUiSettled(window, 800);
        QCOMPARE(client.messageModel()->rowCount(), 1);
        auto visibleItem = [window](const QString& name) -> QQuickItem* {
            const auto items = window->findChildren<QQuickItem*>(name);
            for (QQuickItem* item : items) if (item->isVisible()) return item;
            QList<QQuickItem*> queue{window->contentItem()};
            while (!queue.isEmpty()) {
                QQuickItem* item = queue.takeFirst();
                if (item->objectName() == name && item->isVisible()) return item;
                queue.append(item->childItems());
            }
            return nullptr;
        };
        QQuickItem* row = visibleItem(QStringLiteral("messageRow"));
        QVERIFY(row != nullptr);
        const qreal plainHeight = row->height();
        auto openMenu = [&]() {
            QVariant info;
            QMetaObject::invokeMethod(row, "menuInfo", Q_RETURN_ARG(QVariant, info));
            QMetaObject::invokeMethod(row, "openMessageMenuRequested", Q_ARG(QQuickItem*, row), Q_ARG(QVariant, info),
                                      Q_ARG(double, 80.0), Q_ARG(double, 10.0));
            TestSupport::waitForUiSettled(window, 400);
        };

        openMenu();
        QQuickItem* menuRow = visibleItem(QStringLiteral("menuTranslateRow"));
        QVERIFY(menuRow != nullptr);
        QCOMPARE(menuRow->property("label").toString(), QStringLiteral("Dịch"));
        window->grabWindow().save(QStringLiteral("test_translate_menu.png"));
        QMetaObject::invokeMethod(menuRow, "triggered");
        TestSupport::waitForUiSettled(window, 400);
        auto* dialog = window->findChild<QObject*>(QStringLiteral("translateConsentDialog"));
        QVERIFY(dialog != nullptr);
        QVERIFY(dialog->property("opened").toBool());
        QCOMPARE(api.total(), 0);
        window->grabWindow().save(QStringLiteral("test_translate_consent.png"));
        QMetaObject::invokeMethod(dialog, "reject");
        QCOMPARE(translator->mode(), QStringLiteral("ask"));
        TestSupport::waitForUiSettled(window, 400);

        openMenu();
        menuRow = visibleItem(QStringLiteral("menuTranslateRow"));
        QVERIFY(menuRow != nullptr);
        QMetaObject::invokeMethod(menuRow, "triggered");
        QMetaObject::invokeMethod(dialog, "accept");
        QTRY_COMPARE(translator->stateOf(QStringLiteral("99710")), QStringLiteral("done"));
        QCOMPARE(api.total(), 1);
        TestSupport::waitForUiSettled(window, 600);
        QQuickItem* translated = visibleItem(QStringLiteral("translationText"));
        QVERIFY(translated != nullptr);
        QCOMPARE(translated->property("text").toString(), QStringLiteral("Cuộc họp mẫu bắt đầu lúc chín giờ ngày mai."));
        QCOMPARE(visibleItem(QStringLiteral("translationNote"))->property("text").toString(),
                 QStringLiteral("Dịch từ tiếng Anh · Google"));
        QVERIFY(row->height() > plainHeight);
        window->grabWindow().save(QStringLiteral("test_translate_done.png"));

        openMenu();
        menuRow = visibleItem(QStringLiteral("menuTranslateRow"));
        QVERIFY(menuRow != nullptr);
        QCOMPARE(menuRow->property("label").toString(), QStringLiteral("Ẩn bản dịch"));
        QMetaObject::invokeMethod(menuRow, "triggered");
        QVERIFY(translator->stateOf(QStringLiteral("99710")).isEmpty());
        TestSupport::waitForUiSettled(window, 400);
        QVERIFY(visibleItem(QStringLiteral("translationText")) == nullptr);
        QCOMPARE(row->height(), plainHeight);

        translator->setEndpointsForTesting(QUrl(QStringLiteral("http://127.0.0.1:1")), QUrl(QStringLiteral("http://127.0.0.1:1")));
        translator->translate(QStringLiteral("99710"), text);
        QTRY_COMPARE(translator->stateOf(QStringLiteral("99710")), QStringLiteral("offline"));
        TestSupport::waitForUiSettled(window, 400);
        QVERIFY(visibleItem(QStringLiteral("translationRetry")) != nullptr);
        QVERIFY(visibleItem(QStringLiteral("translationOpenWeb")) != nullptr);
        window->grabWindow().save(QStringLiteral("test_translate_error.png"));

        translator->setEnabled(false);
        openMenu();
        QVERIFY(visibleItem(QStringLiteral("translationNote")) == nullptr);
        QVERIFY(visibleItem(QStringLiteral("menuTranslateRow")) == nullptr);
        QVERIFY(visibleItem(QStringLiteral("menuReplyRow")) != nullptr);
        Zalos::Core::AppSettings::removeKey(QStringLiteral("settings/messageTranslation"));
    }

    void testMessageTranslationCoversPhotoCaption() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("ChatTranslationBlock|ChatMessageMenu|ChatMessageRow|bound component")));
        TestSupport::LoopbackApi api([](const auto&) {
            return QByteArray(R"({"sentences":[{"trans":"Cuộc họp mẫu bắt đầu lúc chín giờ ngày mai."}],"src":"en"})");
        });
        Zalos::Core::AppSettings::removeKey(QStringLiteral("settings/messageTranslation"));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-cap"), QStringLiteral("Fixture Sender"), QString());
        auto* translator = client.translator();
        translator->setEndpointsForTesting(QUrl(api.baseUrl()), QUrl(api.baseUrl()));
        const QString caption = QStringLiteral("The fixture meeting starts at nine tomorrow.");
        const QString photo = api.baseUrl() + QStringLiteral("/fixture-photo.png");
        emit client.apiClient()->session()->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "99720"}, {"cliMsgId", "99720"}, {"uidFrom", "u-cap"}, {"idTo", "u-me"}, {"msgType", "chat.photo"},
            {"content", QJsonObject{{"thumb", photo}, {"href", photo}, {"title", caption}}},
            {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}}, false, true);
        client.selectConversation(QStringLiteral("u-cap"), QStringLiteral("Fixture Sender"), QString());

        QQmlApplicationEngine engine;
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("media", new AvatarImageProvider(false));
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1100, 700);
        TestSupport::waitForUiSettled(window, 800);
        auto visibleItem = [window](const QString& name) -> QQuickItem* {
            QList<QQuickItem*> queue{window->contentItem()};
            while (!queue.isEmpty()) {
                QQuickItem* item = queue.takeFirst();
                if (item->objectName() == name && item->isVisible()) return item;
                queue.append(item->childItems());
            }
            return nullptr;
        };
        QQuickItem* row = visibleItem(QStringLiteral("messageRow"));
        QVERIFY(row != nullptr);
        QVariant info;
        QMetaObject::invokeMethod(row, "menuInfo", Q_RETURN_ARG(QVariant, info));
        QCOMPARE(info.toMap().value(QStringLiteral("messageType")).toString(), QStringLiteral("image"));
        QMetaObject::invokeMethod(row, "openMessageMenuRequested", Q_ARG(QQuickItem*, row), Q_ARG(QVariant, info),
                                  Q_ARG(double, 80.0), Q_ARG(double, 10.0));
        TestSupport::waitForUiSettled(window, 400);
        QQuickItem* menuRow = visibleItem(QStringLiteral("menuTranslateRow"));
        QVERIFY(menuRow != nullptr);
        QMetaObject::invokeMethod(menuRow, "triggered");
        TestSupport::waitForUiSettled(window, 400);
        auto* dialog = window->findChild<QObject*>(QStringLiteral("translateConsentDialog"));
        QVERIFY(dialog != nullptr);
        QMetaObject::invokeMethod(dialog, "accept");
        QTRY_COMPARE(translator->stateOf(QStringLiteral("99720")), QStringLiteral("done"));
        TestSupport::waitForUiSettled(window, 600);
        QQuickItem* translated = visibleItem(QStringLiteral("translationText"));
        QVERIFY(translated != nullptr);
        QCOMPARE(translated->property("text").toString(), QStringLiteral("Cuộc họp mẫu bắt đầu lúc chín giờ ngày mai."));
        Zalos::Core::AppSettings::removeKey(QStringLiteral("settings/messageTranslation"));
    }

    void testPollMessageRendersInChat() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("ChatPollBlock|PollVoteDialog|bound component")));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setGroupForTesting(QStringLiteral("g-poll-ui"), QStringLiteral("Fixture Poll Group"), QString());
        client.setUserForTesting(QStringLiteral("u-voter"), QStringLiteral("Fixture Voter"), QString());
        auto* session = client.apiClient()->session();
        const QJsonObject params{{"pollId", 8801}, {"question", "Fixture poll question"},
                                 {"msg", QJsonObject{{"vi", QString::fromUtf8("%1$s tham gia cuộc bình chọn %2$s")},
                                                     {"en", "%1$s voted in the poll %2$s"}}}};
        const qint64 base = QDateTime::currentMSecsSinceEpoch() - 60000;
        QJsonArray msgs;
        for (int i = 0; i < 2; ++i) {
            const QString id = QString::number(88010 + i);
            msgs.append(QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-voter"}, {"idTo", "g-poll-ui"},
                                    {"msgType", "group.poll"}, {"ts", QString::number(base + i * 1000)},
                                    {"content", QJsonObject{{"action", i == 0 ? "create" : "vote"},
                                                            {"params", QString::fromUtf8(QJsonDocument(params).toJson(QJsonDocument::Compact))}}}});
        }
        emit session->messagesReceived(msgs, true, true);
        client.selectConversation(QStringLiteral("g-poll-ui"), QStringLiteral("Fixture Poll Group"), QString());

        QQmlApplicationEngine engine;
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("media", new AvatarImageProvider(false));
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        loadMainWindow(engine);
        auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1280, 800);
        TestSupport::waitForUiSettled(window, 800);
        QCOMPARE(client.messageModel()->rowCount(), 2);
        window->grabWindow().save(QStringLiteral("test_poll_chat.png"));
        client.polls()->openDialog(8801, QStringLiteral("g-poll-ui"));
        TestSupport::waitForUiSettled(window, 300);
        client.polls()->closeDialog();
        QTest::qWait(100);
    }

    void testPollViewAndMessages() {
        using ZC = Zalos::Core::Network::ZaloClient;
        auto person = [](const QString& uid) { return qMakePair(QStringLiteral("Fixture ") + uid, QString()); };
        const QJsonObject detail{
            {"poll_id", 501}, {"question", "Fixture question"}, {"creator", "u-creator"}, {"joined", false},
            {"closed", false}, {"allow_multi_choices", true}, {"allow_add_new_option", true},
            {"is_anonymous", false}, {"is_hide_vote_preview", false}, {"expired_time", 0}, {"num_vote", 0},
            {"options", QJsonArray{
                QJsonObject{{"option_id", 1}, {"content", "A"}, {"votes", 3}, {"voted", false},
                            {"voters", QJsonArray{"u1", "u2", "u3"}}},
                QJsonObject{{"option_id", 2}, {"content", "B"}, {"votes", 1}, {"voted", false},
                            {"voters", QJsonArray{"u1"}}}}}};
        QVariantMap v = PollBoard::buildView(detail, "u-me", false, 1000, person);
        QCOMPARE(v.value("total_votes").toInt(), 4);
        QCOMPARE(v.value("voter_count").toInt(), 3);
        QCOMPARE(v.value("action").toString(), QStringLiteral("vote"));
        QVERIFY(v.value("can_vote").toBool());
        QVERIFY(v.value("can_add_option").toBool());
        QVERIFY(v.value("can_view_voters").toBool());
        QVERIFY(!v.value("can_manage").toBool());
        const QVariantMap a = v.value("options").toList().at(0).toMap();
        QCOMPARE(a.value("percent").toInt(), 75);
        QCOMPARE(a.value("voters").toList().size(), 3);
        QCOMPARE(a.value("preview").toList().size(), 2);
        QCOMPARE(a.value("voters").toList().at(0).toMap().value("name").toString(), QStringLiteral("Fixture u1"));

        QJsonObject joined = detail;
        joined["joined"] = true;
        QCOMPARE(PollBoard::buildView(joined, "u-me", false, 1000, person).value("action").toString(), QStringLiteral("change"));
        joined["is_hide_vote_preview"] = true;
        v = PollBoard::buildView(joined, "u-me", true, 1000, person);
        QCOMPARE(v.value("action").toString(), QStringLiteral("view"));
        QCOMPARE(v.value("lock_reason").toString(), QStringLiteral("after_vote"));
        QVERIFY(!v.value("can_vote").toBool());
        QVERIFY(v.value("can_manage").toBool());

        QJsonObject hidden = detail;
        hidden["is_hide_vote_preview"] = true;
        v = PollBoard::buildView(hidden, "u-me", false, 1000, person);
        QVERIFY(v.value("hide_results").toBool());
        QVERIFY(!v.value("can_view_voters").toBool());
        QVERIFY(v.value("can_vote").toBool());

        QJsonObject anonymous = detail;
        anonymous["is_anonymous"] = true;
        QVERIFY(!PollBoard::buildView(anonymous, "u-me", false, 1000, person).value("can_view_voters").toBool());

        QJsonObject expired = detail;
        expired["expired_time"] = 999;
        v = PollBoard::buildView(expired, "u-me", false, 1000, person);
        QVERIFY(v.value("expired").toBool());
        QCOMPARE(v.value("lock_reason").toString(), QStringLiteral("expired"));
        QCOMPARE(v.value("action").toString(), QStringLiteral("view"));
        QJsonObject closed = detail;
        closed["closed"] = true;
        QCOMPARE(PollBoard::buildView(closed, "u-me", false, 1000, person).value("lock_reason").toString(), QStringLiteral("closed"));

        QCOMPARE(PollBoard::draftCode("", {"A", "B"}), QStringLiteral("question"));
        QCOMPARE(PollBoard::draftCode(QString(201, 'q'), {"A", "B"}), QStringLiteral("question_length"));
        QCOMPARE(PollBoard::draftCode("Q", {"A", ""}), QStringLiteral("min_options"));
        QCOMPARE(PollBoard::draftCode("Q", {"A", " a "}), QStringLiteral("duplicate"));
        QCOMPARE(PollBoard::draftCode("Q", {"A", QString(121, 'x')}), QStringLiteral("option_length"));
        QStringList many;
        for (int i = 0; i < 31; ++i) many << QString::number(i);
        QCOMPARE(PollBoard::draftCode("Q", many), QStringLiteral("max_options"));
        QVERIFY(PollBoard::draftCode("Q", {"A", "B"}).isEmpty());
        QCOMPARE(PollBoard::templateText(QStringLiteral("%1$s tham gia cuộc bình chọn %2$s")),
                 QStringLiteral("tham gia cuộc bình chọn"));

        ZC client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        auto pollMsg = [](const char* id, const char* action, const QJsonObject& params) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-voter"}, {"idTo", "g-poll"},
                               {"msgType", "group.poll"}, {"ts", QString::number(1700000000000LL + QByteArray(id).toLongLong())},
                               {"content", QJsonObject{{"action", action},
                                                       {"params", QString::fromUtf8(QJsonDocument(params).toJson(QJsonDocument::Compact))}}}};
        };
        const QJsonObject createParams{{"pollId", 77}, {"question", "Fixture Q"}};
        const QJsonObject voteParams{{"pollId", 77}, {"question", "Fixture Q"}, {"isAnonymous", true},
                                     {"msg", QJsonObject{{"vi", QString::fromUtf8("Có thành viên tham gia cuộc bình chọn %2$s")},
                                                         {"en", "A member voted in the poll %2$s"}}}};
        const auto created = client.toMessageItemForTesting(pollMsg("9001", "create", createParams), true);
        QCOMPARE(created.messageType, QStringLiteral("poll"));
        QCOMPARE(created.pollData.value("poll_id").toLongLong(), 77LL);
        QVERIFY(!created.extra.contains("pollEvent"));
        QCOMPARE(created.extra.value("pollTextVi").toString(), QString::fromUtf8("tạo cuộc bình chọn mới"));
        const auto voted = client.toMessageItemForTesting(pollMsg("9002", "vote", voteParams), true);
        QCOMPARE(voted.messageType, QStringLiteral("poll"));
        QCOMPARE(voted.extra.value("pollEvent").toString(), QStringLiteral("vote"));
        QVERIFY(voted.extra.value("pollAnonActor").toBool());
        QCOMPARE(voted.extra.value("pollTextVi").toString(), QString::fromUtf8("tham gia cuộc bình chọn"));
        QCOMPARE(voted.extra.value("pollTextEn").toString(), QStringLiteral("voted in the poll"));

        MessageModel model;
        model.mergeMessages("g-poll", {created});
        QVERIFY(model.threadOf("g-poll").at(0).pollCard);
        model.mergeMessages("g-poll", {voted});
        QVERIFY(!model.threadOf("g-poll").at(0).pollCard);
        QVERIFY(model.threadOf("g-poll").at(1).pollCard);
    }

    void testMessageStreamFeatures() {
        MessageModel model;
        MessageItem mine;
        mine.id = "stream-1"; mine.cliMsgId = "cli-stream-1"; mine.senderId = "u-me";
        mine.text = "Thử nghiệm tin nhắn hệ thống tiếng Việt"; mine.isMine = true; mine.ts = 100;
        MessageItem partner;
        partner.id = "stream-2"; partner.cliMsgId = "cli-stream-2"; partner.senderId = "u-partner";
        partner.text = "Tin nhắn phản hồi từ đối tác"; partner.ts = 200;
        MessageItem att;
        att.id = "stream-3"; att.cliMsgId = "cli-stream-3"; att.senderId = "u-me"; att.messageType = "image";
        att.text = "bang_gia_gpu.png"; att.mediaUrl = "https://cdn.example.com/gpu.png"; att.isMine = true; att.ts = 300;
        model.loadConversation("stream-conv");
        model.mergeMessages("stream-conv", {mine, partner, att});
        QCOMPARE(model.rowCount(), 3);

        QModelIndex idxText = model.index(0);
        QCOMPARE(model.data(idxText, MessageModel::TextRole).toString(), "Thử nghiệm tin nhắn hệ thống tiếng Việt");
        QCOMPARE(model.data(idxText, MessageModel::IsMineRole).toBool(), true);

        QModelIndex idxContact = model.index(1);
        QCOMPARE(model.data(idxContact, MessageModel::IsMineRole).toBool(), false);

        QModelIndex idxAtt = model.index(2);
        QCOMPARE(model.data(idxAtt, MessageModel::MessageTypeRole).toString(), "image");
        QCOMPARE(model.data(idxAtt, MessageModel::TextRole).toString(), "bang_gia_gpu.png");
        QCOMPARE(model.data(idxAtt, MessageModel::MediaUrlRole).toString(), "https://cdn.example.com/gpu.png");
    }

    void testRealMessageInteraction() {
        ZaloClient client;
        client.selectConversation("vp-8t10", "Võ Thị Sáu", "");
        QCOMPARE(client.currentConversationId(), QString("vp-8t10"));

        MessageModel* msgModel = client.messageModel();
        int initialCount = msgModel->rowCount();

        client.sendMessage("Xin chào bạn!");
        QCOMPARE(msgModel->rowCount(), initialCount + 1);

        QModelIndex lastIdx = msgModel->index(msgModel->rowCount() - 1);
        QCOMPARE(msgModel->data(lastIdx, MessageModel::TextRole).toString(), QString("Xin chào bạn!"));
        QCOMPARE(msgModel->data(lastIdx, MessageModel::IsMineRole).toBool(), true);

        QCOMPARE(msgModel->rowCount(), initialCount + 1);
        QCOMPARE(msgModel->data(lastIdx, MessageModel::IsMineRole).toBool(), true);
        QCOMPARE(msgModel->data(lastIdx, MessageModel::TextRole).toString(), QString("Xin chào bạn!"));
    }

    void testOwnMessagesStayLastWhenClockIsBehind() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-order-me"));
        auto* session = client.apiClient()->session();
        auto wire = [](const QString& id, const QString& cliMsgId, const QString& from, const QString& to, qint64 ts) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", cliMsgId}, {"uidFrom", from}, {"idTo", to}, {"msgType", "webchat"},
                               {"content", QString(QStringLiteral("fixture ") + id)}, {"ts", QString::number(ts)}};
        };
        const qint64 serverNow = QDateTime::currentMSecsSinceEpoch() + 600000;
        emit session->messagesReceived(QJsonArray{wire("9301", "9301", "u-late", "u-order-me", serverNow),
                                                  wire("9302", "9302", "u-idle", "u-order-me", serverNow)}, false, true);
        client.selectConversation(QStringLiteral("u-late"), QStringLiteral("Fixture Late"), QString());
        auto* model = client.messageModel();
        QCOMPARE(model->threadSize(QStringLiteral("u-late")), 1);

        client.sendMessage(QStringLiteral("fixture one"));
        client.sendMessage(QStringLiteral("fixture two"));
        client.sendContactCard(QStringLiteral("u-late"), QStringLiteral("u-card"), QStringLiteral("Fixture Card"), QString());
        client.sendContactCard(QStringLiteral("u-idle"), QStringLiteral("u-card"), QStringLiteral("Fixture Card"), QString());
        const QVector<MessageItem> sent = model->threadOf(QStringLiteral("u-late"));
        QCOMPARE(sent.size(), 4);
        QCOMPARE(sent.at(0).id, QStringLiteral("9301"));
        QCOMPARE(sent.at(1).text, QStringLiteral("fixture one"));
        QCOMPARE(sent.at(2).text, QStringLiteral("fixture two"));
        QCOMPARE(sent.at(3).messageType, QStringLiteral("card"));
        QVERIFY(sent.at(1).ts > serverNow);
        QVERIFY(sent.at(1).cliMsgId.toLongLong() < serverNow);
        QCOMPARE(model->threadOf(QStringLiteral("u-idle")).constLast().messageType, QStringLiteral("card"));
        QCOMPARE(client.conversationModel()->conversation(QStringLiteral("u-late")).lastMessage.contains(QStringLiteral("Fixture Card")), true);

        model->confirmMessage(QStringLiteral("u-late"), sent.at(1).id, QStringLiteral("9303"));
        emit session->messagesReceived(QJsonArray{wire("9303", sent.at(1).cliMsgId, "0", "u-late", serverNow + 2000)}, false, false);
        emit session->messagesReceived(QJsonArray{wire("9304", sent.at(2).cliMsgId, "0", "u-late", serverNow + 3000)}, false, false);
        const QVector<MessageItem> settled = model->threadOf(QStringLiteral("u-late"));
        QCOMPARE(settled.size(), 4);
        QCOMPARE(settled.at(1).id, QStringLiteral("9303"));
        QCOMPARE(settled.at(1).ts, serverNow + 2000);
        QCOMPARE(settled.at(2).id, QStringLiteral("9304"));
        QCOMPARE(settled.at(2).ts, serverNow + 3000);
        QCOMPARE(settled.at(3).messageType, QStringLiteral("card"));
    }

    void testOwnMessageAheadOfServerClockSettles() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-order-me"));
        auto* session = client.apiClient()->session();
        auto wire = [](const QString& id, const QString& cliMsgId, const QString& from, const QString& to, qint64 ts) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", cliMsgId}, {"uidFrom", from}, {"idTo", to}, {"msgType", "webchat"},
                               {"content", QString(QStringLiteral("fixture ") + id)}, {"ts", QString::number(ts)}};
        };
        const qint64 serverNow = QDateTime::currentMSecsSinceEpoch() - 600000;
        const QString conv = QStringLiteral("u-early");
        emit session->messagesReceived(QJsonArray{wire("9401", "9401", conv, "u-order-me", serverNow)}, false, true);
        client.selectConversation(conv, QStringLiteral("Fixture Early"), QString());
        client.sendMessage(QStringLiteral("fixture ahead"));
        auto* model = client.messageModel();
        QCOMPARE(model->threadSize(conv), 2);
        const MessageItem local = model->threadOf(conv).constLast();
        QVERIFY(client.conversationModel()->lastTsOf(conv) > serverNow + 500000);
        model->confirmMessage(conv, local.id, QStringLiteral("9402"));
        emit session->messagesReceived(QJsonArray{wire("9402", local.cliMsgId, "0", conv, serverNow + 1000)}, false, false);
        QCOMPARE(model->message(conv, QStringLiteral("9402")).ts, serverNow + 1000);
        QCOMPARE(client.conversationModel()->lastTsOf(conv), serverNow + 1000);

        emit session->messagesReceived(QJsonArray{wire("9403", "9403", conv, "u-order-me", serverNow + 2000)}, false, false);
        QCOMPARE(model->threadOf(conv).constLast().id, QStringLiteral("9403"));
        QCOMPARE(client.conversationModel()->lastTsOf(conv), serverNow + 2000);
        QCOMPARE(client.conversationModel()->conversation(conv).lastMessage, QStringLiteral("fixture 9403"));
    }

    void testWebcontentSystemMessagesAndAppOnlyLinks() {
        ZaloClient client;
        client.setAppLanguage("vi");
        const QString birthdayParams = QString::fromUtf8(QJsonDocument(QJsonObject{
            {"item", QJsonObject{{"zinstantdata_id", "templateId=14030"}, {"data_type", 2}, {"version", 1}}},
            {"type", 11},
            {"customMsg", QJsonObject{{"msg", QJsonObject{
                {"en", "Celebrate Fixture Friend's birthday today (01/01) with your best wishes!"},
                {"vi", QString::fromUtf8("Hôm nay (01/01) là sinh nhật của Fixture Friend, hãy gửi một lời chúc!")}}},
                {"highLightsV2", QJsonArray{}}}}}).toJson(QJsonDocument::Compact));
        const QString noticeParams = QString::fromUtf8(QJsonDocument(QJsonObject{
            {"item", QJsonObject{{"zinstantdata_id", "templateId=99999"}}},
            {"type", 5},
            {"customMsg", QJsonObject{{"msg", QJsonObject{{"en", "Fixture notice"},
                                                          {"vi", QString::fromUtf8("Fixture thông báo")}}}}}}).toJson(QJsonDocument::Compact));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        auto msg = [](const QString& id, qint64 ts, const QJsonObject& content) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-sys-fixture"}, {"idTo", "u-me"},
                               {"msgType", "chat.webcontent"}, {"content", content}, {"ts", QString::number(ts)}};
        };
        emit client.apiClient()->session()->messagesReceived(QJsonArray{
            msg("7101", now - 2000, QJsonObject{{"title", "Celebrate Fixture Friend's birthday today (01/01) with your best wishes!"},
                                                {"href", ""}, {"params", birthdayParams}}),
            msg("7102", now - 1000, QJsonObject{{"title", "Fixture notice"}, {"href", ""}, {"params", noticeParams}})},
            false, true);
        client.selectConversation("u-sys-fixture", "Fixture Friend", "");
        auto* m = client.messageModel();
        QCOMPARE(m->rowCount(), 2);
        QCOMPARE(m->data(m->index(0), MessageModel::MessageTypeRole).toString(), QString("ecard"));
        QVERIFY(m->data(m->index(0), MessageModel::TextRole).toString().startsWith(QString::fromUtf8("Hôm nay (01/01)")));
        const QVariantMap extra = m->data(m->index(0), MessageModel::ExtraRole).toMap();
        QCOMPARE(extra.value("ecardType").toString(), QString("1"));
        QVERIFY(extra.value("suggestStickers").toBool());
        QCOMPARE(m->data(m->index(1), MessageModel::MessageTypeRole).toString(), QString("link"));
        QCOMPARE(m->data(m->index(1), MessageModel::TextRole).toString(), QString::fromUtf8("Fixture thông báo"));
        QVERIFY(m->data(m->index(1), MessageModel::HrefRole).toString().isEmpty());

        client.setMyUidForTesting("u-me");
        auto parse = [&client](const QJsonObject& params, const QString& title) {
            return client.toMessageItemForTesting(QJsonObject{
                {"msgId", "7201"}, {"uidFrom", "u-sys-fixture"}, {"idTo", "g-fixture"}, {"msgType", "chat.webcontent"},
                {"ts", "1700000000000"},
                {"content", QJsonObject{{"title", title}, {"href", ""},
                                        {"params", QString::fromUtf8(QJsonDocument(params).toJson(QJsonDocument::Compact))}}}},
                true);
        };
        const MessageItem reminder = parse(QJsonObject{
            {"type", 2}, {"item", QJsonObject{{"zinstantdata_id", "templateId=11366"}}},
            {"customMsg", QJsonObject{
                {"msg", QJsonObject{{"vi", QString::fromUtf8("%1$s đã tạo nhắc hẹn mới cho %2$s %3$s")}}},
                {"highLightsV2", QJsonArray{QJsonObject{{"dpn", "Fixture Member"}, {"uid", "u-other"}},
                                            QJsonObject{{"dpn", "Fixture Me"}, {"uid", "u-me"}}}}}},
            {"actions", QJsonArray{QJsonObject{{"actionType", "action.open.calendar.event"},
                                               {"actionData", QJsonObject{{"eventId", "8801"}}}}}}}, "Fixture title");
        QCOMPARE(reminder.messageType, QString("system"));
        QCOMPARE(reminder.text, QString::fromUtf8("Fixture Member đã tạo nhắc hẹn mới cho Bạn"));
        QCOMPARE(reminder.extra.value("reminderEventId").toString(), QString("8801"));
        QCOMPARE(parse(QJsonObject{{"type", 6}}, "You became group member").text,
                 QString::fromUtf8("Bạn đã trở thành thành viên của nhóm"));
        QCOMPARE(parse(QJsonObject{{"type", 6}}, "You just created the group").text, QString::fromUtf8("Bạn vừa tạo nhóm"));
        const MessageItem owner = parse(QJsonObject{{"type", 19}}, "You were appointed as new group owner");
        QCOMPARE(owner.messageType, QString("system"));
        QCOMPARE(owner.text, QString::fromUtf8("Bạn được bổ nhiệm làm trưởng nhóm"));
        QCOMPARE(parse(QJsonObject{{"type", 34}}, "Fixture safety").messageType, QString("system"));
        QCOMPARE(parse(QJsonObject{{"type", 77}}, "").text,
                 QString::fromUtf8("Tin nhắn chưa hỗ trợ hiển thị trên phiên bản hiện tại"));
        QCOMPARE(parse(QJsonObject{{"type", 77}}, "Fixture other").text, QString("Fixture other"));

        auto parseOne = [&client](const QString& msgType, const QJsonValue& content, qint64 ttl) {
            QJsonObject raw{{"msgId", "7301"}, {"uidFrom", "u-oa-fixture"}, {"idTo", "u-me"}, {"msgType", msgType},
                            {"ts", "1700000000000"}, {"content", content}};
            if (ttl > 0) raw.insert("ttl", ttl);
            return client.toMessageItemForTesting(raw, false);
        };
        const MessageItem oaNotice = parseOne("chat.webcontent", QJsonObject{
            {"title", "Fixture OA title"}, {"description", "Fixture OA body"}, {"href", ""},
            {"params", QString::fromUtf8(QJsonDocument(QJsonObject{{"type", 2}}).toJson(QJsonDocument::Compact))}}, 17459000);
        QCOMPARE(oaNotice.messageType, QString("link"));
        QVERIFY(oaNotice.href.isEmpty());
        QCOMPARE(oaNotice.text, QString("Fixture OA title"));
        QCOMPARE(oaNotice.extra.value("desc").toString(), QString("Fixture OA body"));
        QVERIFY(!oaNotice.extra.contains("expireOn"));
        const MessageItem oaList = parseOne("chat.list.action", QJsonObject{
            {"title", "Fixture login notice"}, {"description", "Fixture device line"}, {"href", ""},
            {"action", "action.open.logindevices"}, {"type", "l.a.header.only"}}, 0);
        QCOMPARE(oaList.messageType, QString("link"));
        QCOMPARE(oaList.extra.value("desc").toString(), QString("Fixture device line"));
        const QJsonObject tmplParams{{"type", 2}, {"customMsg", QJsonObject{{"msg", QJsonObject{
            {"vi", "Fixture headline"}, {"en", "Fixture headline"}}}}}};
        const MessageItem tmpl = parseOne("chat.webcontent", QJsonObject{
            {"title", ""}, {"description", "Fixture template summary"}, {"thumb", "https://example.invalid/tmpl.jpg"},
            {"href", "https://example.invalid/tmpl"},
            {"params", QString::fromUtf8(QJsonDocument(tmplParams).toJson(QJsonDocument::Compact))}}, 0);
        QCOMPARE(tmpl.messageType, QString("link"));
        QCOMPARE(tmpl.text, QString("Fixture headline"));
        QCOMPARE(tmpl.extra.value("desc").toString(), QString("Fixture template summary"));
        QCOMPARE(tmpl.mediaUrl, QString("https://example.invalid/tmpl.jpg"));
        const MessageItem plainLink = parseOne("chat.webcontent", QJsonObject{
            {"title", "Fixture article"}, {"description", "Fixture article summary"}, {"thumbUrl", "https://example.invalid/a.jpg"},
            {"href", "https://example.invalid/article"}, {"params", "{}"}}, 0);
        QCOMPARE(plainLink.messageType, QString("link"));
        QCOMPARE(plainLink.mediaUrl, QString("https://example.invalid/a.jpg"));
        QCOMPARE(plainLink.extra.value("desc").toString(), QString("Fixture article summary"));
        QCOMPARE(client.toMessageItemForTesting(QJsonObject{
            {"msgId", "7302"}, {"uidFrom", "u-oa-fixture"}, {"idTo", "g-fixture"}, {"msgType", "chat.list.action"},
            {"ts", "1700000000000"}, {"content", QJsonObject{{"title", "Fixture group line"}, {"href", ""}}}}, true).messageType,
            QString("system"));
        auto customParams = [](int type, const QString& tpl, const QString& vi) {
            return QString::fromUtf8(QJsonDocument(QJsonObject{{"type", type}, {"item", QJsonObject{{"zinstantdata_id", tpl}}},
                {"customMsg", QJsonObject{{"msg", QJsonObject{{"vi", vi}}}}}}).toJson(QJsonDocument::Compact));
        };
        const MessageItem accepted = parseOne("chat.webcontent", QJsonObject{{"title", "Fixture"}, {"href", ""},
            {"params", customParams(9, "", QString::fromUtf8("Fixture Friend đã đồng ý kết bạn"))}}, 0);
        QCOMPARE(accepted.messageType, QString("system"));
        const MessageItem order = parseOne("chat.webcontent", QJsonObject{{"title", "Fixture"}, {"href", ""},
            {"params", customParams(27, "templateId=10904", QString::fromUtf8("Fixture greeting\nFixture order line"))}}, 0);
        QCOMPARE(order.messageType, QString("link"));
        QCOMPARE(order.text, QString("Fixture greeting"));
        QCOMPARE(order.extra.value("desc").toString(), QString("Fixture order line"));
        QCOMPARE(parseOne("chat.webcontent", QJsonObject{{"title", "Fixture safety"}, {"href", ""},
            {"params", QString::fromUtf8(QJsonDocument(QJsonObject{{"type", 34}}).toJson(QJsonDocument::Compact))}}, 0).text,
            QString::fromUtf8("Zalo gửi thông báo về an toàn tài khoản của bạn"));

        QCOMPARE(ZaloOfflineStore::expiryOf(QJsonObject{{"msgType", "chat.webcontent"}, {"ttl", 86400000}}, 1000), qint64(0));
        QCOMPARE(ZaloOfflineStore::expiryOf(QJsonObject{{"msgType", "chat.list.action"}, {"ttl", 17459000}}, 1000), qint64(0));
        QCOMPARE(ZaloOfflineStore::expiryOf(QJsonObject{{"msgType", "chat.ecard"}, {"ttl", 86400000}}, 1000), qint64(0));
        QCOMPARE(ZaloOfflineStore::expiryOf(QJsonObject{{"msgType", "webchat"}, {"ttl", 60000}}, 1000), qint64(61000));
        QCOMPARE(ZaloOfflineStore::expiryOf(QJsonObject{{"msgType", "webchat"}}, 1000), qint64(0));

        QVERIFY(ZaloClient::isAppOnlyLink("https://zalo.me/v/video/1000000000000000001?source=fixture&type=0"));
        QVERIFY(ZaloClient::isAppOnlyLink("https://zalo.me/s/1000000000000000002?utm_source=fixture"));
        QVERIFY(ZaloClient::isAppOnlyLink("https://zalo.video/s/FIXTURE"));
        QVERIFY(!ZaloClient::isAppOnlyLink("https://zalo.me/g/fixture01"));
        QVERIFY(!ZaloClient::isAppOnlyLink("https://example.com/v/video/1"));
        QSignalSpy appLink(&client, &ZaloClient::appOnlyLinkRequested);
        client.openLink("https://zalo.me/v/video/1000000000000000001", "Fixture video", "");
        QCOMPARE(appLink.count(), 1);
        QCOMPARE(appLink.at(0).at(1).toString(), QString("Fixture video"));
    }

    void testZInstantMainContentCards() {
        ZaloClient client;
        client.setAppLanguage("vi");
        const QString genericVi = QString::fromUtf8("Bạn có một tin nhắn mới");
        const QJsonObject mainContent{
            {"title", QString::fromUtf8("Shop Mẫu - Ưu đãi tháng")},
            {"description", QString::fromUtf8("Giảm 20% cho đơn hàng đầu tiên")},
            {"imgUrl", "https://cdn.example.invalid/banner.jpg"},
            {"buttons", QJsonArray{QJsonObject{{"title", QString::fromUtf8("Xem ưu đãi")},
                                               {"actionUrl", "https://shop.example.invalid/offer"}}}}};
        auto bundleWith = [](const QJsonObject& main) {
            return QJsonObject{{"mainContent", main}};
        };
        auto webParams = [](const QJsonValue& bundleData, const QString& line) {
            QJsonObject item{{"zinstantdata_id", "templateId=16471"}};
            if (!bundleData.isUndefined()) item.insert("bundle_data", bundleData);
            return QString::fromUtf8(QJsonDocument(QJsonObject{
                {"type", 2}, {"item", item},
                {"customMsg", QJsonObject{{"msg", QJsonObject{{"vi", line}, {"en", line}}}}}}).toJson(QJsonDocument::Compact));
        };
        auto parseCard = [&client](const QString& params) {
            return client.toMessageItemForTesting(QJsonObject{
                {"msgId", "7401"}, {"uidFrom", "u-oa-fixture"}, {"idTo", "u-me"}, {"msgType", "chat.webcontent"},
                {"ts", "1700000000000"},
                {"content", QJsonObject{{"title", ""}, {"href", ""}, {"params", params}}}}, false);
        };
        auto expectCard = [](const MessageItem& card) {
            QCOMPARE(card.messageType, QString("link"));
            QCOMPARE(card.text, QString::fromUtf8("Shop Mẫu - Ưu đãi tháng"));
            QCOMPARE(card.extra.value("desc").toString(), QString::fromUtf8("Giảm 20% cho đơn hàng đầu tiên"));
            QCOMPARE(card.mediaUrl, QString("https://cdn.example.invalid/banner.jpg"));
            QCOMPARE(card.href, QString("https://shop.example.invalid/offer"));
            QCOMPARE(card.extra.value("actionLabel").toString(), QString::fromUtf8("Xem ưu đãi"));
        };

        const QString bundleText = QString::fromUtf8(QJsonDocument(bundleWith(mainContent)).toJson(QJsonDocument::Compact));
        expectCard(parseCard(webParams(bundleText, genericVi)));
        expectCard(parseCard(webParams(QJsonValue(bundleWith(mainContent)), genericVi)));

        const MessageItem noBundle = parseCard(webParams(QJsonValue(), genericVi));
        QCOMPARE(noBundle.messageType, QString("link"));
        QCOMPARE(noBundle.text, genericVi);
        QVERIFY(noBundle.mediaUrl.isEmpty());

        const MessageItem realLine = parseCard(webParams(QJsonValue(bundleWith(mainContent)), QString::fromUtf8("Fixture greeting")));
        QCOMPARE(realLine.text, QString("Fixture greeting"));

        for (const char* unsafe : {"javascript:alert(1)", "file:///etc/x"}) {
            QJsonObject unsafeMain = mainContent;
            unsafeMain.insert("imgUrl", unsafe);
            const MessageItem card = parseCard(webParams(QJsonValue(bundleWith(unsafeMain)), genericVi));
            QCOMPARE(card.text, QString::fromUtf8("Shop Mẫu - Ưu đãi tháng"));
            QVERIFY(card.mediaUrl.isEmpty());
        }
    }

    void testBatchOneMessageTypesAndRoster() {
        ZaloClient client;
        client.setMyUidForTesting("u-me");
        const qint64 ts = QDateTime::currentMSecsSinceEpoch();
        auto params = [](const QJsonObject& o) {
            return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
        };
        auto base = [ts](const QString& type, const QJsonValue& content) {
            return QJsonObject{{"msgId", "9101"}, {"cliMsgId", "1"}, {"uidFrom", "u-peer"}, {"idTo", "u-me"},
                               {"msgType", type}, {"content", content}, {"ts", QString::number(ts)}};
        };

        auto link = client.toMessageItemForTesting(base("chat.recommended", QJsonObject{
            {"action", "recommened.link"}, {"title", "Fixture page"}, {"description", "About the fixture"},
            {"href", "https://example.org/a"}, {"thumb", "https://example.org/t.jpg"}, {"params", "{}"}}), false);
        QCOMPARE(link.messageType, QString("link"));
        QCOMPARE(link.text, QString("Fixture page"));
        QCOMPARE(link.href, QString("https://example.org/a"));
        QCOMPARE(link.mediaUrl, QString("https://example.org/t.jpg"));
        QCOMPARE(link.extra.value("domain").toString(), QString("example.org"));
        QCOMPARE(link.extra.value("desc").toString(), QString("About the fixture"));
        QVERIFY(!link.extra.contains("linkTitle"));

        auto shared = client.toMessageItemForTesting(base("chat.recommended", QJsonObject{
            {"action", "recommened.link"}, {"title", "https://short.example.org/x1"},
            {"description", "1 Fixture Street, Fixture City"}, {"href", "https://short.example.org/x1"}, {"thumb", ""},
            {"params", params({{"mediaTitle", "Fixture Place · Hotel"}, {"src", "www.example.org"}})}}), false);
        QCOMPARE(shared.messageType, QString("link"));
        QCOMPARE(shared.text, QString("https://short.example.org/x1"));
        QCOMPARE(shared.extra.value("linkTitle").toString(), QString("Fixture Place · Hotel"));
        QCOMPARE(shared.extra.value("desc").toString(), QString("1 Fixture Street, Fixture City"));
        QCOMPARE(shared.extra.value("domain").toString(), QString("www.example.org"));

        auto call = client.toMessageItemForTesting(base("chat.recommended", QJsonObject{
            {"action", "recommened.calltime"}, {"title", "sendBubbleMessage"}, {"description", ""}, {"href", ""},
            {"thumb", ""}, {"params", params({{"calltype", 1}, {"duration", 125}, {"isCaller", 1}})}}), false);
        QCOMPARE(call.messageType, QString("call"));
        QVERIFY(call.extra.value("video").toBool());
        QVERIFY(call.extra.value("outgoing").toBool());
        QVERIFY(!call.extra.value("missed").toBool());
        QCOMPARE(call.extra.value("seconds").toInt(), 125);
        QVERIFY(!call.text.contains("sendBubbleMessage"));
        auto missed = client.toMessageItemForTesting(base("chat.recommended", QJsonObject{
            {"action", "recommened.misscall"}, {"title", "Missed call"}, {"description", ""}, {"href", ""},
            {"thumb", ""}, {"params", params({{"calltype", 0}, {"duration", 0}, {"isCaller", 0}, {"reason", 2}})}}), false);
        QCOMPARE(missed.messageType, QString("call"));
        QVERIFY(missed.extra.value("missed").toBool());
        QVERIFY(!missed.extra.value("video").toBool());

        auto calling = client.toMessageItemForTesting(base("chat.recommended", QJsonObject{
            {"action", "recommened.calling"}, {"title", "Cuộc gọi đi"}, {"description", "Cuộc gọi đi"}, {"href", ""},
            {"thumb", ""}, {"duration", 14}, {"params", "{}"}}), false);
        QCOMPARE(calling.messageType, QString("call"));
        QVERIFY(calling.extra.value("outgoing").toBool());
        QVERIFY(!calling.extra.value("missed").toBool());
        QCOMPARE(calling.extra.value("seconds").toInt(), 14);

        auto receiveCall = client.toMessageItemForTesting(base("chat.recommended", QJsonObject{
            {"action", "recommened.receivecall"}, {"title", "Cuộc gọi đến"}, {"description", "Cuộc gọi đến"}, {"href", ""},
            {"thumb", ""}, {"params", "{\"isEnableCallback\":1}"}}), false);
        QCOMPARE(receiveCall.messageType, QString("call"));
        QVERIFY(!receiveCall.extra.value("outgoing").toBool());
        QVERIFY(!receiveCall.extra.value("missed").toBool());

        auto voice = client.toMessageItemForTesting(base("chat.voice", QJsonObject{
            {"action", ""}, {"title", ""}, {"description", ""}, {"href", "https://example.org/v.aac"}, {"thumb", ""},
            {"params", params({{"duration", 12672}, {"fileSize", 1000}, {"m4a", ""}})}}), false);
        QCOMPARE(voice.messageType, QString("voice"));
        QCOMPARE(voice.href, QString("https://example.org/v.aac"));
        QCOMPARE(voice.extra.value("durationMs").toLongLong(), 12672);

        auto phoneVoice = client.toMessageItemForTesting(base("chat.voice", QJsonObject{
            {"action", ""}, {"title", ""}, {"description", ""}, {"href", "https://example.org/v.amr"}, {"thumb", ""},
            {"params", params({{"duration", 3000}, {"m4a", "https://example.org/v.aac"}})}}), false);
        QCOMPARE(phoneVoice.href, QString("https://example.org/v.aac"));

        Zalos::Core::Network::ZaloSession* voiceSession = client.apiClient()->session();
        voiceSession->handleControlsForTesting(QJsonArray{QJsonObject{{"content", QJsonObject{
            {"act_type", "voice_aac_success"}, {"fileId", "9001"},
            {"data", QJsonObject{{"5", "https://example.org/up.amr"}, {"6", "https://example.org/up.aac"}}}}}}});
        const QJsonObject voiceDone = voiceSession->earlyFileDoneForTesting(QStringLiteral("9001"));
        QCOMPARE(voiceDone.value("amr").toString(), QString("https://example.org/up.amr"));
        QCOMPARE(voiceDone.value("aac").toString(), QString("https://example.org/up.aac"));

        QJsonObject pollMsg = base("group.poll", QJsonObject{{"action", "create"}, {"title", "Q"},
                                                              {"params", params({{"pollId", 4242}})}});
        pollMsg["idTo"] = "g-fixture";
        auto poll = client.toMessageItemForTesting(pollMsg, true);
        QCOMPARE(poll.messageType, QString("poll"));
        QCOMPARE(poll.pollData.value("poll_id").toLongLong(), 4242);
        pollMsg["content"] = QJsonObject{{"action", "vote"}, {"params", params({{"pollId", 4242}})}};
        const auto pollEvent = client.toMessageItemForTesting(pollMsg, true);
        QCOMPARE(pollEvent.messageType, QString("poll"));
        QCOMPARE(pollEvent.extra.value("pollEvent").toString(), QString("vote"));

        QJsonObject mentionMsg = base("webchat", QString("@Fixture hi"));
        mentionMsg["idTo"] = "g-fixture";
        mentionMsg["mentions"] = QJsonArray{QJsonObject{{"uid", "u-peer2"}, {"pos", 0}, {"len", 8}, {"type", 0}}};
        auto mention = client.toMessageItemForTesting(mentionMsg, true);
        QCOMPARE(mention.mentions.size(), 1);
        const QString html = MessageModel::linkify(mention.text, mention.mentions);
        QVERIFY(html.contains("zalos-mention:u-peer2"));
        QVERIFY(html.contains("@Fixture"));
        QVERIFY(html.endsWith(" hi"));
        mentionMsg["mentions"] = QJsonArray{QJsonObject{{"uid", "u-x"}, {"pos", 5}, {"len", 99}}};
        QCOMPARE(client.toMessageItemForTesting(mentionMsg, true).mentions.size(), 0);

        QSignalSpy rosterSpy(&client, &ZaloClient::groupMembersChanged);
        client.applyGroupInfoForTesting(QJsonObject{{"g-fixture", QJsonObject{
            {"name", "Fixture Group"}, {"totalMember", 3}, {"creatorId", "u-owner"},
            {"adminIds", QJsonArray{"u-me"}}, {"memVerList", QJsonArray{"u-peer_0", "u-me_3", "u-owner_1"}}}}});
        QCOMPARE(rosterSpy.count(), 1);
        const QVariantList members = client.groupMembers("g-fixture");
        QCOMPARE(members.size(), 3);
        QCOMPARE(members.at(0).toMap().value("id").toString(), QString("u-owner"));
        QCOMPARE(members.at(0).toMap().value("role").toString(), QString("owner"));
        QCOMPARE(members.at(1).toMap().value("id").toString(), QString("u-me"));
        QCOMPARE(members.at(1).toMap().value("role").toString(), QString("admin"));
        QVERIFY(members.at(1).toMap().value("isMe").toBool());
        QCOMPARE(members.at(2).toMap().value("name").toString(), QString());
        QCOMPARE(client.myGroupRole("g-fixture"), QString("admin"));

        emit client.apiClient()->session()->controlReceived("group", "add_admin", QJsonObject{
            {"groupId", "g-fixture"}, {"sourceId", "u-owner"}, {"updateMembers", QJsonArray{QJsonObject{{"id", "u-peer"}}}}}, false);
        bool peerIsAdmin = false;
        for (const QVariant& m : client.groupMembers("g-fixture")) {
            if (m.toMap().value("id") == "u-peer") peerIsAdmin = m.toMap().value("role") == "admin";
        }
        QVERIFY(peerIsAdmin);

        QJsonObject own = base("webchat", QString("x"));
        own["uidFrom"] = "0";
        QJsonObject deleted = base("chat.delete", QJsonArray{});
        const auto receipts = client.deliveredCandidatesForTesting(QJsonArray{base("webchat", QString("y")), own, deleted}, false);
        QCOMPARE(receipts.size(), 1);
        QCOMPARE(receipts.value("u-peer").size(), 1);
    }

    void testSharedItemsPerKind() {
        MessageModel model;
        model.setSenderResolver([](const QString& uid) {
            const QString name = QStringLiteral("Name ") + uid;
            return qMakePair(name, QString());
        });
        QVector<MessageItem> items;
        auto add = [&items](const QString& id, const QString& type, const QString& text, const QString& href) -> MessageItem& {
            MessageItem m;
            m.id = id;
            m.messageType = type;
            m.text = text;
            m.href = href;
            m.senderId = QStringLiteral("u-kind");
            m.ts = 1700000000000LL + items.size();
            items.append(m);
            return items.last();
        };
        add("k1", "video", QString(), "https://example.org/v.mp4").mediaUrl = "https://example.org/v.jpg";
        add("k2", "image", QString(), QString()).mediaUrl = "https://example.org/i.jpg";
        add("k3", "image", QString(), QString());
        add("k4", "location", "Fixture Place", "https://example.org/map");
        add("k5", "bankcard", "Fixture Card", QString()).extra.insert("binBank", 970400);
        add("k6", "voice", "Fixture Voice", "https://example.org/a.m4a");
        add("k7", "voice", "Fixture Silent", QString());
        add("k8", "link", QString(), "https://example.org/page");
        add("k9", "text", "no address here", QString());
        add("k10", "text", "HTTP://EXAMPLE.ORG/UPPER", QString());
        add("k11", "text", "http only as a word", QString());
        add("k12", "text", "(http://example.org/y)", QString());
        add("k13", "file", "gone.pdf", "https://example.org/gone.pdf").isRecalled = true;
        model.mergeMessages("c-kind", items);
        model.loadConversation("c-kind");

        auto ids = [&model](const QString& kind, int limit = 60) {
            QStringList out;
            for (const QVariant& v : model.sharedItems(kind, limit)) out << v.toMap().value("msgId").toString();
            return out;
        };
        QCOMPARE(ids("media"), (QStringList{"k2", "k1"}));
        QCOMPARE(ids("media", 1), QStringList{"k2"});
        QCOMPARE(ids("map"), QStringList{"k4"});
        QCOMPARE(ids("bank"), QStringList{"k5"});
        QCOMPARE(ids("voice"), QStringList{"k6"});
        QCOMPARE(ids("link"), (QStringList{"k12", "k8"}));
        QVERIFY(ids("file").isEmpty());
        QVERIFY(ids("other").isEmpty());

        const QVariantMap video = model.sharedItems("media").value(1).toMap();
        QCOMPARE(video.keys(), (QStringList{"fileSize", "isVideo", "msgId", "senderName", "thumb", "ts", "url"}));
        QCOMPARE(video.value("senderName").toString(), QString("Name u-kind"));
        QCOMPARE(video.value("ts").toLongLong(), 1700000000000LL);
        QCOMPARE(model.sharedItems("bank").value(0).toMap().value("binBank").toInt(), 970400);
        QCOMPARE(model.sharedItems("link").value(0).toMap().value("url").toString(), QString("http://example.org/y"));
    }

    void testWaitingRecallIsSentWhenTheAppQuits() {
        const QString owner = QStringLiteral("u-rq-owner");
        const QString peer = QStringLiteral("u-rq-peer");
        {
            ZaloOfflineStore store;
            store.bindOwner(owner);
            store.clearCache();
        }
        const QString undoPath = QStringLiteral("/api/message/undo");
        bool hold = false;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(undoPath)) return TestSupport::jsonEnvelope(1);
            return hold ? QByteArray() : TestSupport::jsonEnvelope(0);
        });
        ZaloClient client;
        client.openOfflineCacheForTesting(owner);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(owner));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto own = [&](const char* id, int age) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "0"}, {"idTo", peer}, {"msgType", "webchat"},
                               {"content", "fixture own words"}, {"ts", QString::number(now - age)}};
        };
        emit client.apiClient()->session()->messagesReceived(QJsonArray{own("9971", 5000), own("9972", 4000)}, false, false);
        client.selectConversation(peer, QString(), QString());
        auto* removal = client.removal();

        QElapsedTimer waited;
        waited.start();
        removal->finishPending(5000);
        QVERIFY(waited.elapsed() < 1000);
        QCOMPARE(api.count(undoPath), 0);

        removal->recallMessage(QStringLiteral("9971"));
        removal->finishPending(5000);
        QCOMPARE(api.count(undoPath), 1);
        QVERIFY(client.messageModel()->message(peer, QStringLiteral("9971")).isRecalled);

        hold = true;
        removal->recallMessage(QStringLiteral("9972"));
        waited.restart();
        removal->finishPending(300);
        QVERIFY(waited.elapsed() >= 250);
        QVERIFY(waited.elapsed() < 3000);
        QCOMPARE(api.held(), 1);
        QVERIFY(!client.messageModel()->message(peer, QStringLiteral("9972")).isRecalled);
    }

    void testWaitingConversationDeleteIsSentWhenTheAppQuits() {
        const QString owner = QStringLiteral("u-dq-owner");
        {
            ZaloOfflineStore store;
            store.bindOwner(owner);
            store.clearCache();
        }
        const QString deletePath = QStringLiteral("deleteconver");
        bool hold = false;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(deletePath)) return TestSupport::jsonEnvelope(1);
            return hold ? QByteArray() : TestSupport::jsonEnvelope(0);
        });
        ZaloClient client;
        client.openOfflineCacheForTesting(owner);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(owner));
        const QString first = QStringLiteral("u-dq-first");
        const QString second = QStringLiteral("u-dq-second");
        const QString kept = QStringLiteral("u-dq-kept");
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto from = [&](const QString& peer, const char* id) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", peer}, {"idTo", "0"}, {"msgType", "webchat"},
                               {"content", "fixture words"}, {"ts", QString::number(now)}};
        };
        emit client.apiClient()->session()->messagesReceived(
            QJsonArray{from(first, "9981"), from(second, "9982"), from(kept, "9983")}, false, false);
        auto* removal = client.removal();
        auto* conversations = client.conversationModel();
        auto* store = client.offlineStore();
        QVERIFY(conversations->contains(first) && conversations->contains(second) && conversations->contains(kept));
        QTRY_COMPARE(int(store->loadMessages(second).size()), 1);

        removal->stageConversationDeletes({first, second});
        QElapsedTimer waited;
        waited.start();
        removal->finishPending(3000);
        QVERIFY(waited.elapsed() >= 1400);
        QVERIFY(waited.elapsed() < 4500);
        QCOMPARE(api.count(deletePath), 2);
        QVERIFY(!conversations->contains(first) && !conversations->contains(second));
        QVERIFY(store->loadMessages(first).isEmpty());
        QVERIFY(store->loadMessages(second).isEmpty());
        QCOMPARE(int(store->loadMessages(kept).size()), 1);

        QTest::qWait(1600);
        hold = true;
        removal->deleteConversationWithUndo(kept);
        waited.restart();
        removal->finishPending(300);
        QVERIFY(waited.elapsed() >= 250);
        QVERIFY(waited.elapsed() < 3000);
        QCOMPARE(api.held(), 1);
        QCOMPARE(int(store->loadMessages(kept).size()), 1);
    }

    void testRecallBarRecallsAtOnceOrUndoes() {
        const QString owner = QStringLiteral("u-rb-owner");
        const QString peer = QStringLiteral("u-rb-peer");
        const QString undoPath = QStringLiteral("/api/message/undo");
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            return TestSupport::jsonEnvelope(r.target.contains(undoPath) ? 0 : 1);
        });
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(owner));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto own = [&](const char* id, int age) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "0"}, {"idTo", peer}, {"msgType", "webchat"},
                               {"content", "fixture own words"}, {"ts", QString::number(now - age)}};
        };
        emit client.apiClient()->session()->messagesReceived(QJsonArray{own("9971", 5000), own("9972", 4000)}, false, false);
        client.selectConversation(peer, QStringLiteral("Fixture Peer"), QString());

        QQmlApplicationEngine engine;
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("media", new AvatarImageProvider(false));
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1000, 760);
        TestSupport::waitForUiSettled(window, 600);
        auto* bar = window->findChild<QQuickItem*>(QStringLiteral("undoRecallBar"));
        auto* undo = window->findChild<QQuickItem*>(QStringLiteral("undoRecallButton"));
        auto* immediate = window->findChild<QQuickItem*>(QStringLiteral("recallNowButton"));
        QVERIFY(bar && undo && immediate);
        QVERIFY(!bar->isVisible());
        const auto press = [&](QQuickItem* button) {
            QTest::mouseClick(window, Qt::LeftButton, {}, button->mapToScene(button->boundingRect().center()).toPoint());
        };

        client.removal()->recallMessage(QStringLiteral("9971"));
        QTRY_VERIFY(bar->isVisible());
        QTest::qWait(50);
        press(undo);
        QTRY_VERIFY(!bar->isVisible());
        QCOMPARE(api.count(undoPath), 0);

        window->resize(360, 640);
        TestSupport::waitForUiSettled(window, 300);
        QElapsedTimer clock;
        clock.start();
        client.removal()->recallMessage(QStringLiteral("9972"));
        QTRY_VERIFY(bar->isVisible());
        QTest::qWait(50);
        const QRectF frame = bar->mapRectToScene(bar->boundingRect());
        const QRectF first = undo->mapRectToScene(undo->boundingRect());
        const QRectF second = immediate->mapRectToScene(immediate->boundingRect());
        QVERIFY(frame.contains(first) && frame.contains(second) && first.right() <= second.left());
        QVERIFY(frame.width() < window->width() - ScenePaint::dp(32));
        press(immediate);
        QVERIFY(!bar->isVisible());
        QTRY_COMPARE(api.count(undoPath), 1);
        QVERIFY(clock.elapsed() < 3000);
        QTRY_VERIFY(client.messageModel()->message(peer, QStringLiteral("9972")).isRecalled);
        QVERIFY(!client.messageModel()->message(peer, QStringLiteral("9971")).isRecalled);
        QTest::qWait(3200);
        QCOMPARE(api.count(undoPath), 1);
    }

    void testMessageRemovalForgetsTheAccountOnLogout() {
        const QString owner = QStringLiteral("u-rm-owner");
        const QString peer = QStringLiteral("u-rm-peer");
        {
            ZaloOfflineStore store;
            store.bindOwner(owner);
            store.clearCache();
        }
        const QString undoPath = QStringLiteral("/api/message/undo");
        bool hold = false;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(undoPath) && !r.target.contains(QStringLiteral("/api/message/delete")))
                return TestSupport::jsonEnvelope(1);
            return hold ? QByteArray() : TestSupport::jsonEnvelope(0);
        });
        ZaloClient client;
        client.openOfflineCacheForTesting(owner);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(owner));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto own = [&](const char* id, int age) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "0"}, {"idTo", peer}, {"msgType", "webchat"},
                               {"content", "fixture own words"}, {"ts", QString::number(now - age)}};
        };
        emit client.apiClient()->session()->messagesReceived(
            QJsonArray{own("9961", 5000), own("9962", 4000), own("9963", 3000)}, false, false);
        client.selectConversation(peer, QString(), QString());
        auto* removal = client.removal();
        auto* messages = client.messageModel();
        auto* conversations = client.conversationModel();

        removal->recallMessage(QStringLiteral("9961"));
        QCOMPARE(removal->pendingRecallMessage(), QStringLiteral("9961"));
        removal->undoRecallMessage();
        QVERIFY(removal->pendingRecallMessage().isEmpty());
        QCOMPARE(api.count(undoPath), 0);
        QVERIFY(!messages->message(peer, QStringLiteral("9961")).isRecalled);

        removal->recallMessage(QStringLiteral("9961"));
        removal->commitPendingRecall();
        QTRY_VERIFY(messages->message(peer, QStringLiteral("9961")).isRecalled);
        QCOMPARE(api.count(undoPath), 1);

        hold = true;
        removal->deleteMessageForMe(QStringLiteral("9963"));
        QCOMPARE(removal->pendingMessageDeleteCount(), 1);
        QVERIFY(!messages->contains(peer, QStringLiteral("9963")));
        removal->undoDeleteMessages();
        QCOMPARE(removal->pendingMessageDeleteCount(), 0);
        QVERIFY(messages->contains(peer, QStringLiteral("9963")));
        QCOMPARE(api.held(), 0);

        removal->deleteMessageForMe(QStringLiteral("9963"));
        removal->commitPendingMessageDeletes();
        removal->deleteMessageForMe(QStringLiteral("9963"));
        removal->commitPendingMessageDeletes();
        QTRY_COMPARE(api.held(), 1);
        for (const char* id : {"u-rm-a", "u-rm-b"}) {
            ConversationItem item;
            item.id = QString::fromLatin1(id);
            item.name = QStringLiteral("Fixture");
            conversations->upsertConversation(item);
        }
        removal->stageConversationDeletes({QStringLiteral("u-rm-a"), QStringLiteral("u-rm-b")});
        QCOMPARE(removal->pendingDeleteCount(), 2);
        removal->recallMessage(QStringLiteral("9962"));
        QCOMPARE(removal->pendingRecallMessage(), QStringLiteral("9962"));

        QSignalSpy recallChanged(removal, &MessageRemoval::pendingRecallChanged);
        QSignalSpy deleteChanged(removal, &MessageRemoval::pendingDeleteChanged);
        QSignalSpy recalled(removal, &MessageRemoval::recalled);
        QSignalSpy removed(removal, &MessageRemoval::removed);
        QSignalSpy notices(&client, &ZaloClient::notice);
        client.logout();
        QCOMPARE(recallChanged.count(), 1);
        QCOMPARE(deleteChanged.count(), 1);
        QVERIFY(removal->pendingRecallMessage().isEmpty());
        QVERIFY(removal->pendingDeleteConversation().isEmpty());
        QCOMPARE(removal->pendingDeleteCount(), 0);
        QTRY_COMPARE(api.count(undoPath), 2);
        QTRY_COMPARE(api.held(), 2);

        api.answerHeld(TestSupport::jsonEnvelope(0));
        QTest::qWait(200);
        QCOMPARE(recalled.count(), 0);
        QCOMPARE(removed.count(), 0);
        QCOMPARE(api.count(QStringLiteral("deleteconver")), 0);
        removal->undoDeleteConversation();
        QVERIFY(!conversations->contains(QStringLiteral("u-rm-a")));
        for (const auto& shown : std::as_const(notices)) {
            QVERIFY(!shown.value(0).toString().contains(QString::fromUtf8("thu hồi")));
            QVERIFY(!shown.value(0).toString().contains(QString::fromUtf8("xóa được tin nhắn")));
        }
    }

    void testRefusedConversationDeleteComesBack() {
        const QString peer = QStringLiteral("u-rf-peer");
        TestSupport::LoopbackApi api;
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-rf-owner"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-rf-owner")));
        emit client.apiClient()->session()->messagesReceived(QJsonArray{
            QJsonObject{{"msgId", "9971"}, {"cliMsgId", "9971"}, {"uidFrom", peer}, {"idTo", "0"}, {"msgType", "webchat"},
                        {"content", "fixture words"}, {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}},
            false, false);
        client.selectConversation(peer, QStringLiteral("Fixture Refused"), QString());
        auto* conversations = client.conversationModel();
        QVERIFY(conversations->contains(peer));

        client.removal()->deleteConversationWithUndo(peer);
        QVERIFY(!conversations->contains(peer));
        QVERIFY(client.currentConversationId().isEmpty());
        QSignalSpy notices(&client, &ZaloClient::notice);
        client.removal()->commitPendingDelete();
        QCOMPARE(client.removal()->pendingDeleteCount(), 0);
        QTRY_VERIFY(conversations->contains(peer));
        QCOMPARE(api.count(QStringLiteral("deleteconver")), 1);
        QVERIFY(notices.count() >= 1);
        QVERIFY(client.messageModel()->contains(peer, QStringLiteral("9971")));
    }

    void testSharedItemsMergeServerMedia() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/mediastore/preview"))) return TestSupport::jsonEnvelope(1);
            auto entry = [](const char* id, const char* url, qint64 ts) {
                return QJsonObject{{"type", "file"}, {"msgId", id}, {"url", url}, {"file_name", id}, {"created_time", ts}};
            };
            return TestSupport::jsonEnvelope(0, QJsonObject{{"items", QJsonArray{
                entry("s-old", "https://example.org/old", 1700000001000LL),
                entry("l-2", "https://example.org/other", 1700000009000LL),
                entry("s-copy", "https://example.org/local-1", 1700000009000LL),
                entry("s-new", "https://example.org/new", 1700000005000LL),
                entry("s-tie", "https://example.org/tie", 1700000004000LL)}}});
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QJsonObject info = api.loginInfo(QStringLiteral("u-me"));
        QJsonObject services = info.value("zpw_service_map_v3").toObject();
        services.insert("media_store", QJsonArray{api.baseUrl()});
        info.insert("zpw_service_map_v3", services);
        client.apiClient()->session()->setLoginInfoForTesting(info);
        client.selectConversation(QStringLiteral("u-shared"), QStringLiteral("Fixture Shared"), QString());

        QVector<MessageItem> local;
        for (int i = 1; i <= 2; ++i) {
            MessageItem file;
            file.id = QStringLiteral("l-%1").arg(i);
            file.messageType = QStringLiteral("file");
            file.href = QStringLiteral("https://example.org/local-%1").arg(i);
            file.ts = 1700000000000LL + i * 2000;
            local.append(file);
        }
        client.messageModel()->mergeMessages(QStringLiteral("u-shared"), local);

        auto* shared = client.sharedMedia();
        QSignalSpy updated(shared, &SharedMedia::updated);
        shared->fetch(QStringLiteral("u-shared"));
        QTRY_COMPARE_WITH_TIMEOUT(updated.count(), 1, 3000);

        auto ids = [shared](int limit) {
            QStringList out;
            for (const QVariant& v : shared->items(QStringLiteral("u-shared"), QStringLiteral("file"), limit))
                out << v.toMap().value("msgId").toString();
            return out;
        };
        QCOMPARE(ids(60), (QStringList{"s-new", "l-2", "s-tie", "l-1", "s-old"}));
        QCOMPARE(ids(3), (QStringList{"l-2", "l-1", "s-old"}));
    }

    void testSharedMediaForgetsTheAccountOnLogout() {
        const QString peer = QStringLiteral("u-sm-peer");
        const QByteArray listed = TestSupport::jsonEnvelope(0, QJsonObject{{"items", QJsonArray{
            QJsonObject{{"type", "file"}, {"msgId", "s-1"}, {"url", "https://example.org/one"}, {"file_name", "fixture"},
                        {"created_time", 1700000001000LL}}}}});
        bool hold = false;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/mediastore/preview"))) return TestSupport::jsonEnvelope(1);
            return hold ? QByteArray() : listed;
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-sm-owner"));
        QJsonObject info = api.loginInfo(QStringLiteral("u-sm-owner"));
        QJsonObject services = info.value("zpw_service_map_v3").toObject();
        services.insert("media_store", QJsonArray{api.baseUrl()});
        info.insert("zpw_service_map_v3", services);
        client.apiClient()->session()->setLoginInfoForTesting(info);
        auto* shared = client.sharedMedia();
        QSignalSpy updated(shared, &SharedMedia::updated);
        shared->fetch(peer);
        QTRY_COMPARE(updated.count(), 1);
        QCOMPARE(shared->items(peer, QStringLiteral("file")).size(), 1);

        hold = true;
        shared->fetch(peer);
        QTRY_COMPARE(api.held(), 1);
        client.logout();
        QVERIFY(shared->items(peer, QStringLiteral("file")).isEmpty());
        api.answerHeld(listed);
        QTest::qWait(200);
        QCOMPARE(updated.count(), 1);
        QVERIFY(shared->items(peer, QStringLiteral("file")).isEmpty());
    }

    void testPeopleSearchKeepsCollatedTopHits() {
        using Zalos::Core::Models::MessageSearchModel;
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QSet<QString> friends;
        for (int i = 0; i < 40; ++i) {
            const QString uid = QStringLiteral("u-people-%1").arg(i);
            client.setUserForTesting(uid, QStringLiteral("Fixture Bạn %1").arg((i * 7) % 40, 2, 10, QLatin1Char('0')), QString());
            friends.insert(uid);
        }
        client.setFriendsForTesting(friends);
        client.setGroupForTesting(QStringLiteral("g-people"), QStringLiteral("Fixture Bạn Nhóm"), QString());

        auto* people = client.peopleSearch();
        auto search = [people](const QString& query) {
            people->setQuery(query);
            people->runNow();
            QStringList out;
            for (int row = 0; row < people->count(); ++row)
                out << people->data(people->index(row), MessageSearchModel::ConvNameRole).toString();
            return out;
        };
        QStringList expected{QStringLiteral("Fixture Bạn Nhóm")};
        for (int i = 0; i < 29; ++i) expected << QStringLiteral("Fixture Bạn %1").arg(i, 2, 10, QLatin1Char('0'));
        QCOMPARE(search(QStringLiteral("ban")), expected);
        QCOMPARE(search(QStringLiteral("ban")), expected);

        client.setUserForTesting(QStringLiteral("u-people-0"), QStringLiteral("Fixture Đổi Tên"), QString());
        QCOMPARE(search(QStringLiteral("doi ten")), QStringList{QStringLiteral("Fixture Đổi Tên")});
        QVERIFY(search(QStringLiteral("ban 00")).isEmpty());
    }

    void testSharedItemsAndPollDetail() {
        MessageModel model;
        MessageItem photo; photo.id = "1"; photo.messageType = "image"; photo.mediaUrl = "https://example.org/p.jpg"; photo.ts = 1;
        MessageItem file; file.id = "2"; file.messageType = "file"; file.text = "a.pdf"; file.href = "https://example.org/a.pdf"; file.ts = 2;
        MessageItem text; text.id = "3"; text.text = "see https://example.org/x."; text.ts = 3;
        MessageItem poll; poll.id = "4"; poll.messageType = "poll"; poll.pollData = {{"poll_id", 7}}; poll.ts = 4;
        model.mergeMessages("c", {photo, file, text, poll});
        model.loadConversation("c");
        QCOMPARE(model.sharedItems("media").size(), 1);
        QCOMPARE(model.sharedItems("file").value(0).toMap().value("title").toString(), QString("a.pdf"));
        QCOMPARE(model.sharedItems("link").value(0).toMap().value("url").toString(), QString("https://example.org/x"));
        model.setPollData(7, {{"poll_id", 7}, {"question", "Fixture?"}, {"loaded", true}, {"num_vote", 2}});
        const QModelIndex i = model.index(3);
        QCOMPARE(model.data(i, MessageModel::PollDataRole).toMap().value("num_vote").toInt(), 2);
        QCOMPARE(model.data(i, MessageModel::TextRole).toString(), QString("Fixture?"));
    }

    void testCorrectedSenderShowsOnLoadedMessage() {
        {
            ZaloOfflineStore owner;
            owner.clearCache();
            owner.bindOwner("u-cs-owner");
        }
        ZaloClient client;
        client.openOfflineCacheForTesting("u-cs-owner");
        const QJsonObject msg{{"msgId", "8601"}, {"cliMsgId", "8601"}, {"uidFrom", "u-cs-wrong"}, {"idTo", "g-cs"},
                              {"msgType", "webchat"}, {"content", "fixture"}, {"ts", "1700000000000"}};
        emit client.apiClient()->session()->messagesReceived(QJsonArray{msg}, true, false);
        selectConversationSettled(client, "g-cs", "Group", "");
        QCOMPARE(client.messageModel()->message("g-cs", "8601").senderId, QStringLiteral("u-cs-wrong"));
        QCOMPARE(client.applyCorrectedSenders({{"8601", "u-cs-right"}}), 1);
        QCOMPARE(client.messageModel()->message("g-cs", "8601").senderId, QStringLiteral("u-cs-right"));
    }

    void testFriendAcceptedSystemMessage() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setAppLanguage(QStringLiteral("vi"));

        const QJsonObject actionListMsg{
            {"msgId", "m-fr-1"},
            {"uidFrom", "u-andy"},
            {"idTo", "u-me"},
            {"ts", "1700000001000"},
            {"msgType", "webchat"},
            {"content", QJsonObject{
                {"action", "msginfo.actionlist"},
                {"title", QString::fromUtf8("Bạn vừa kết bạn với Andy Tran")},
                {"params", QJsonObject{
                    {"msg", QJsonObject{
                        {"vi", QString::fromUtf8("Bạn vừa kết bạn với %1$s")},
                        {"en", "You just became friends with %1$s"}}},
                    {"highLightsV2", QJsonArray{QJsonObject{{"type", 0}, {"uid", "u-andy"}, {"dpn", "Andy Tran"}}}}
                }}
            }}
        };
        const auto item1 = client.toMessageItemForTesting(actionListMsg, false);
        QCOMPARE(item1.messageType, QStringLiteral("system"));
        QCOMPARE(item1.text, QString::fromUtf8("Bạn vừa kết bạn với Andy Tran"));

        const QJsonObject webContentNoType9{
            {"msgId", "m-fr-2"},
            {"uidFrom", "u-andy"},
            {"idTo", "u-me"},
            {"ts", "1700000002000"},
            {"msgType", "chat.webcontent"},
            {"content", QJsonObject{
                {"title", QString::fromUtf8("Bạn vừa kết bạn với Andy Tran")},
                {"params", QJsonObject{
                    {"type", 1},
                    {"customMsg", QJsonObject{
                        {"msg", QJsonObject{{"vi", QString::fromUtf8("Bạn vừa kết bạn với Andy Tran")}}}
                    }}
                }}
            }}
        };
        const auto item2 = client.toMessageItemForTesting(webContentNoType9, false);
        QCOMPARE(item2.messageType, QStringLiteral("system"));
        QCOMPARE(item2.text, QString::fromUtf8("Bạn vừa kết bạn với Andy Tran"));

        const QJsonObject plainFriendMsg{
            {"msgId", "m-fr-3"},
            {"uidFrom", "u-andy"},
            {"idTo", "u-me"},
            {"ts", "1700000003000"},
            {"msgType", "webchat"},
            {"content", QString::fromUtf8("Bạn vừa kết bạn với Andy Tran")}
        };
        const auto item3 = client.toMessageItemForTesting(plainFriendMsg, false);
        QCOMPARE(item3.messageType, QStringLiteral("system"));
        QCOMPARE(item3.text, QString::fromUtf8("Bạn vừa kết bạn với Andy Tran"));

        ZaloOfflineStore store;
        store.bindOwner(QStringLiteral("u-me"));
        store.clearCache();
        store.bindOwner(QStringLiteral("u-me"));
        Zalos::Core::Models::MessageItem stale;
        stale.id = QStringLiteral("m-fr-1");
        stale.senderId = QStringLiteral("u-andy");
        stale.messageType = QStringLiteral("text");
        stale.text = QString::fromUtf8("Bạn vừa kết bạn với Andy Tran");
        stale.ts = 1700000001000LL;
        QVERIFY(store.saveMessage(QStringLiteral("u-andy"), stale, actionListMsg));
        store.setMetaValue(QStringLiteral("parse_version"), QStringLiteral("7"));

        qint64 cursor = 0;
        QSet<QString> touched;
        const bool more = store.reparseStoredChunk(
            [&](const QJsonObject& raw, bool isGroup, Zalos::Core::Models::MessageItem* out) {
                *out = client.toMessageItemForTesting(raw, isGroup);
                return true;
            },
            cursor, 50, touched);
        QVERIFY(!more);
        QVERIFY(touched.contains(QStringLiteral("u-andy")));
        const auto reloaded = store.loadMessages(QStringLiteral("u-andy"), nullptr, 10);
        QCOMPARE(reloaded.size(), 1);
        QCOMPARE(reloaded.first().messageType, QStringLiteral("system"));
    }

    void testPhotoShareNoUrlLeak() {
        using Zalos::Core::sanitizeMediaCaption;
        const QString cdnUrl = QStringLiteral("https://f1-zpg-r.zdn.vn/12345/photo.jpg");
        QCOMPARE(sanitizeMediaCaption(cdnUrl, {cdnUrl}), QString());
        QCOMPARE(sanitizeMediaCaption(QStringLiteral("www.example.com/pic.jpg")), QString());
        QCOMPARE(sanitizeMediaCaption(QStringLiteral("f2-zpg-r.zdn.vn/abc/img.png")), QString());
        QCOMPARE(sanitizeMediaCaption(QStringLiteral("Chuyến đi vui\n") + cdnUrl, {cdnUrl}),
                 QStringLiteral("Chuyến đi vui"));
        QCOMPARE(sanitizeMediaCaption(QStringLiteral("[Hình ảnh]")), QString());

        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        const QJsonObject pcRec{
            {"msgType", 2},
            {"clientId", 101},
            {"globalMsgId", "555"},
            {"sendTime", 1700000005000LL},
            {"senderUid", "u-peer"},
            {"message", QJsonObject{
                {"title", cdnUrl},
                {"description", QStringLiteral("https://b1-zpg-r.zdn.vn/12345/thumb.jpg")},
                {"href", cdnUrl},
                {"thumb", QStringLiteral("https://b1-zpg-r.zdn.vn/12345/thumb.jpg")}
            }}
        };
        const QJsonObject wire = Zalos::Core::Offline::PcBackup::toWire(pcRec);
        QCOMPARE(wire.value(QStringLiteral("msgType")).toString(), QStringLiteral("chat.photo"));
        const auto storedItem = client.toMessageItemForTesting(wire, false);
        QCOMPARE(storedItem.messageType, QStringLiteral("image"));
        QCOMPARE(storedItem.text, QString());

        const QJsonObject rawPhoto{
            {"msgId", "m-photo-1"},
            {"uidFrom", "u-peer"},
            {"idTo", "u-me"},
            {"ts", "1700000006000"},
            {"msgType", "chat.photo"},
            {"content", QJsonObject{
                {"title", cdnUrl},
                {"description", QStringLiteral("f1-zpg-r.zdn.vn/12345/photo.jpg")},
                {"href", cdnUrl},
                {"thumb", QStringLiteral("https://b1-zpg-r.zdn.vn/12345/thumb.jpg")}
            }}
        };
        const auto parsedPhoto = client.toMessageItemForTesting(rawPhoto, false);
        QCOMPARE(parsedPhoto.messageType, QStringLiteral("image"));
        QCOMPARE(parsedPhoto.text, QString());

        using Zalos::Core::Models::MessageItem;
        using Zalos::Core::Models::MessageModel;
        MessageModel model;
        MessageItem polluted1;
        polluted1.id = QStringLiteral("p-1");
        polluted1.senderId = QStringLiteral("u-peer");
        polluted1.messageType = QStringLiteral("image");
        polluted1.mediaUrl = cdnUrl;
        polluted1.href = cdnUrl;
        polluted1.text = cdnUrl;
        polluted1.ts = 1700000007000LL;
        MessageItem polluted2 = polluted1;
        polluted2.id = QStringLiteral("p-2");
        polluted2.text = QString();
        polluted2.ts = 1700000008000LL;
        model.loadConversation(QStringLiteral("u-peer"));
        model.mergeMessages(QStringLiteral("u-peer"), {polluted1, polluted2});
        QCOMPARE(model.data(model.index(0), MessageModel::TextRole).toString(), QString());
        QCOMPARE(model.data(model.index(0), MessageModel::RichTextRole).toString(), QString());
        QCOMPARE(model.data(model.index(0), MessageModel::MediaRunRole).toList().size(), 2);

        client.selectConversation(QStringLiteral("u-peer"), QStringLiteral("Peer"), QString());
        client.messageModel()->mergeMessages(QStringLiteral("u-peer"), {polluted1});
        QSignalSpy fwdSpy(&client, &ZaloClient::forwardResult);
        client.forwardMessage(QStringLiteral("u-target"), QStringLiteral("p-1"));
        QTRY_VERIFY_WITH_TIMEOUT(fwdSpy.count() >= 1, 3000);
        QCOMPARE(fwdSpy.last().at(1).toBool(), false);
        client.selectConversation(QStringLiteral("u-target"), QStringLiteral("Target"), QString());
        const int targetRows = client.messageModel()->rowCount();
        if (targetRows > 0) {
            const QModelIndex lastIdx = client.messageModel()->index(targetRows - 1);
            QCOMPARE(client.messageModel()->data(lastIdx, MessageModel::StatusRole).toString(), QStringLiteral("failed"));
            QVERIFY(client.messageModel()->data(lastIdx, MessageModel::MessageTypeRole).toString() != QStringLiteral("text"));
        }

        const QString androidPath = QStringLiteral(
            "/storage/emulated/0/Android/data/com.zing.zalo/files/zalo/semicache/chat_small_file_dl/c793f4eb9608ffcb9ea38390a1305593.jpg");
        const QString iosPath = QStringLiteral(
            "/var/mobile/Containers/Data/Application/1234-ABCD/Library/Caches/zalo/photo.heic");
        const QString contentUri = QStringLiteral("content://media/external/images/media/12345");
        const QString winPath = QStringLiteral("C:\\Users\\Alice\\AppData\\Local\\ZaloPC\\cache\\img.png");

        QCOMPARE(sanitizeMediaCaption(androidPath), QString());
        QCOMPARE(sanitizeMediaCaption(iosPath), QString());
        QCOMPARE(sanitizeMediaCaption(contentUri), QString());
        QCOMPARE(sanitizeMediaCaption(winPath), QString());
        QCOMPARE(sanitizeMediaCaption(androidPath + QStringLiteral("\nBiên lai chuyển khoản")),
                 QStringLiteral("Biên lai chuyển khoản"));
        QCOMPARE(sanitizeMediaCaption(QStringLiteral("Đi chơi 20/11/2026")),
                 QStringLiteral("Đi chơi 20/11/2026"));
        QCOMPARE(sanitizeMediaCaption(QStringLiteral("/help")), QStringLiteral("/help"));

        const QJsonObject phonePhoto{
            {"msgId", "m-photo-android"},
            {"uidFrom", "u-peer"},
            {"idTo", "u-me"},
            {"ts", "1700000009000"},
            {"msgType", "chat.photo"},
            {"content", QJsonObject{
                {"title", androidPath},
                {"href", cdnUrl},
                {"thumb", cdnUrl}
            }}
        };
        const auto parsedPhonePhoto = client.toMessageItemForTesting(phonePhoto, false);
        QCOMPARE(parsedPhonePhoto.messageType, QStringLiteral("image"));
        QCOMPARE(parsedPhonePhoto.text, QString());

        MessageItem phoneCached = parsedPhonePhoto;
        phoneCached.text = androidPath;
        model.mergeMessages(QStringLiteral("u-peer"), {phoneCached});
        const int phoneRow = model.rowCount() - 1;
        QCOMPARE(model.data(model.index(phoneRow), MessageModel::TextRole).toString(), QString());
        QCOMPARE(model.data(model.index(phoneRow), MessageModel::RichTextRole).toString(), QString());

        const QJsonObject quotedPhonePhoto{
            {"msgId", "m-quote-android"},
            {"uidFrom", "u-me"},
            {"idTo", "u-peer"},
            {"ts", "1700000010000"},
            {"msgType", "webchat"},
            {"content", "Ok"},
            {"quote", QJsonObject{
                {"cliMsgType", 2},
                {"msg", androidPath},
                {"attach", QJsonObject{{"href", cdnUrl}, {"title", androidPath}}}
            }}
        };
        const auto parsedQuote = client.toMessageItemForTesting(quotedPhonePhoto, false);
        QVERIFY(!parsedQuote.quoteText.contains(QStringLiteral("/storage/emulated")));
        QVERIFY(parsedQuote.quoteText == QStringLiteral("[Hình ảnh]") || parsedQuote.quoteText == QStringLiteral("[Photo]"));
    }

    void testForwardAlbumMenuRow() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-fwd-menu"), QStringLiteral("Fixture Album"), QString());
        client.selectConversation(QStringLiteral("u-fwd-menu"), QStringLiteral("Fixture Album"), QString());
        QVector<Zalos::Core::Models::MessageItem> photos;
        for (int i = 0; i < 4; ++i) {
            Zalos::Core::Models::MessageItem photo;
            photo.id = QStringLiteral("99%1").arg(i);
            photo.senderId = QStringLiteral("u-fwd-menu");
            photo.messageType = QStringLiteral("image");
            photo.mediaUrl = QStringLiteral("http://127.0.0.1:9/fixture-album-%1.png").arg(i);
            photo.href = photo.mediaUrl;
            photo.ts = 1700000000000LL + (i < 3 ? i * 1000 : 3600000);
            if (i < 3) photo.extra.insert(QStringLiteral("groupLayoutId"), QStringLiteral("L-menu"));
            photos.append(photo);
        }
        client.messageModel()->mergeMessages(QStringLiteral("u-fwd-menu"), photos);

        QQmlApplicationEngine engine;
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("media", new AvatarImageProvider(false));
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1100, 700);
        QQuickItem* chatArea = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((chatArea = window->findChild<QQuickItem*>(QStringLiteral("chatArea"))) != nullptr, 3000);
        TestSupport::waitForUiSettled(window, 500);

        auto openMenu = [&](const QString& id) {
            const QVariant info = QVariantMap{{QStringLiteral("id"), id}, {QStringLiteral("text"), QString()},
                                              {QStringLiteral("isMine"), false}, {QStringLiteral("messageType"), QStringLiteral("image")},
                                              {QStringLiteral("url"), QStringLiteral("http://127.0.0.1:9/fixture-album-1.png")}};
            QMetaObject::invokeMethod(chatArea, "openMessageMenu", Q_ARG(QQuickItem*, chatArea), Q_ARG(QVariant, info),
                                      Q_ARG(double, 80.0), Q_ARG(double, 10.0));
            TestSupport::waitForUiSettled(window, 400);
        };
        auto shownItem = [window](const QString& name) -> QQuickItem* {
            const auto items = window->findChildren<QQuickItem*>(name);
            for (QQuickItem* item : items) if (item->isVisible()) return item;
            return nullptr;
        };

        openMenu(QStringLiteral("991"));
        QQuickItem* albumRow = shownItem(QStringLiteral("menuForwardAlbumRow"));
        QVERIFY(albumRow != nullptr);
        QVERIFY(shownItem(QStringLiteral("menuForwardRow")) != nullptr);
        QCOMPARE(albumRow->property("label").toString(), QStringLiteral("Chuyển tiếp tất cả 3 ảnh"));
        QVERIFY(QMetaObject::invokeMethod(albumRow, "triggered"));
        QCOMPARE(client.ui()->forwardMode(), QStringLiteral("messages"));
        QCOMPARE(client.ui()->forwardSourceMsgIds(),
                 QStringList({QStringLiteral("990"), QStringLiteral("991"), QStringLiteral("992")}));
        client.ui()->closeForwardModal();
        TestSupport::waitForUiSettled(window, 400);

        openMenu(QStringLiteral("993"));
        QVERIFY(shownItem(QStringLiteral("menuForwardRow")) != nullptr);
        QVERIFY(shownItem(QStringLiteral("menuForwardAlbumRow")) == nullptr);
    }

    void testMessagesArePickedWithCtrlAndShift() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-pick"), QStringLiteral("Fixture Pick"), QString());
        QVector<MessageItem> items;
        const auto add = [&items](const QString& type, bool mine = false) -> MessageItem& {
            MessageItem m;
            m.id = QString::number(77000 + items.size());
            m.cliMsgId = m.id;
            m.ts = QDateTime::currentMSecsSinceEpoch() - 6000000 + items.size() * 400000;
            m.timeStr = QStringLiteral("10:00");
            m.messageType = type;
            m.text = QStringLiteral("Fixture line");
            m.isMine = mine;
            m.senderId = mine ? QStringLiteral("u-me") : QStringLiteral("u-pick");
            m.status = mine ? QStringLiteral("sent") : QString();
            items.append(m);
            return items.last();
        };
        add(QStringLiteral("text"));
        add(QStringLiteral("text"), true);
        add(QStringLiteral("system"));
        add(QStringLiteral("text"));
        add(QStringLiteral("text"), true);
        add(QStringLiteral("text"));
        client.messageModel()->mergeMessages(QStringLiteral("u-pick"), items);
        client.selectConversation(QStringLiteral("u-pick"), QStringLiteral("Fixture Pick"), QString());

        QQmlApplicationEngine engine;
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("media", new AvatarImageProvider(false));
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1100, 1000);
        TestSupport::waitForUiSettled(window, 600);
        auto* list = window->findChild<QQuickItem*>(QStringLiteral("messageList"));
        QVERIFY(list != nullptr);
        const auto rowOf = [list](int id) -> QQuickItem* {
            for (QQuickItem* row : list->property("contentItem").value<QQuickItem*>()->childItems())
                if (row->property("msgId").toString() == QString::number(id)) return row;
            return nullptr;
        };
        const auto press = [&](int id, Qt::KeyboardModifiers modifiers) {
            QQuickItem* row = rowOf(id);
            QVERIFY(row != nullptr);
            QTest::mouseClick(window, Qt::LeftButton, modifiers, row->mapToScene(QPointF(row->width() / 2, 20)).toPoint());
        };
        const auto picked = [&]() {
            QList<int> ids;
            for (int id = 77000; id < 77006; ++id)
                if (rowOf(id) && rowOf(id)->property("selected").toBool()) ids.append(id);
            return ids;
        };
        const auto active = [&]() { return rowOf(77000)->property("selectionMode").toBool(); };

        press(77001, Qt::NoModifier);
        QVERIFY(!active());
        press(77002, Qt::ControlModifier);
        QVERIFY(!active());
        press(77001, Qt::ControlModifier);
        QTRY_VERIFY(active());
        QCOMPARE(picked(), (QList<int>{77001}));
        press(77005, Qt::NoModifier);
        QTRY_COMPARE(picked(), (QList<int>{77001, 77005}));
        press(77005, Qt::ControlModifier);
        QTRY_COMPARE(picked(), (QList<int>{77001}));
        press(77001, Qt::ControlModifier);
        press(77001, Qt::ControlModifier);
        press(77004, Qt::ShiftModifier);
        QTRY_COMPARE(picked(), (QList<int>{77001, 77003, 77004}));
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!active());
        QVERIFY(picked().isEmpty());
        press(77003, Qt::ShiftModifier);
        QTRY_COMPARE(picked(), (QList<int>{77003}));
        press(77000, Qt::ShiftModifier);
        QTRY_COMPARE(picked(), (QList<int>{77000, 77001, 77003}));
    }

    void testMessageRangeKeepsAlbumsWholeAndStopsAtTheLimit() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QVector<MessageItem> items;
        const auto add = [&items](const QString& type) -> MessageItem& {
            MessageItem m;
            m.id = QString::number(66000 + items.size());
            m.cliMsgId = m.id;
            m.ts = 1700000000000 + items.size() * 1000;
            m.messageType = type;
            m.senderId = QStringLiteral("u-range");
            m.text = type == QLatin1String("text") ? QStringLiteral("Fixture") : QString();
            items.append(m);
            return items.last();
        };
        add(QStringLiteral("text"));
        for (int i = 0; i < 3; ++i) {
            MessageItem& photo = add(QStringLiteral("image"));
            photo.mediaUrl = QStringLiteral("https://example.invalid/%1.jpg").arg(i);
            photo.extra.insert(QStringLiteral("groupLayoutId"), QStringLiteral("L1"));
        }
        for (int i = 0; i < 150; ++i) add(QStringLiteral("text"));
        client.messageModel()->mergeMessages(QStringLiteral("u-range"), items);
        client.selectConversation(QStringLiteral("u-range"), QStringLiteral("Fixture Range"), QString());

        Zalos::Core::Views::MessageSelection picks;
        const auto has = [&picks](int id) { return picks.contains(QString::number(id)); };
        QSignalSpy notices(&client, &ZaloClient::notice);
        picks.toggle(QStringLiteral("66001"));
        QVERIFY(picks.selectionMode());
        QCOMPARE(picks.count(), 3);
        picks.toggle(QStringLiteral("66001"));
        QCOMPARE(picks.count(), 0);
        QVERIFY(picks.selectionMode());

        picks.toggle(QStringLiteral("66005"));
        picks.selectRangeTo(QStringLiteral("66001"));
        QCOMPARE(picks.count(), 5);
        QVERIFY(has(66001) && has(66002) && has(66003) && has(66004) && has(66005) && !has(66000));

        picks.exit();
        QVERIFY(!picks.selectionMode());
        QCOMPARE(notices.count(), 0);
        picks.toggle(QStringLiteral("66150"));
        picks.selectRangeTo(QStringLiteral("66000"));
        QCOMPARE(picks.count(), picks.limit());
        QCOMPARE(notices.count(), 1);
        QVERIFY(has(66150) && has(66051) && !has(66050));
        picks.toggle(QStringLiteral("66000"));
        QVERIFY(!has(66000));
        QCOMPARE(picks.count(), picks.limit());
        QCOMPARE(notices.count(), 2);
    }

    void testMenuRowDrawsItsPartsAndReactsToTheMouse() {
        ThemeManager themeMgr;
        QQuickWindow window;
        window.resize(400, 200);
        window.setColor(QColor(0x40, 0x60, 0x80));
        Zalos::Core::Paint::MenuRowItem row;
        row.setParentItem(window.contentItem());
        row.setIcon(QStringLiteral("pin"));
        row.setLabel(QStringLiteral("Fixture label"));
        static_cast<QQmlParserStatus&>(row).componentComplete();
        const qreal plain = row.implicitWidth();
        QCOMPARE(row.implicitHeight(), 34.0);
        row.setShortcut(QStringLiteral("Ctrl+K"));
        row.setCheckable(true);
        row.setHasSubmenu(true);
        QVERIFY(row.implicitWidth() > plain + 14.0 + 16.0);
        row.setSize(QSizeF(row.implicitWidth() + 40.0, 34.0));
        const auto parts = row.layoutParts();
        const QList<QRectF> inOrder{parts.icon, parts.label, parts.shortcut, parts.check, parts.arrow};
        for (qsizetype i = 0; i < inOrder.size(); ++i) {
            QVERIFY2(!inOrder.at(i).isEmpty(), qPrintable(QString::number(i)));
            QVERIFY2(i == 0 || inOrder.at(i - 1).right() < inOrder.at(i).left(), qPrintable(QString::number(i)));
        }
        QCOMPARE(parts.arrow.right(), row.width() - 10.0);

        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QSignalSpy triggered(&row, &Zalos::Core::Paint::MenuRowItem::triggered);
        QTest::mouseMove(&window, QPoint(30, 100));
        QTest::mouseMove(&window, QPoint(30, 15));
        QTRY_VERIFY(row.hovered());
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, QPoint(30, 15));
        QCOMPARE(triggered.count(), 1);
        QTest::mouseClick(&window, Qt::RightButton, Qt::NoModifier, QPoint(30, 15));
        QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, QPoint(30, 15));
        QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, QPoint(30, 150));
        QCOMPARE(triggered.count(), 1);
        row.setEnabled(false);
        QVERIFY(!row.hovered());
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, QPoint(30, 15));
        QCOMPARE(triggered.count(), 1);
        row.setEnabled(true);
        row.setPosition(QPointF(100.0, 80.0));
        QTest::mouseMove(&window, QPoint(5, 190));
        QTest::qWait(200);
        const auto inked = [&window](const QRect& area) {
            const QImage shot = window.grabWindow().convertToFormat(QImage::Format_RGB32);
            const QRgb empty = shot.pixel(5, 195);
            int count = 0;
            for (int y = area.top(); y <= area.bottom(); ++y)
                for (int x = area.left(); x <= area.right(); ++x) count += shot.pixel(x, y) != empty ? 1 : 0;
            return count;
        };
        const QRect inside(100, 80, 200, 34);
        const QRect corner(0, 0, 95, 75);
        QVERIFY(inked(inside) > 0);
        themeMgr.setDarkMode(!themeMgr.isDarkMode());
        row.setLabel(QStringLiteral("Fixture changed"));
        QTest::mouseMove(&window, QPoint(150, 95));
        QTRY_VERIFY(row.hovered());
        QTest::qWait(200);
        QVERIFY(inked(inside) > 200 * 30);
        QCOMPARE(inked(corner), 0);
    }

    void testDrawnMessagesAnswerTheMouse() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QVector<MessageItem> items;
        const auto add = [&items](const QString& text, bool mine) -> MessageItem& {
            MessageItem m;
            m.id = QString::number(78000 + items.size());
            m.cliMsgId = m.id;
            m.ts = 1760000000000 + items.size() * 400000;
            m.timeStr = QStringLiteral("10:00");
            m.text = text;
            m.isMine = mine;
            m.senderId = mine ? QStringLiteral("u-me") : QStringLiteral("u-peer");
            m.senderName = mine ? QString() : QStringLiteral("Người mẫu");
            m.status = mine ? QStringLiteral("sent") : QString();
            items.append(m);
            return items.last();
        };
        add(QStringLiteral("Dòng chữ mẫu"), false);
        MessageItem& quoted = add(QStringLiteral("Trả lời"), false);
        quoted.quoteMsgId = QStringLiteral("78000");
        quoted.quoteSender = QStringLiteral("Người mẫu");
        quoted.quoteText = QStringLiteral("Dòng chữ mẫu");
        add(QStringLiteral("https://example.invalid/duong-dan"), false);
        MessageItem& recalled = add(QStringLiteral("Đã gỡ"), true);
        recalled.isRecalled = true;
        recalled.extra.insert(QStringLiteral("recall"), QStringLiteral("undo"));
        add(QStringLiteral("Tin của tôi"), true);
        client.messageModel()->mergeMessages(QStringLiteral("g-mouse"), items);
        ConversationItem group;
        group.id = QStringLiteral("g-mouse");
        group.name = QStringLiteral("Nhóm mẫu");
        group.isGroup = true;
        client.conversationModel()->setConversations({group});
        client.selectConversation(QStringLiteral("g-mouse"), QStringLiteral("Nhóm mẫu"), QString());

        QQmlApplicationEngine engine;
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("media", new AvatarImageProvider(false));
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1100, 1000);
        TestSupport::waitForUiSettled(window, 600);
        auto* list = window->findChild<QQuickItem*>(QStringLiteral("messageList"));
        QVERIFY(list != nullptr);
        const auto rowOf = [list](int id) -> QQuickItem* {
            for (QQuickItem* row : list->property("contentItem").value<QQuickItem*>()->childItems())
                if (row->property("msgId").toString() == QString::number(id)) return row;
            return nullptr;
        };
        const auto findIn = [](QQuickItem* top, const auto& matches) -> QQuickItem* {
            QList<QQuickItem*> queue{top};
            while (!queue.isEmpty()) {
                QQuickItem* item = queue.takeFirst();
                if (matches(item)) return item;
                queue.append(item->childItems());
            }
            return nullptr;
        };
        const auto named = [&](QQuickItem* row, const QString& name) {
            return findIn(row, [&](QQuickItem* item) { return item->objectName() == name; });
        };
        for (int id = 78000; id < 78005; ++id) QVERIFY(rowOf(id) && rowOf(id)->property("drawn").toBool());
        const auto spot = [](QQuickItem* row, const char* box, QPointF inside) {
            return row->mapToScene(row->property(box).toRectF().topLeft() + inside).toPoint();
        };

        QQuickItem* first = rowOf(78000);
        QSignalSpy author(first, SIGNAL(authorClicked()));
        QTest::mouseClick(window, Qt::LeftButton, {}, first->mapToScene(QPointF(32, first->property("bubbleBox").toRectF().y())).toPoint());
        QTRY_COMPARE(author.count(), 1);
        QTest::keyClick(window, Qt::Key_Escape);
        client.ui()->setShowUserProfileModal(false);
        TestSupport::waitForUiSettled(window, 300);
        QTest::mouseClick(window, Qt::LeftButton, {}, spot(first, "bubbleBox", QPointF(6, -10)));
        QTRY_COMPARE(author.count(), 2);
        client.ui()->setShowUserProfileModal(false);
        TestSupport::waitForUiSettled(window, 300);

        QTest::mouseMove(window, spot(first, "textBox", QPointF(10, 8)));
        QTRY_COMPARE(first->cursor().shape(), Qt::IBeamCursor);
        QTRY_VERIFY(named(first, QStringLiteral("messageActions")) != nullptr);
        QQuickItem* actions = named(first, QStringLiteral("messageActions"));
        const QRectF bubble = first->mapRectToScene(first->property("bubbleBox").toRectF());
        QVERIFY(actions->mapToScene(QPointF()).x() >= bubble.right());
        QTest::mouseMove(window, spot(rowOf(78004), "textBox", QPointF(10, 8)));
        QTRY_VERIFY(named(first, QStringLiteral("messageActions")) == nullptr);
        QTRY_VERIFY(named(rowOf(78004), QStringLiteral("messageActions")) != nullptr);
        actions = named(rowOf(78004), QStringLiteral("messageActions"));
        QVERIFY(actions->mapToScene(QPointF(actions->width(), 0)).x()
                <= rowOf(78004)->mapRectToScene(rowOf(78004)->property("bubbleBox").toRectF()).left());

        QTest::mouseMove(window, spot(rowOf(78002), "footerBox", QPointF(4, 6)));
        QTRY_VERIFY(rowOf(78002)->property("timeHovered").toBool());

        QTest::mouseDClick(window, Qt::LeftButton, {}, spot(first, "textBox", QPointF(10, 8)));
        QTRY_VERIFY(first->property("bodyHidden").toBool());
        QQuickItem* edit = findIn(first, [](QQuickItem* item) { return item->inherits("QQuickTextEdit"); });
        QVERIFY(edit != nullptr);
        QCOMPARE(edit->property("text").toString(), QStringLiteral("Dòng chữ mẫu"));
        QCOMPARE(edit->mapToScene(QPointF()), first->mapToScene(first->property("textBox").toRectF().topLeft()));
        auto* composer = window->findChild<QQuickItem*>(QStringLiteral("composerFlick"));
        QVERIFY(composer != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, {}, composer->mapToScene(QPointF(composer->width() / 2, composer->height() / 2)).toPoint());
        QTRY_VERIFY(!first->property("bodyHidden").toBool());

        QQuickItem* gone = rowOf(78003);
        QSignalSpy goneMenu(gone, SIGNAL(menuClicked(double,double)));
        QTest::mouseClick(window, Qt::RightButton, {}, spot(gone, "textBox", QPointF(10, 8)));
        QTest::mouseDClick(window, Qt::LeftButton, {}, spot(gone, "textBox", QPointF(10, 8)));
        TestSupport::waitForUiSettled(window, 200);
        QCOMPARE(goneMenu.count(), 0);
        QVERIFY(!gone->property("bodyHidden").toBool());

        QQuickItem* linked = rowOf(78002);
        client.setLoggedInForTesting(true);
        QTest::mouseMove(window, spot(linked, "textBox", QPointF(20, 8)));
        QTRY_COMPARE(linked->cursor().shape(), Qt::PointingHandCursor);
        QSignalSpy link(linked, SIGNAL(linkClicked(QString)));
        QTest::mousePress(window, Qt::LeftButton, {}, spot(linked, "textBox", QPointF(20, 8)));
        QTest::mouseRelease(window, Qt::LeftButton, {}, spot(linked, "bubbleBox", QPointF(2, 2)));
        QCOMPARE(link.count(), 0);

        QQuickItem* reply = rowOf(78001);
        QSignalSpy quote(reply, SIGNAL(quoteClicked()));
        QTest::mouseClick(window, Qt::LeftButton, {}, spot(reply, "textBox", QPointF(10, -20)));
        QTRY_COMPARE(quote.count(), 1);

        QSignalSpy menu(first, SIGNAL(menuClicked(double,double)));
        QTest::mouseClick(window, Qt::RightButton, {}, spot(first, "textBox", QPointF(10, 8)));
        QTRY_COMPARE(menu.count(), 1);
        QTest::keyClick(window, Qt::Key_Escape);
    }

    void testMessageFramesHoldEveryBody() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("ChatMessageRow|ChatMessageStatusRow|ChatMessageActions|ChatMessageReactions|inding loop detected for property \"(?!atYBeginning)")));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        const QString longText = QStringLiteral("Tin dài hơn một chút để chữ phải xuống dòng, vì bong bóng chỉ rộng tới một mức nhất định rồi thôi, nên dòng thứ hai sẽ xuất hiện ở đây.");
        const auto thread = [&](const QString& conv, bool group) {
            QVector<MessageItem> items;
            const auto add = [&](const QString& text, bool mine) -> MessageItem& {
                MessageItem m;
                m.id = conv + QString::number(100 + items.size());
                m.cliMsgId = m.id;
                m.ts = 1760000000000 + items.size() * 20000 + (items.size() / 5) * 3600000LL;
                m.timeStr = QStringLiteral("10:%1").arg(10 + items.size());
                m.text = text;
                m.isMine = mine;
                m.senderId = mine ? QStringLiteral("u-me") : QStringLiteral("u-1");
                m.senderName = mine ? QString() : QStringLiteral("Người mẫu");
                m.status = mine ? QStringLiteral("sent") : QString();
                items.append(m);
                return items.last();
            };
            add(QStringLiteral("Chào"), false);
            add(longText, false);
            add(QStringLiteral("Ngắn\ndòng hai dài hơn dòng một\n\ndòng bốn"), false);
            add(longText, true);
            add(QStringLiteral("Ừ"), true);
            add(QStringLiteral("Xem https://example.invalid/duong-dan và ") + longText, false);
            add(QStringLiteral("Vui quá 😀 đi thôi 👍"), false);
            add(QStringLiteral("😀"), false);
            add(QStringLiteral("😀👍"), true);
            MessageItem& bold = add(QStringLiteral("Chữ đậm và chữ đỏ trong cùng một tin"), true);
            bold.extra.insert(QStringLiteral("styles"), QVariantList{QVariantMap{{"start", 0}, {"len", 7}, {"st", "b"}},
                                                                    QVariantMap{{"start", 11}, {"len", 6}, {"st", "c_db342e,i"}}});
            MessageItem& quoted = add(QStringLiteral("Trả lời"), false);
            quoted.quoteMsgId = conv + QStringLiteral("100");
            quoted.quoteSender = QStringLiteral("Người mẫu");
            quoted.quoteText = QStringLiteral("Chào");
            MessageItem& longQuote = add(longText, true);
            longQuote.quoteMsgId = conv + QStringLiteral("101");
            longQuote.quoteSender = QStringLiteral("Người mẫu có một cái tên rất dài");
            longQuote.quoteText = longText + longText;
            MessageItem& lines = add(QStringLiteral("Trích nhiều dòng"), true);
            lines.quoteMsgId = conv + QStringLiteral("102");
            lines.quoteSender = QStringLiteral("Bạn");
            lines.quoteText = QStringLiteral("một\nhai\nba");
            MessageItem& recalled = add(QStringLiteral("Đã gỡ"), false);
            recalled.isRecalled = true;
            recalled.extra.insert(QStringLiteral("recall"), QStringLiteral("undo"));
            MessageItem& liked = add(QStringLiteral("Được thả tim"), false);
            liked.reaction = QStringLiteral("❤ 2");
            MessageItem& likedMine = add(QStringLiteral("Tôi cũng được thả tim"), true);
            likedMine.reaction = QStringLiteral("👍 1");
            add(QStringLiteral("Tin bị lỗi"), true).status = QStringLiteral("failed");
            MessageItem& last = add(QStringLiteral("Tin cuối"), true);
            last.status = QStringLiteral("seen");
            if (group) {
                for (int i = 0; i < 7; ++i) {
                    items[items.size() - 3].seenUids.append(QStringLiteral("u-%1").arg(i + 1));
                    last.seenUids.append(QStringLiteral("u-%1").arg(i + 1));
                }
            }
            client.messageModel()->mergeMessages(conv, items);
        };
        ConversationItem group;
        group.id = QStringLiteral("g-draw");
        group.name = QStringLiteral("Nhóm mẫu");
        group.isGroup = true;
        client.conversationModel()->setConversations({group});
        thread(QStringLiteral("g-draw"), true);
        thread(QStringLiteral("u-1"), false);

        QTemporaryDir pictures;
        const auto picture = [&](const QString& name, int w, int h, const QColor& color) {
            QImage image(w, h, QImage::Format_RGB32);
            image.fill(color);
            const QString path = pictures.filePath(name);
            image.save(path);
            return QUrl::fromLocalFile(path).toString();
        };
        const QString wide = picture(QStringLiteral("wide.png"), 640, 360, QColor(40, 120, 200));
        const QString tall = picture(QStringLiteral("tall.png"), 300, 500, QColor(200, 120, 40));
        QVector<MessageItem> bodies;
        const auto body = [&](const QString& type, const QString& text, bool mine) -> MessageItem& {
            MessageItem m;
            m.id = QString::number(5000 + bodies.size());
            m.cliMsgId = m.id;
            m.ts = 1760000000000 + bodies.size() * 400000 + (bodies.size() / 9) * 90000000LL;
            m.timeStr = QStringLiteral("11:%1").arg(10 + bodies.size());
            m.messageType = type;
            m.text = text;
            m.isMine = mine;
            m.senderId = mine ? QStringLiteral("u-me") : QStringLiteral("u-1");
            m.senderName = mine ? QString() : QStringLiteral("Người mẫu");
            m.status = mine ? QStringLiteral("sent") : QString();
            bodies.append(m);
            return bodies.last();
        };
        const auto sized = [&](MessageItem& item, bool portrait) {
            item.mediaUrl = portrait ? tall : wide;
            item.extra.insert(QStringLiteral("mediaW"), portrait ? 300 : 640);
            item.extra.insert(QStringLiteral("mediaH"), portrait ? 500 : 360);
        };
        for (const bool mine : {false, true}) {
            sized(body(QStringLiteral("image"), QString(), mine), false);
            sized(body(QStringLiteral("image"), QStringLiteral("Chú thích ngắn"), mine), true);
            MessageItem& captioned = body(QStringLiteral("image"), longText, mine);
            sized(captioned, false);
            captioned.quoteMsgId = QStringLiteral("5000");
            captioned.quoteSender = QStringLiteral("Người mẫu");
            captioned.quoteText = longText;
            captioned.reaction = QStringLiteral("❤ 2");
            body(QStringLiteral("sticker"), QString(), mine).mediaUrl = tall;
            for (int i = 0; i < 3; ++i) {
                MessageItem& tile = body(QStringLiteral("image"), QString(), mine);
                sized(tile, i == 1);
                tile.ts = bodies.at(bodies.size() - 1 - i).ts + i * 1000;
                tile.extra.insert(QStringLiteral("groupLayoutId"), mine ? QStringLiteral("L1") : QStringLiteral("L2"));
            }
            MessageItem& file = body(QStringLiteral("file"), QStringLiteral("Bao-cao-mau.pdf"), mine);
            file.href = QStringLiteral("https://example.invalid/Bao-cao-mau.pdf");
            file.fileSize = 123456;
            MessageItem& gone = body(QStringLiteral("file"), QStringLiteral("Da-go.pdf"), mine);
            gone.isRecalled = true;
            gone.extra.insert(QStringLiteral("recall"), QStringLiteral("undo"));
            MessageItem& link = body(QStringLiteral("link"), QStringLiteral("Trang mẫu có tên dài"), mine);
            link.href = QStringLiteral("https://example.invalid/trang");
            link.extra.insert(QStringLiteral("desc"), longText);
            MessageItem& voice = body(QStringLiteral("voice"), QStringLiteral("Tin nhắn thoại"), mine);
            voice.href = QStringLiteral("https://example.invalid/a.m4a");
            MessageItem& call = body(QStringLiteral("call"), QStringLiteral("Cuộc gọi thoại"), mine);
            call.extra.insert(QStringLiteral("duration"), QStringLiteral("01:20"));
            body(QStringLiteral("card"), QStringLiteral("Người trong danh thiếp"), mine).extra.insert(QStringLiteral("phone"), QStringLiteral("0900000000"));
            MessageItem& bank = body(QStringLiteral("bankcard"), QStringLiteral("ACB · 19176667"), mine);
            bank.extra = {{"accountNumber", "19176667"}, {"bankName", "ACB"}, {"binBank", 970416}, {"accountHolder", "FIXTURE HOLDER"}};
            MessageItem& place = body(QStringLiteral("location"), QStringLiteral("Địa điểm mẫu"), mine);
            place.extra = {{"lat", 10.5}, {"lng", 106.5}};
            place.quoteMsgId = QStringLiteral("5000");
            place.quoteSender = QStringLiteral("Người mẫu");
            place.quoteText = QStringLiteral("Ở đâu");
            body(QStringLiteral("text"), QStringLiteral("Ừ"), mine).extra.insert(QStringLiteral("urgency"), 1);
            body(QStringLiteral("text"), longText, mine).extra.insert(QStringLiteral("urgency"), 2);
            body(QStringLiteral("text"), QStringLiteral("Được chia sẻ"), mine).extra =
                {{"sharedMsgId", "5000"}, {"sharedConvId", "u-1"}, {"sharedConvName", "Nhóm mẫu"}, {"sharedName", "Người mẫu"}};
            body(QStringLiteral("system"), QStringLiteral("Người mẫu đã đổi tên nhóm"), false);
            body(QStringLiteral("ecard"), QStringLiteral("Chúc mừng sinh nhật"), false).extra.insert(QStringLiteral("desc"), QStringLiteral("Lời chúc mẫu"));
            MessageItem& poll = body(QStringLiteral("poll"), QStringLiteral("Đi đâu?"), mine);
            poll.pollData = {{"poll_id", 77 + int(mine)}, {"question", "Đi đâu?"},
                             {"options", QVariantList{QVariantMap{{"content", "Biển"}, {"option_id", 1}}, QVariantMap{{"content", "Núi"}, {"option_id", 2}}}}};
        }
        body(QStringLiteral("text"), longText.repeated(62), false);
        body(QStringLiteral("text"), QStringLiteral("Tin mới một"), false);
        body(QStringLiteral("text"), QStringLiteral("Tin mới hai"), false);
        ConversationItem mixed = group;
        mixed.id = QStringLiteral("g-body");
        client.conversationModel()->setConversations({group, mixed});
        client.messageModel()->mergeMessages(QStringLiteral("g-body"), bodies);

        QQmlApplicationEngine engine;
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("media", new AvatarImageProvider(false));
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        client.selectConversation(QStringLiteral("g-draw"), QStringLiteral("Nhóm mẫu"), QString());
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1200, 1050);
        TestSupport::waitForUiSettled(window, 600);
        QVERIFY(client.currentConversationIsGroup());
        auto* list = window->findChild<QQuickItem*>(QStringLiteral("messageList"));
        QVERIFY(list != nullptr);
        QTest::mouseMove(window, QPoint(2, 2));

        QQmlComponent plainText(&engine);
        plainText.setData("import QtQuick\nText { wrapMode: Text.WrapAtWordBoundaryOrAnywhere }", QUrl());
        std::unique_ptr<QQuickItem> reference(qobject_cast<QQuickItem*>(plainText.create()));
        QVERIFY(reference != nullptr);

        QStringList problems;
        int checked = 0;
        const auto checkRow = [&](MessageRowItem* row, const QString& scene) {
            const QString tag = scene + QLatin1Char('_') + row->property("msgId").toString();
            const auto expect = [&](bool ok, const char* what) {
                if (!ok) problems << tag + QLatin1Char(' ') + QLatin1String(what);
            };
            const auto near = [](qreal a, qreal b) { return qAbs(a - b) < 0.51; };
            const MessageRowItem::Parts& parts = row->layoutParts();
            const int kind = row->property("cardKind").toInt();
            const bool photo = row->property("isPhoto").toBool();
            const bool pictures = row->property("hasMedia").toBool();
            const QRectF whole(0.0, 0.0, row->width(), parts.height);
            const auto placed = [&](QQuickItem* item, const QRectF& rect, const char* what) {
                expect(!rect.isEmpty() && whole.contains(rect), what);
                expect(item && item->position() == rect.topLeft() && qAbs(rect.width() - item->width()) < 1.0 && qAbs(rect.height() - item->height()) < 1.0, what);
            };
            ++checked;
            expect(near(row->height(), parts.height + ScenePaint::dp(row->lastInGroup() ? 10 : 2) + ScenePaint::dp(14)), "row height");
            expect(parts.datePill.isEmpty() == row->dateText().isEmpty(), "date");
            if (row->property("unreadMarker").toBool()) placed(row->unreadPart(), parts.unread, "unread bar");
            else expect(parts.unread.isEmpty(), "no unread bar");
            if (!row->framed()) {
                placed(row->plainPart(), parts.plain, "plain body");
                expect(parts.bubble.isEmpty() && parts.content.isEmpty() && parts.footer.isEmpty() && parts.avatar.isEmpty(), "no frame");
                return;
            }
            const qreal columnLeft = ScenePaint::dp(16) + ScenePaint::dp(32) + 8;
            expect(whole.contains(parts.content), "content inside the row");
            expect(row->authorRight() ? near(parts.content.right(), row->width() - 24.0) : near(parts.content.left(), columnLeft), "side");
            expect(parts.avatar.isEmpty() == (row->authorRight() || !row->firstInGroup()), "avatar");
            expect(parts.sender.isEmpty() == row->senderLabel().isEmpty(), "sender");
            expect(parts.media.isEmpty() != pictures, "media");
            if (pictures) placed(row->mediaPart(), parts.media, "media place");
            expect(parts.bubble.isEmpty() == row->bubbleHidden(), "bubble");
            expect(parts.body.isEmpty() != (row->property("cardShown").toBool() || row->longBody()), "body");
            if (!parts.body.isEmpty()) placed(row->bodyPart(), parts.body, "body place");
            if (kind == 0 || row->isRecalled()) expect(parts.text.isEmpty() == (row->bubbleHidden() || !row->textShown()), "text");
            if (photo && !row->bubbleHidden()) expect(near(parts.bubble.width(), parts.media.width()) && near(parts.bubble.top(), parts.media.bottom()), "caption");
            const QRectF bubble = parts.bubble.adjusted(-0.5, -0.5, 0.5, 0.5);
            for (const QRectF& inner : {parts.quote, parts.body, parts.text, parts.note}) expect(inner.isEmpty() || bubble.contains(inner), "inside the bubble");
            qreal bottom = 0.0;
            for (const QRectF& part : {parts.datePill, parts.unread, parts.head, parts.sender, parts.media, parts.quote, parts.body, parts.text == parts.body ? QRectF() : parts.text,
                                       parts.note, parts.footer}) {
                if (part.isEmpty()) continue;
                expect(part.top() >= bottom - 0.5, "parts overlap");
                bottom = part.bottom();
            }
            if (!parts.text.isEmpty() && !row->longBody() && !row->hasRichMarkup() && row->jumboEmojiSize() == 0 && !row->isRecalled()) {
                QFont font = ScenePaint::uiFont(ScenePaint::fontPx(14, 11));
                reference->setProperty("font", font);
                reference->setProperty("text", row->text());
                reference->setWidth(qCeil(parts.text.width()));
                expect(near(reference->implicitHeight(), parts.text.height()), "text height");
            }
        };
        const auto checkAll = [&](const QString& scene, int expected) {
            TestSupport::waitForUiSettled(window, 300);
            list->setProperty("cacheBuffer", 40000);
            const auto built = [&] {
                const QList<QQuickItem*> items = list->property("contentItem").value<QQuickItem*>()->childItems();
                return std::count_if(items.cbegin(), items.cend(), [](QQuickItem* item) {
                    const auto* row = qobject_cast<MessageRowItem*>(item);
                    return row && row->drawn();
                });
            };
            if (!QTest::qWaitFor([&] { return built() == expected; }, 10000)) problems << scene + QStringLiteral(" rows not built");
            TestSupport::waitForUiSettled(window, 300);
            int rows = 0;
            QRectF previous;
            QList<QQuickItem*> items = list->property("contentItem").value<QQuickItem*>()->childItems();
            std::sort(items.begin(), items.end(), [](const QQuickItem* a, const QQuickItem* b) { return a->y() < b->y(); });
            for (QQuickItem* item : std::as_const(items)) {
                auto* row = qobject_cast<MessageRowItem*>(item);
                if (!row || !row->drawn()) continue;
                ++rows;
                if (previous.isValid() && qAbs(row->y() - previous.bottom()) > 0.01) problems << scene + QStringLiteral(" gap above ") + row->property("msgId").toString();
                previous = QRectF(row->x(), row->y(), row->width(), row->height());
                checkRow(row, scene);
            }
            if (rows != expected) problems << QStringLiteral("%1 has %2 rows, not %3").arg(scene).arg(rows).arg(expected);
        };
        const auto checkScenes = [&](const QString& name, int expected) {
            checkAll(name, expected);
            themeMgr.setInterfaceScalePercent(125);
            window->resize(1037, 1050);
            checkAll(name + QStringLiteral("_large"), expected);
            client.settings()->setOwnMessageSide(QStringLiteral("left"));
            checkAll(name + QStringLiteral("_left"), expected);
            client.settings()->setOwnMessageSide(QStringLiteral("right"));
            themeMgr.setInterfaceScalePercent(100);
            window->resize(1200, 1050);
        };
        checkScenes(QStringLiteral("group"), 18);
        client.selectConversation(QStringLiteral("u-1"), QStringLiteral("Người mẫu"), QString());
        checkScenes(QStringLiteral("direct"), 18);
        client.selectConversation(QStringLiteral("g-body"), QStringLiteral("Nhóm mẫu"), QString());
        TestSupport::waitForUiSettled(window, 600);
        client.messageModel()->setUnreadMarker(QStringLiteral("g-body"), 2);
        checkScenes(QStringLiteral("body"), int(bodies.size()) - 4);
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));
        QCOMPARE(checked, 3 * (18 + 18 + int(bodies.size()) - 4));

        const auto rowOf = [&](const QString& id) -> MessageRowItem* {
            for (QQuickItem* item : list->property("contentItem").value<QQuickItem*>()->childItems())
                if (auto* row = qobject_cast<MessageRowItem*>(item); row && row->property("msgId").toString() == id) return row;
            return nullptr;
        };
        const auto shownRow = [&](int index) {
            QMetaObject::invokeMethod(list, "positionViewAtIndex", Q_ARG(int, index), Q_ARG(int, 1));
            TestSupport::waitForUiSettled(window, 300);
            return QPointer<MessageRowItem>(rowOf(bodies.at(index).id));
        };
        const QPointer<MessageRowItem> photo = shownRow(1);
        QVERIFY(photo && photo->mediaPart());
        photo->setProperty("swipeOffset", 30.0);
        QCOMPARE(photo->mediaPart()->position(), photo->layoutParts().media.topLeft() + QPointF(30.0, 0.0));
        photo->setProperty("swipeOffset", 0.0);
        QCOMPARE(photo->mediaPart()->position(), photo->layoutParts().media.topLeft());

        const qreal before = photo->contentHeight();
        client.messageModel()->setReaction(QStringLiteral("g-body"), photo->property("msgId").toString(), QStringLiteral("👍 1"));
        QCOMPARE(photo->contentHeight(), before + 12.0);
        client.messageModel()->markRecalled(QStringLiteral("g-body"), photo->property("msgId").toString(), QStringLiteral("Đã thu hồi"));
        QTRY_VERIFY(photo && photo->layoutParts().media.isEmpty());
        QVERIFY(!photo->layoutParts().text.isEmpty());
        QVERIFY(photo->contentHeight() < before);

        const QPointer<MessageRowItem> file = shownRow(7);
        QVERIFY(file && file->bodyPart());
        client.settings()->setAntiPeeking(true);
        QTRY_VERIFY(file && qFuzzyCompare(file->bodyPart()->opacity(), 0.08));
        QCOMPARE(file->partOpacity(), 0.08);
        client.settings()->setAntiPeeking(false);
        QTRY_VERIFY(file && qFuzzyCompare(file->bodyPart()->opacity(), 1.0));

        const QPointer<MessageRowItem> translated = shownRow(15);
        QVERIFY(translated && translated->layoutParts().note.isEmpty());
        const QRectF alone = translated->bubbleBox();
        client.translator()->setEndpointsForTesting(QUrl(QStringLiteral("http://127.0.0.1:9/")), QUrl(QStringLiteral("http://127.0.0.1:9/")));
        client.translator()->restore(QStringLiteral("on"), QStringLiteral("en"));
        client.translator()->translate(translated->property("msgId").toString(), QStringLiteral("Tin cần dịch"));
        QTRY_VERIFY(translated && !translated->layoutParts().note.isEmpty());
        QVERIFY(translated->bubbleBox().height() > alone.height());
        checkRow(translated, QStringLiteral("translated"));
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));
    }

    void testDeleteForMeUndoAndRollback() {
        const QString peer = QStringLiteral("u-del-undo");
        int deleteCalls = 0;
        bool failDelete = false;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("delete"))) return TestSupport::jsonEnvelope(1);
            ++deleteCalls;
            return failDelete ? TestSupport::jsonEnvelope(1) : TestSupport::jsonEnvelope(0);
        });
        ZaloClient client;
        ThemeManager theme;
        SystemTrayController tray;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-del-owner"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-del-owner")));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto msg = [&](const QString& id, qint64 age, const QString& text) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "0"}, {"idTo", peer}, {"msgType", "webchat"},
                               {"content", text}, {"ts", QString::number(now - age)}};
        };
        emit client.apiClient()->session()->messagesReceived(
            QJsonArray{msg(QStringLiteral("8801"), 3000, QStringLiteral("one")),
                       msg(QStringLiteral("8802"), 2000, QStringLiteral("two")),
                       msg(QStringLiteral("8803"), 1000, QStringLiteral("three"))},
            false, false);
        client.selectConversation(peer, QStringLiteral("Fixture Undo"), QString());
        auto* removal = client.removal();
        auto* messages = client.messageModel();

        removal->deleteMessagesForMe({QStringLiteral("8801"), QStringLiteral("8802")});
        QCOMPARE(removal->pendingMessageDeleteCount(), 2);
        QVERIFY(!messages->contains(peer, QStringLiteral("8801")));
        QVERIFY(!messages->contains(peer, QStringLiteral("8802")));
        QVERIFY(messages->contains(peer, QStringLiteral("8803")));
        QCOMPARE(deleteCalls, 0);

        removal->undoDeleteMessages();
        QCOMPARE(removal->pendingMessageDeleteCount(), 0);
        QVERIFY(messages->contains(peer, QStringLiteral("8801")));
        QVERIFY(messages->contains(peer, QStringLiteral("8802")));
        QCOMPARE(messages->rowCount(), 3);
        QCOMPARE(deleteCalls, 0);

        failDelete = true;
        removal->deleteMessageForMe(QStringLiteral("8801"));
        QCOMPARE(removal->pendingMessageDeleteCount(), 1);
        removal->deleteMessageForMe(QStringLiteral("8802"));
        QCOMPARE(removal->pendingMessageDeleteCount(), 1);
        QTRY_COMPARE(deleteCalls, 1);
        QTRY_VERIFY(messages->contains(peer, QStringLiteral("8801")));
        removal->undoDeleteMessages();
        QVERIFY(messages->contains(peer, QStringLiteral("8802")));

        QQmlApplicationEngine engine;
        engine.addImageProvider(QStringLiteral("avatar"), new AvatarImageProvider);
        engine.addImageProvider(QStringLiteral("media"), new AvatarImageProvider(false));
        engine.addImageProvider(QStringLiteral("icon"), new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath(QStringLiteral("qrc:/"));
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        auto* bar = window->findChild<QQuickItem*>(QStringLiteral("undoMessageDeleteBar"));
        auto* button = window->findChild<QQuickItem*>(QStringLiteral("undoMessageDeleteButton"));
        QVERIFY(bar != nullptr && button != nullptr);
        QVERIFY(!bar->isVisible());

        removal->deleteMessageForMe(QStringLiteral("8803"));
        QTRY_VERIFY(bar->isVisible());
        QVERIFY(!messages->contains(peer, QStringLiteral("8803")));
        QMetaObject::invokeMethod(button, "click");
        QTRY_VERIFY(!bar->isVisible());
        QVERIFY(messages->contains(peer, QStringLiteral("8803")));
    }
};

int runChatMessagesTests(int argc, char** argv) { return runSuite<TestSystemChatMessages>(argc, argv); }

#include "test_system_chat_messages.moc"
