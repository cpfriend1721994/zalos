#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QScopedPointer>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QtQml/QQmlExtensionPlugin>

#include <memory>

#include "core/models/conversation_model.h"
#include "core/models/emoji_catalog.h"
#include "core/network/gif_library.h"
#include "core/network/pin_board.h"
#include "core/network/sticker_store.h"
#include "core/network/user_profile.h"
#include "core/network/zalo_api_client.h"
#include "core/network/zalo_session.h"
#include "core/platform/render_settings.h"
#include "core/platform/system_tray.h"
#include "core/platform/theme_manager.h"
#include "test_settle.h"
#include "test_support_loopback.h"
#include "test_system_support.h"

Q_IMPORT_QML_PLUGIN(ZalosPlugin)

namespace {

class QmlWarningGuard {
public:
    QmlWarningGuard() {
        QTest::failOnWarning(QRegularExpression(
            QStringLiteral("[Bb]inding loop|TypeError|ReferenceError|Unable to assign|Cannot anchor to an item|bound component|Component is not ready")));
    }
};

QQuickItem* findListView(QQuickItem* root) {
    if (!root) return nullptr;
    if (root->inherits("QQuickListView")) return root;
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* hit = findListView(child)) return hit;
    }
    return nullptr;
}

QQuickItem* findHorizontalListView(QQuickItem* root) {
    if (!root) return nullptr;
    if (root->inherits("QQuickListView") && root->property("orientation").toInt() == Qt::Horizontal) return root;
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* hit = findHorizontalListView(child)) return hit;
    }
    return nullptr;
}

QQuickItem* findEmojiRowItem(QQuickItem* root) {
    if (!root) return nullptr;
    if (root->metaObject()->className() == QByteArrayLiteral("Zalos::Core::Paint::EmojiRowItem")) return root;
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* hit = findEmojiRowItem(child)) return hit;
    }
    return nullptr;
}

QQuickItem* itemAt(QQuickItem* listView, int index) {
    QQuickItem* item = nullptr;
    if (!listView) return nullptr;
    QMetaObject::invokeMethod(listView, "itemAtIndex", Q_RETURN_ARG(QQuickItem*, item), Q_ARG(int, index));
    return item;
}

QString firstTextMatching(QQuickItem* root, const QString& needle) {
    if (!root) return {};
    if (root->inherits("QQuickText")) {
        const QString text = root->property("text").toString();
        if (text.contains(needle)) return text;
    }
    for (QQuickItem* child : root->childItems()) {
        const QString found = firstTextMatching(child, needle);
        if (!found.isEmpty()) return found;
    }
    return {};
}

int delegateChildCount(QQuickItem* listView) {
    auto* content = listView ? listView->property("contentItem").value<QQuickItem*>() : nullptr;
    if (!content) return 0;
    int count = 0;
    for (QQuickItem* child : content->childItems()) {
        if (child->objectName() == QLatin1String("comboBoxItem") || child->inherits("QQuickItem")) {
            if (child->width() > 0 && child->height() > 0) ++count;
        }
    }
    return count;
}

void scrollVerticalAndBack(QQuickWindow* window, QQuickItem* listView) {
    const qreal height = listView->height();
    const qreal contentHeight = listView->property("contentHeight").toReal();
    QVERIFY(contentHeight > height);
    const qreal maxY = contentHeight - height;
    const int steps = 6;
    for (int s = 1; s <= steps; ++s) {
        listView->setProperty("contentY", (maxY * s) / steps);
        TestSupport::waitForUiSettled(window, 150);
    }
    for (int s = steps - 1; s >= 0; --s) {
        listView->setProperty("contentY", (maxY * s) / steps);
        TestSupport::waitForUiSettled(window, 150);
    }
}

void scrollHorizontalAndBack(QQuickWindow* window, QQuickItem* listView) {
    const qreal width = listView->width();
    const qreal contentWidth = listView->property("contentWidth").toReal();
    QVERIFY(contentWidth > width);
    const qreal maxX = contentWidth - width;
    const int steps = 6;
    for (int s = 1; s <= steps; ++s) {
        listView->setProperty("contentX", (maxX * s) / steps);
        TestSupport::waitForUiSettled(window, 150);
    }
    for (int s = steps - 1; s >= 0; --s) {
        listView->setProperty("contentX", (maxX * s) / steps);
        TestSupport::waitForUiSettled(window, 150);
    }
}

}

class TestListViewReuse : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testZKeyListReuseAndReactivity() {
        QmlWarningGuard warningGuard;
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;

        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.setData(R"(import QtQuick
import Zalos
Window {
    id: win
    width: 360; height: 280; visible: true
    color: ThemeManager.chatBackgroundColor
    ListModel { id: keyModel }
    ZKeyList {
        id: keyList
        objectName: "testKeyList"
        anchors.fill: parent
        clip: true
        model: keyModel
        delegate: PersonRowItem {
            id: keyRow
            required property int index
            required property string itemLabel
            ListView.onPooled: keyRow.reusing = true
            ListView.onReused: keyRow.reusing = false
            width: keyList.width
            height: 44
            avatarSize: 28
            personName: keyRow.itemLabel
            title: keyRow.itemLabel
        }
    }
    Component.onCompleted: {
        for (let i = 0; i < 45; ++i) keyModel.append({ itemLabel: "Key Item " + i });
    }
    function mutateRows(): void {
        keyModel.setProperty(0, "itemLabel", "Mutated Key 0");
        keyModel.setProperty(44, "itemLabel", "Mutated Key 44");
    }
})", QUrl());
        QScopedPointer<QObject> root(comp.create());
        QVERIFY2(root, qPrintable(comp.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        TestSupport::waitForUiSettled(window, 300);

        QQuickItem* keyList = window->findChild<QQuickItem*>(QStringLiteral("testKeyList"));
        QVERIFY(keyList != nullptr);
        QCOMPARE(keyList->property("reuseItems").toBool(), true);
        QCOMPARE(keyList->property("count").toInt(), 45);

        scrollVerticalAndBack(window, keyList);
        QVERIFY(delegateChildCount(keyList) < 45);

        QQuickItem* first = nullptr;
        QTRY_VERIFY((first = itemAt(keyList, 0)) != nullptr);
        QCOMPARE(first->property("reusing").toBool(), false);
        QCOMPARE(first->property("title").toString(), QStringLiteral("Key Item 0"));

        QVERIFY(QMetaObject::invokeMethod(window, "mutateRows"));
        TestSupport::waitForUiSettled(window, 200);
        QTRY_COMPARE(itemAt(keyList, 0)->property("title").toString(), QStringLiteral("Mutated Key 0"));

        const qreal maxY = keyList->property("contentHeight").toReal() - keyList->height();
        keyList->setProperty("contentY", maxY);
        TestSupport::waitForUiSettled(window, 200);
        QQuickItem* last = nullptr;
        QTRY_VERIFY((last = itemAt(keyList, 44)) != nullptr);
        QCOMPARE(last->property("reusing").toBool(), false);
        QCOMPARE(last->property("title").toString(), QStringLiteral("Mutated Key 44"));
    }

    void testZComboBoxReuseAndReactivity() {
        QmlWarningGuard warningGuard;
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;

        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.setData(R"(import QtQuick
import Zalos
Window {
    id: win
    width: 480; height: 420; visible: true
    color: ThemeManager.chatBackgroundColor
    ListModel { id: comboModel }
    ZComboBox {
        id: combo
        objectName: "testCombo"
        x: 20; y: 20; width: 240
        model: comboModel
        textRole: "label"
        iconRole: "icon"
        fontFamilyRole: "fontFamily"
        currentIndex: 0
    }
    Component.onCompleted: {
        for (let i = 0; i < 45; ++i) {
            comboModel.append({ label: "Option " + i, icon: i % 2 === 0 ? "star" : "heart", fontFamily: "Sans" });
        }
    }
    function mutateRows(): void {
        comboModel.setProperty(0, "label", "Updated Option 0");
        comboModel.setProperty(0, "icon", "check");
        comboModel.setProperty(44, "label", "Updated Option 44");
    }
})", QUrl());
        QScopedPointer<QObject> root(comp.create());
        QVERIFY2(root, qPrintable(comp.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        TestSupport::waitForUiSettled(window, 300);

        QQuickItem* combo = window->findChild<QQuickItem*>(QStringLiteral("testCombo"));
        QVERIFY(combo != nullptr);
        QObject* popup = combo->property("popup").value<QObject*>();
        QVERIFY(popup != nullptr);
        QVERIFY(QMetaObject::invokeMethod(popup, "open"));
        TestSupport::waitForUiSettled(window, 300);

        QQuickItem* popupList = popup->property("contentItem").value<QQuickItem*>();
        QVERIFY(popupList != nullptr);
        QCOMPARE(popupList->property("reuseItems").toBool(), true);
        QCOMPARE(popupList->property("count").toInt(), 45);

        scrollVerticalAndBack(window, popupList);
        QVERIFY(delegateChildCount(popupList) < 45);

        QQuickItem* row0 = nullptr;
        QTRY_VERIFY((row0 = itemAt(popupList, 0)) != nullptr);
        QCOMPARE(row0->property("reusing").toBool(), false);
        QCOMPARE(firstTextMatching(row0, QStringLiteral("Option 0")), QStringLiteral("Option 0"));

        QVERIFY(QMetaObject::invokeMethod(window, "mutateRows"));
        TestSupport::waitForUiSettled(window, 200);
        QTRY_COMPARE(firstTextMatching(itemAt(popupList, 0), QStringLiteral("Updated Option 0")),
                     QStringLiteral("Updated Option 0"));
        QQuickItem* row0After = itemAt(popupList, 0);
        QVERIFY(row0After != nullptr);
        bool foundCheckIcon = false;
        for (QQuickItem* child : row0After->findChildren<QQuickItem*>()) {
            if (child->property("name").toString() == QLatin1String("check")) {
                foundCheckIcon = true;
                break;
            }
        }
        QVERIFY(foundCheckIcon);

        const qreal maxY = popupList->property("contentHeight").toReal() - popupList->height();
        popupList->setProperty("contentY", maxY);
        TestSupport::waitForUiSettled(window, 200);
        QQuickItem* row44 = nullptr;
        QTRY_VERIFY((row44 = itemAt(popupList, 44)) != nullptr);
        QCOMPARE(row44->property("reusing").toBool(), false);
        QCOMPARE(firstTextMatching(row44, QStringLiteral("Updated Option 44")), QStringLiteral("Updated Option 44"));
        QVERIFY(QMetaObject::invokeMethod(popup, "close"));
    }

    void testEmojiPickerPopupGifCategoriesReuse() {
        QmlWarningGuard warningGuard;
        QString labelPrefix = QStringLiteral("Danh mục");
        TestSupport::LoopbackApi api([&labelPrefix](const TestSupport::LoopbackApi::Request& r) {
            const QString path = QUrl(r.target).path();
            if (path == QLatin1String("/api/message/giphy/cates")) {
                QJsonArray list;
                for (int i = 0; i < 28; ++i) {
                    list.append(QJsonObject{
                        {"id", QString::number(i + 1)},
                        {"name", QStringLiteral("%1 %2").arg(labelPrefix).arg(i)},
                        {"enName", QStringLiteral("Category %1").arg(i)},
                        {"keywords", QJsonArray{QStringLiteral("kw-%1").arg(i)}},
                    });
                }
                return TestSupport::jsonEnvelope(0, QJsonObject{{"data_list", list}});
            }
            if (path == QLatin1String("/api/message/giphy/trending")
                || path == QLatin1String("/api/message/giphy/search")) {
                return TestSupport::jsonEnvelope(0, QJsonObject{{"data_list", QJsonArray{}}});
            }
            return TestSupport::jsonEnvelope(0, QJsonObject{});
        });

        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setLoggedInForTesting(true);
        client.setAppLanguage(QStringLiteral("vi"));

        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.setData(R"(import QtQuick
import Zalos
Window {
    id: win
    width: 420; height: 460; visible: true
    color: ThemeManager.chatBackgroundColor
    EmojiPickerPopup {
        id: picker
        objectName: "testEmojiPicker"
        x: 10; y: 10; width: 380; height: 420
        tab: 2
        Component.onCompleted: I18n.setLanguage("vi")
    }
})", QUrl());
        QScopedPointer<QObject> root(comp.create());
        QVERIFY2(root, qPrintable(comp.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTRY_COMPARE(client.gifs()->categories().size(), 28);
        TestSupport::waitForUiSettled(window, 300);

        QQuickItem* gifCategoryList = window->findChild<QQuickItem*>(QStringLiteral("gifCategoryList"));
        QVERIFY(gifCategoryList != nullptr);
        QCOMPARE(gifCategoryList->property("reuseItems").toBool(), true);
        QCOMPARE(gifCategoryList->property("count").toInt(), 28);

        scrollHorizontalAndBack(window, gifCategoryList);
        QVERIFY(delegateChildCount(gifCategoryList) < 28);

        QQuickItem* chip0 = nullptr;
        QTRY_VERIFY((chip0 = itemAt(gifCategoryList, 0)) != nullptr);
        QCOMPARE(chip0->property("reusing").toBool(), false);
        QCOMPARE(firstTextMatching(chip0, QStringLiteral("Danh mục 0")), QStringLiteral("Danh mục 0"));

        labelPrefix = QStringLiteral("Chủ đề");
        client.gifs()->reset();
        client.gifs()->loadCategories();
        QTRY_COMPARE(client.gifs()->categories().size(), 28);
        TestSupport::waitForUiSettled(window, 200);
        QTRY_COMPARE(firstTextMatching(itemAt(gifCategoryList, 0), QStringLiteral("Chủ đề 0")),
                     QStringLiteral("Chủ đề 0"));

        const qreal maxX = gifCategoryList->property("contentWidth").toReal() - gifCategoryList->width();
        gifCategoryList->setProperty("contentX", maxX);
        TestSupport::waitForUiSettled(window, 200);
        QQuickItem* chip27 = nullptr;
        QTRY_VERIFY((chip27 = itemAt(gifCategoryList, 27)) != nullptr);
        QCOMPARE(chip27->property("reusing").toBool(), false);
        QCOMPARE(firstTextMatching(chip27, QStringLiteral("Chủ đề 27")), QStringLiteral("Chủ đề 27"));
    }

    void testUserProfileMutualGroupsReuse() {
        QmlWarningGuard warningGuard;
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            const QString path = QUrl(r.target).path();
            if (path == QLatin1String("/api/friend/group/related")) {
                QJsonArray arr;
                for (int i = 0; i < 30; ++i) arr.append(QJsonObject{{"grid", QStringLiteral("g-mut-%1").arg(i)}});
                return TestSupport::jsonEnvelope(0, QJsonObject{{"groupRelateds", QJsonObject{{"u-peer", arr}}}});
            }
            return TestSupport::jsonEnvelope(0, QJsonObject{});
        });

        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setLoggedInForTesting(true);
        for (int i = 0; i < 30; ++i) {
            const QString gid = QStringLiteral("g-mut-%1").arg(i);
            const QString gname = QStringLiteral("Mutual Group %1").arg(i);
            client.setGroupForTesting(gid, gname, QString());
            ConversationItem item;
            item.id = gid;
            item.name = gname;
            item.lastTs = 1000 + i;
            item.isGroup = true;
            item.memberCount = 5 + i;
            client.conversationModel()->upsertConversation(item);
        }
        client.viewProfile(QStringLiteral("u-peer"));
        QTRY_COMPARE(client.profile()->relatedGroups().size(), 30);
        QTRY_COMPARE(client.profile()->loading(), false);

        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.setData(R"(import QtQuick
import Zalos
Window {
    id: win
    width: 400; height: 320; visible: true
    color: ThemeManager.chatBackgroundColor
    UserProfileMutualGroups {
        id: mutual
        objectName: "testMutualGroups"
        x: 20; y: 20; width: 340
    }
})", QUrl());
        QScopedPointer<QObject> root(comp.create());
        QVERIFY2(root, qPrintable(comp.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QQuickItem* mutual = window->findChild<QQuickItem*>(QStringLiteral("testMutualGroups"));
        QVERIFY(mutual != nullptr);
        mutual->setProperty("mutualExpanded", true);
        TestSupport::waitForUiSettled(window, 300);

        QQuickItem* mutGrpList = window->findChild<QQuickItem*>(QStringLiteral("mutualGroupsList"));
        QVERIFY(mutGrpList != nullptr);
        QCOMPARE(mutGrpList->property("reuseItems").toBool(), true);
        QCOMPARE(mutGrpList->property("count").toInt(), 30);

        scrollVerticalAndBack(window, mutGrpList);
        QVERIFY(delegateChildCount(mutGrpList) < 30);

        QQuickItem* row0 = nullptr;
        QTRY_VERIFY((row0 = itemAt(mutGrpList, 0)) != nullptr);
        QCOMPARE(row0->property("reusing").toBool(), false);
        QCOMPARE(row0->property("title").toString(), QStringLiteral("Mutual Group 0"));

        QVariantList mutated;
        for (int i = 0; i < 30; ++i) {
            mutated.append(QVariantMap{
                {"id", QStringLiteral("g-mut-%1").arg(i)},
                {"name", QStringLiteral("Updated Group %1").arg(i)},
                {"avatar", QString()},
                {"memberCount", 10 + i},
            });
        }
        client.profile()->setRelatedGroupsForTesting(mutated);
        TestSupport::waitForUiSettled(window, 200);
        mutual->setProperty("mutualExpanded", true);
        TestSupport::waitForUiSettled(window, 200);
        QCOMPARE(mutGrpList->property("count").toInt(), 30);
        QTRY_COMPARE(itemAt(mutGrpList, 0)->property("title").toString(), QStringLiteral("Updated Group 0"));

        const qreal maxY = mutGrpList->property("contentHeight").toReal() - mutGrpList->height();
        mutGrpList->setProperty("contentY", maxY);
        TestSupport::waitForUiSettled(window, 200);
        QQuickItem* row29 = nullptr;
        QTRY_VERIFY((row29 = itemAt(mutGrpList, 29)) != nullptr);
        QCOMPARE(row29->property("reusing").toBool(), false);
        QCOMPARE(row29->property("title").toString(), QStringLiteral("Updated Group 29"));
    }

    void testChatPinOverlayReuse() {
        QmlWarningGuard warningGuard;
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        const QString convId = QStringLiteral("u-pin-peer");
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setLoggedInForTesting(true);
        client.selectConversation(convId, QStringLiteral("Fixture Pin Peer"), QString());

        const auto makePins = [](const QString& prefix) {
            QJsonArray arr;
            for (int i = 0; i < 30; ++i) {
                const QJsonObject params{
                    {"senderName", QStringLiteral("Sender %1").arg(i)},
                    {"title", QStringLiteral("%1 %2").arg(prefix).arg(i)},
                };
                arr.append(QJsonObject{
                    {"id", i + 1},
                    {"type", 1},
                    {"params", QString::fromUtf8(QJsonDocument(params).toJson(QJsonDocument::Compact))},
                });
            }
            return QJsonObject{{"data", arr}};
        };
        client.pins()->applyListForTesting(convId, makePins(QStringLiteral("Pin Item")), false);
        QCOMPARE(client.pins()->pins().size(), 30);

        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.setData(R"(import QtQuick
import Zalos
Window {
    id: win
    width: 520; height: 460; visible: true
    color: ThemeManager.chatBackgroundColor
    ChatPinOverlay {
        id: pinOverlay
        anchors.fill: parent
    }
})", QUrl());
        QScopedPointer<QObject> root(comp.create());
        QVERIFY2(root, qPrintable(comp.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        TestSupport::waitForUiSettled(window, 300);

        QQuickItem* pinOverlay = window->findChild<QQuickItem*>();
        QQuickItem* pinList = findListView(pinOverlay ? pinOverlay : window->contentItem());
        QVERIFY(pinList != nullptr);
        QCOMPARE(pinList->property("reuseItems").toBool(), true);
        QCOMPARE(pinList->property("count").toInt(), 30);

        scrollVerticalAndBack(window, pinList);
        QVERIFY(delegateChildCount(pinList) < 30);

        QQuickItem* row0 = nullptr;
        QTRY_VERIFY((row0 = itemAt(pinList, 0)) != nullptr);
        QCOMPARE(row0->property("reusing").toBool(), false);
        QCOMPARE(row0->property("hoverable").toBool(), true);
        QCOMPARE(firstTextMatching(row0, QStringLiteral("Pin Item 0")), QStringLiteral("Pin Item 0"));

        client.pins()->applyListForTesting(convId, makePins(QStringLiteral("Updated Pin")), false);
        TestSupport::waitForUiSettled(window, 200);
        QTRY_COMPARE(firstTextMatching(itemAt(pinList, 0), QStringLiteral("Updated Pin 0")),
                     QStringLiteral("Updated Pin 0"));

        const qreal maxY = pinList->property("contentHeight").toReal() - pinList->height();
        pinList->setProperty("contentY", maxY);
        TestSupport::waitForUiSettled(window, 200);
        QQuickItem* row29 = nullptr;
        QTRY_VERIFY((row29 = itemAt(pinList, 29)) != nullptr);
        QCOMPARE(row29->property("reusing").toBool(), false);
        QCOMPARE(row29->property("hoverable").toBool(), true);
        QCOMPARE(firstTextMatching(row29, QStringLiteral("Updated Pin 29")), QStringLiteral("Updated Pin 29"));
    }

    void testEmojiRowItemClearsHoverWhenPooledAndReused() {
        QmlWarningGuard warningGuard;
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;

        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.setData(R"(import QtQuick
import Zalos
Window {
    id: win
    width: 420; height: 460; visible: true
    color: ThemeManager.chatBackgroundColor
    EmojiPickerPopup {
        id: picker
        objectName: "testEmojiHoverPicker"
        x: 10; y: 10; width: 380; height: 420
        tab: 0
    }
})", QUrl());
        QScopedPointer<QObject> root(comp.create());
        QVERIFY2(root, qPrintable(comp.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        TestSupport::waitForUiSettled(window, 300);

        QQuickItem* picker = window->findChild<QQuickItem*>(QStringLiteral("testEmojiHoverPicker"));
        QVERIFY(picker != nullptr);
        QQuickItem* emojiList = findListView(picker);
        QVERIFY(emojiList != nullptr);
        QCOMPARE(emojiList->property("reuseItems").toBool(), true);
        QVERIFY(emojiList->property("count").toInt() > 15);

        int targetIdx = -1;
        QQuickItem* targetRowItem = nullptr;
        const int total = emojiList->property("count").toInt();
        for (int i = 0; i < total && !targetRowItem; ++i) {
            QQuickItem* del = itemAt(emojiList, i);
            if (!del || del->property("isHeader").toBool()) continue;
            QQuickItem* rowItem = findEmojiRowItem(del);
            if (rowItem && rowItem->isVisible()) {
                targetIdx = i;
                targetRowItem = rowItem;
            }
        }
        QVERIFY(targetIdx >= 0 && targetRowItem != nullptr);

        const QPoint cellCenter = targetRowItem->mapToScene(QPointF(20, targetRowItem->height() / 2.0)).toPoint();
        QTest::mouseMove(window, cellCenter);
        QTRY_COMPARE(targetRowItem->property("hoveredCol").toInt(), 0);
        QTRY_VERIFY(!emojiList->property("hoveredCode").toString().isEmpty());

        const qreal maxY = emojiList->property("contentHeight").toReal() - emojiList->height();
        QVERIFY(maxY > 400.0);
        emojiList->setProperty("contentY", 400.0);
        TestSupport::waitForUiSettled(window, 300);
        QTRY_COMPARE(targetRowItem->property("hoveredCol").toInt(), -1);

        QTest::mouseMove(window, cellCenter);
        QTRY_VERIFY(!emojiList->property("hoveredCode").toString().isEmpty());
        client.emojis()->search(QStringLiteral("zzzzzz_no_match"));
        TestSupport::waitForUiSettled(window, 300);
        QCOMPARE(emojiList->property("count").toInt(), 0);
        QCOMPARE(emojiList->property("hoveredCode").toString(), QString());

        QTest::mouseMove(window, QPoint(2, 2));
        client.emojis()->search(QString());
        TestSupport::waitForUiSettled(window, 300);
        QVERIFY(emojiList->property("count").toInt() > 15);
        emojiList->setProperty("contentY", 0.0);
        TestSupport::waitForUiSettled(window, 300);
        QQuickItem* reusedDel = itemAt(emojiList, targetIdx);
        QVERIFY(reusedDel != nullptr);
        QQuickItem* reusedRowItem = findEmojiRowItem(reusedDel);
        QVERIFY(reusedRowItem != nullptr);
        QCOMPARE(reusedRowItem->property("hoveredCol").toInt(), -1);
    }

    void testStickerPackBarResetAndReloadWithoutWarnings() {
        QmlWarningGuard warningGuard;
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            const QString path = QUrl(r.target).path();
            if (path == QLatin1String("/api/message/sticker/category/list/v2")) {
                QJsonArray arr;
                for (int i = 0; i < 40; ++i) {
                    arr.append(QJsonObject{
                        {"id", 100 + i},
                        {"name", QStringLiteral("Pack %1").arg(i)},
                    });
                }
                return TestSupport::jsonEnvelope(0, QJsonObject{{"data", arr}});
            }
            return TestSupport::jsonEnvelope(0, QJsonObject{});
        });

        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setLoggedInForTesting(true);

        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent comp(&engine);
        comp.setData(R"(import QtQuick
import Zalos
Window {
    id: win
    width: 420; height: 460; visible: true
    color: ThemeManager.chatBackgroundColor
    EmojiPickerPopup {
        id: picker
        objectName: "testStickerPicker"
        x: 10; y: 10; width: 380; height: 420
        tab: 1
    }
})", QUrl());
        QScopedPointer<QObject> root(comp.create());
        QVERIFY2(root, qPrintable(comp.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        QQuickItem* picker = window->findChild<QQuickItem*>(QStringLiteral("testStickerPicker"));
        QVERIFY(picker != nullptr);
        client.stickers()->load();
        QTRY_VERIFY(client.stickers()->categories().size() > 20);
        TestSupport::waitForUiSettled(window, 300);

        QQuickItem* packBar = findHorizontalListView(picker);
        QVERIFY(packBar != nullptr);
        QCOMPARE(packBar->property("reuseItems").toBool(), true);
        QVERIFY(packBar->property("count").toInt() > 20);

        scrollHorizontalAndBack(window, packBar);
        QVERIFY(delegateChildCount(packBar) < packBar->property("count").toInt());

        client.stickers()->reset();
        TestSupport::waitForUiSettled(window, 200);
        QCOMPARE(client.stickers()->categories().size(), 0);

        client.stickers()->load();
        QTRY_VERIFY(client.stickers()->categories().size() > 20);
        TestSupport::waitForUiSettled(window, 300);

        scrollHorizontalAndBack(window, packBar);
        QQuickItem* pack0 = nullptr;
        QTRY_VERIFY((pack0 = itemAt(packBar, 0)) != nullptr);
        QCOMPARE(pack0->property("reusing").toBool(), false);
    }
};

int main(int argc, char** argv) {
    QTemporaryDir isolatedHome(QDir::tempPath() + QStringLiteral("/zalos-test-listview-reuse-XXXXXX"));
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
    Zalos::Core::Platform::RenderSettings::disableVulkanProbeForTesting();
    QGuiApplication app(argc, argv);
    TestListViewReuse tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "test_listview_reuse.moc"
