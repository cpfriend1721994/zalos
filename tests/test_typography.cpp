#include <QCoreApplication>
#include <QFontMetricsF>
#include <QRawFont>
#include <QDir>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGTextNode>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>

#include <array>
#include <memory>

#include "test_system_support.h"

#include "core/network/zalo_api_client.h"
#include "core/network/zalo_client.h"
#include "core/network/zalo_session.h"
#include "core/paint/avatar_item.h"
#include "core/paint/conversation_row_item.h"
#include "core/paint/message_row_item.h"
#include "core/paint/person_row_item.h"
#include "core/paint/scene_paint.h"
#include "core/paint/text_block.h"
#include "core/platform/render_settings.h"
#include "core/platform/system_tray.h"
#include "core/platform/theme_manager.h"
#include "core/platform/type_scale.h"

using namespace Zalos::Core::Platform;
using Zalos::Core::Network::ZaloClient;
namespace ScenePaint = Zalos::Core::Paint::ScenePaint;

Q_DECLARE_METATYPE(Zalos::Core::Platform::TextRole)

namespace {

using FontUse = QPair<int, int>;
using RoleUses = QList<QPair<TextRole, int>>;

struct Expected {
    TextRole role;
    QFont::Weight weight;
};

constexpr std::array kReadingRoles{TextRole::Badge, TextRole::Caption, TextRole::Compact, TextRole::Body,
                                   TextRole::Title, TextRole::Headline, TextRole::Display};
constexpr std::array kScales{75, 100, 125, 150};

bool drawnSmoothly(const QFont& font) {
    return font.hintingPreference() == QFont::PreferDefaultHinting
           && !(font.styleStrategy() & QFont::NoSubpixelAntialias)
           && !(font.styleStrategy() & QFont::NoAntialias);
}

QString describe(const QSet<FontUse>& uses) {
    QStringList out;
    for (const FontUse& use : uses) out << QStringLiteral("%1px/%2").arg(use.first).arg(use.second);
    out.sort();
    return out.join(QLatin1String(", "));
}

}

class TestTypography : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        RenderSettings::disableVulkanProbeForTesting();
        QCoreApplication::setOrganizationName(QStringLiteral("Zalos"));
        QCoreApplication::setApplicationName(QStringLiteral("ZalosApp"));
    }

    void testTextSizesFormOneClearLadder() {
        QCOMPARE(textSize(TextRole::Badge).px, 11);
        QCOMPARE(textSize(TextRole::Caption).px, 12);
        QCOMPARE(textSize(TextRole::Compact).px, 13);
        QCOMPARE(textSize(TextRole::Body).px, 14);
        QCOMPARE(textSize(TextRole::Title).px, 16);
        QCOMPARE(textSize(TextRole::Headline).px, 20);
        QCOMPARE(textSize(TextRole::Display).px, 24);
        QCOMPARE(textSize(TextRole::Badge).least, 9);
        QCOMPARE(textSize(TextRole::Caption).least, 10);
        QCOMPARE(textSize(TextRole::Compact).least, 11);
        QCOMPARE(textSize(TextRole::Body).least, 12);
        QCOMPARE(textSize(TextRole::Title).least, 13);
        QCOMPARE(textSize(TextRole::Headline).least, 16);
        QCOMPARE(textSize(TextRole::Display).least, 19);
        QCOMPARE(scaledTextPx(TextRole::Headline, 1.5), 28);
        QCOMPARE(scaledTextPx(TextRole::Display, 1.5), 33);
        for (const int percent : {75, 85, 90, 100, 110, 125, 150}) {
            int previous = 0;
            for (const TextRole role : kReadingRoles) {
                const int px = scaledTextPx(role, ThemeManager::scaleFactorForPercent(percent));
                QVERIFY2(px >= textSize(role).least, qPrintable(QString::number(px)));
                QVERIFY2(px > previous, qPrintable(QStringLiteral("%1 after %2 at %3%").arg(px).arg(previous).arg(percent)));
                previous = px;
            }
        }
    }

    void testQmlTokensComeFromTheTextRoles() {
        ThemeManager theme;
        const auto restore = qScopeGuard([&theme] { theme.setInterfaceScalePercent(100); });
        QQmlEngine engine;
        prepareEngine(engine);
        const auto holder = create(engine, "QtObject { property var sizes: [Theme.fontBadge, Theme.fontCaption, Theme.fontCompact, Theme.fontBody, Theme.fontTitle,"
                                           " Theme.fontHeadline, Theme.fontDisplay, Theme.fontEmojiPicker, Theme.fontEmojiStrike] }");
        QVERIFY(holder);
        const std::array roles{TextRole::Badge, TextRole::Caption, TextRole::Compact, TextRole::Body, TextRole::Title, TextRole::Headline,
                               TextRole::Display, TextRole::EmojiPicker, TextRole::EmojiStrike};
        for (const int percent : kScales) {
            theme.setInterfaceScalePercent(percent);
            const QVariantList sizes = holder->property("sizes").value<QJSValue>().toVariant().toList();
            QCOMPARE(sizes.size(), qsizetype(roles.size()));
            for (size_t i = 0; i < roles.size(); ++i) {
                QCOMPARE(sizes.at(qsizetype(i)).toInt(), scaledTextPx(roles[i], ThemeManager::scaleFactorForPercent(percent)));
                QCOMPARE(ScenePaint::textPx(roles[i]), scaledTextPx(roles[i], ThemeManager::scaleFactorForPercent(percent)));
            }
        }
    }

    void testEveryWeightHasItsOwnFace() {
        ThemeManager theme;
        const QString sample = QStringLiteral("Tối nay mình họp lúc 8 giờ nhé");
        qreal previous = 0.0;
        for (const QFont::Weight weight : {QFont::Normal, QFont::Medium, QFont::DemiBold, QFont::Bold}) {
            const QFont font = ScenePaint::textFont(TextRole::Headline, weight);
            QCOMPARE(font.family(), theme.systemFontFamily());
            QVERIFY(drawnSmoothly(font));
            QCOMPARE(font.styleName(), QString());
            const qreal width = QFontMetricsF(font).horizontalAdvance(sample);
            QVERIFY2(width > previous, qPrintable(QStringLiteral("weight %1: %2 px after %3 px").arg(weight).arg(width).arg(previous)));
            previous = width;
        }
    }

    void testBundledFontIsHinted() {
        ThemeManager theme;
        const auto checkFace = [&theme](QFont::Weight weight, bool italic) {
            QFont font = ScenePaint::textFont(TextRole::Body, weight);
            font.setItalic(italic);
            const QRawFont raw = QRawFont::fromFont(font);
            QVERIFY(raw.isValid());
            QCOMPARE(raw.familyName(), theme.defaultFontFamily());
            for (const char* table : {"fpgm", "prep", "cvt ", "gasp"}) {
                QVERIFY2(!raw.fontTable(table).isEmpty(),
                         qPrintable(QStringLiteral("missing %1 for weight %2 italic %3").arg(QLatin1String(table)).arg(weight).arg(italic)));
            }
        };
        for (const QFont::Weight weight : {QFont::Normal, QFont::DemiBold, QFont::Bold}) {
            for (const bool italic : {false, true}) checkFace(weight, italic);
        }
        checkFace(QFont::Medium, false);
    }

    void testSnapPositionAlignsToPhysicalPixels() {
        QCOMPARE(ScenePaint::snapPosition(QPointF(12.4, 36.5), 1.0), QPointF(12.0, 37.0));
        const QPointF snapped = ScenePaint::snapPosition(QPointF(12.3, 36.5), 1.25);
        QVERIFY(qFuzzyCompare(snapped.x() * 1.25 + 1.0, qRound(snapped.x() * 1.25) + 1.0));
        QVERIFY(qFuzzyCompare(snapped.y() * 1.25 + 1.0, qRound(snapped.y() * 1.25) + 1.0));
        QCOMPARE(snapped, QPointF(12.0, 36.8));
    }

    void testMultiLineSpacingOnlyGrowsWrappedBlocks() {
        ThemeManager theme;
        const QFont font = ScenePaint::textFont(TextRole::Body);
        Zalos::Core::Paint::TextBlock singlePlain;
        Zalos::Core::Paint::TextBlock singleSpaced;
        singlePlain.setPlain(QStringLiteral("Xin chào"), font);
        singleSpaced.setLineSpacingRatio(1.08);
        singleSpaced.setPlain(QStringLiteral("Xin chào"), font);
        singlePlain.fit(400.0);
        singleSpaced.fit(400.0);
        QCOMPARE(singleSpaced.lineCount(), 1);
        QCOMPARE(singleSpaced.height(), singlePlain.height());

        const QString wrappedHtml = QStringLiteral("Dòng một để xuống dòng tự nhiên <a href=\"https://example.invalid/test\">liên kết</a> kết thúc");
        Zalos::Core::Paint::TextBlock multiPlain;
        Zalos::Core::Paint::TextBlock multiSpaced;
        multiPlain.setRich(wrappedHtml, font, theme.uiLinkColor());
        multiSpaced.setLineSpacingRatio(1.08);
        multiSpaced.setRich(wrappedHtml, font, theme.uiLinkColor());
        multiPlain.fit(140.0);
        multiSpaced.fit(140.0);
        QVERIFY(multiSpaced.lineCount() >= 2);
        QVERIFY(multiSpaced.height() > multiPlain.height());
        QPointF hitPoint;
        for (qreal y = singleSpaced.height() + 2.0; y < multiSpaced.height() && hitPoint.isNull(); y += 4.0) {
            for (qreal x = 4.0; x < 140.0; x += 6.0) {
                if (multiSpaced.anchorAt(QPointF(x, y)) == QLatin1String("https://example.invalid/test")) {
                    hitPoint = QPointF(x, y);
                    break;
                }
            }
        }
        QVERIFY2(!hitPoint.isNull(), "wrapped link anchor not found below line 1");
    }

    void testNativeTextNodeUsesLinearFiltering() {
        const auto previousRenderType = QQuickWindow::textRenderType();
        const auto restoreRenderType = qScopeGuard([previousRenderType] { QQuickWindow::setTextRenderType(previousRenderType); });
        QQuickWindow::setTextRenderType(QQuickWindow::NativeTextRendering);
        class TextNodeProbe : public QQuickItem {
        public:
            QSGTextNode::RenderType renderType{QSGTextNode::QtRendering};
            QSGTexture::Filtering filtering{QSGTexture::None};
            bool checked{false};
            TextNodeProbe() { setFlag(ItemHasContents, true); }
            QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) override {
                delete oldNode;
                QSGTextNode* node = ScenePaint::createTextNode(window(), Qt::black);
                renderType = node->renderType();
                filtering = node->filtering();
                checked = true;
                return node;
            }
        };
        QQuickWindow window;
        window.resize(64, 64);
        TextNodeProbe probe;
        probe.setParentItem(window.contentItem());
        probe.setSize(QSizeF(64, 64));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(!window.grabWindow().isNull());
        QVERIFY(probe.checked);
        QCOMPARE(probe.renderType, QSGTextNode::NativeRendering);
        QCOMPARE(probe.filtering, QSGTexture::Linear);
    }

    void testTextComponentsUseTheirRole_data() {
        QTest::addColumn<TextRole>("role");
        QTest::addColumn<int>("weight");
        const auto add = [](const char* name, TextRole role, QFont::Weight weight = QFont::Normal) {
            QTest::newRow(name) << role << int(weight);
        };
        add("ZText", TextRole::Body);
        add("ZHint", TextRole::Caption);
        add("ZNote", TextRole::Caption);
        add("ZLinkText", TextRole::Caption);
        add("ZTitle", TextRole::Title, QFont::DemiBold);
        add("ZRichText", TextRole::Body);
        add("ZTextField", TextRole::Body);
        add("ZTextArea", TextRole::Body);
        add("ZComboBox", TextRole::Compact, QFont::Medium);
    }

    void testTextComponentsUseTheirRole() {
        QFETCH(TextRole, role);
        QFETCH(int, weight);
        ThemeManager theme;
        const auto restore = qScopeGuard([&theme] { theme.setInterfaceScalePercent(100); });
        QQmlEngine engine;
        prepareEngine(engine);
        const auto item = create(engine, QByteArray(QTest::currentDataTag()) + " {}");
        QVERIFY(item);
        for (const int percent : kScales) {
            theme.setInterfaceScalePercent(percent);
            const QFont font = item->property("font").value<QFont>();
            QCOMPARE(font.pixelSize(), scaledTextPx(role, ThemeManager::scaleFactorForPercent(percent)));
            QCOMPARE(int(font.weight()), weight);
            QCOMPARE(font.family(), theme.systemFontFamily());
            QCOMPARE(font.styleName(), QString());
            QVERIFY(drawnSmoothly(font));
        }
    }

    void testDrawnItemsUseTheirRole_data() {
        QTest::addColumn<QByteArray>("qml");
        QTest::addColumn<RoleUses>("expected");
        const auto add = [](const char* name, const QByteArray& qml, std::initializer_list<Expected> expected) {
            RoleUses list;
            for (const Expected& use : expected) list.append({use.role, int(use.weight)});
            QTest::newRow(name) << qml << list;
        };
        const Expected compact{TextRole::Compact, QFont::Normal};
        const Expected mediumCompact{TextRole::Compact, QFont::Medium};
        const Expected strongCompact{TextRole::Compact, QFont::DemiBold};
        const Expected reading{TextRole::Body, QFont::Normal};
        const Expected mediumReading{TextRole::Body, QFont::Medium};
        const Expected strong{TextRole::Body, QFont::DemiBold};
        const Expected aside{TextRole::Caption, QFont::Normal};
        const Expected mediumAside{TextRole::Caption, QFont::Medium};
        const Expected strongAside{TextRole::Caption, QFont::DemiBold};
        const Expected badge{TextRole::Badge, QFont::DemiBold};
        add("button", "ZButton { text: 'Fixture' }", {mediumCompact});
        add("small button", "ZButton { text: 'Fixture'; variant: 'overlayLight' }", {strongAside});
        add("chip", "ZButton { text: 'Fixture'; variant: 'chip' }", {mediumAside});
        add("active chip", "ZButton { text: 'Fixture'; variant: 'chip'; active: true }", {strongAside});
        add("badge", "ZBadge { count: 7 }", {strongAside});
        add("tab", "LayerTab { title: 'Fixture' }", {mediumCompact});
        add("selected tab", "LayerTab { title: 'Fixture'; selected: true }", {strongCompact});
        add("tab with badge", "LayerTab { title: 'Fixture'; badgeCount: 3 }", {mediumCompact, badge});
        add("tile", "ZTile { text: 'Fixture' }", {reading});
        add("check box", "ZCheckBox { text: 'Fixture' }", {mediumCompact});
        add("menu row", "MenuRowItem { label: 'Fixture' }", {mediumCompact});
        add("bold menu row", "MenuRowItem { label: 'Fixture'; strong: true }", {strongCompact});
        add("menu row with shortcut", "MenuRowItem { label: 'Fixture'; shortcut: 'Ctrl+F' }", {mediumCompact, aside});
        add("settings row", "SettingsRowItem { title: 'Fixture'; subtitle: 'Detail' }", {mediumCompact, aside});
        add("text pair", "ZTextPair { title: 'Fixture'; detail: 'Detail' }", {strong, aside});
        add("unread chat", "ConversationRowItem { objectName: 'unread' }", {strong, compact, aside, strongAside});
        add("read chat", "ConversationRowItem { objectName: 'read' }", {mediumReading, compact, aside});
        add("message footer", "MessageFooterItem { timeText: '10:00' }", {aside});
        add("reply bar", "ChatReplyBar { senderName: 'Fixture'; text: 'Quote' }", {aside, strongAside});
        add("file card", "FileCardItem { fileName: 'fixture.pdf'; fileSize: 2048; innerMax: 400 }", {strong, aside, badge});
        add("call card", "CallCardItem { text: 'Fixture'; time: '10:00' }", {strong, aside, mediumAside});
        add("info section header", "InfoSectionHeader { title: 'Fixture'; count: 3 }", {strongCompact});
        add("compact tile row", "TileRowItem { compact: true; headline: 'Fixture'; detail: '1 KB' }", {compact, aside});
    }

    void testDrawnItemsUseTheirRole() {
        QFETCH(QByteArray, qml);
        QFETCH(RoleUses, expected);
        ThemeManager theme;
        ZaloClient client;
        QQmlEngine engine;
        prepareEngine(engine);
        QSet<FontUse> used;
        QSet<QString> families;
        bool smooth = true;
        const auto restore = qScopeGuard([&theme] {
            ScenePaint::setFontProbeForTesting({});
            theme.setInterfaceScalePercent(100);
        });
        for (const int percent : {100, 125, 150}) {
            theme.setInterfaceScalePercent(percent);
            used.clear();
            QQuickWindow window;
            window.resize(640, 200);
            ScenePaint::setFontProbeForTesting([&](const QFont& font) {
                used.insert({font.pixelSize(), int(font.weight())});
                families.insert(font.family());
                smooth = smooth && drawnSmoothly(font);
            });
            const auto object = create(engine, qml);
            auto* item = qobject_cast<QQuickItem*>(object.get());
            QVERIFY(item);
            item->setParentItem(window.contentItem());
            if (auto* row = qobject_cast<ConversationRowItem*>(item)) {
                ConversationRowData data;
                data.id = QStringLiteral("u-type");
                data.name = QStringLiteral("Fixture");
                data.previewText = QStringLiteral("Fixture preview");
                data.hasLastMessage = true;
                const double now = double(QDateTime::currentMSecsSinceEpoch());
                row->setProperty("initialNow", now);
                row->setNow(now);
                data.lastTs = now - 60000.0;
                data.timestamp = QStringLiteral("10:00");
                data.unreadCount = row->objectName() == QLatin1String("unread") ? 2 : 0;
                row->setRowData(data);
                QVERIFY(!row->timeText().isEmpty());
            }
            if (item->width() <= 0.0) item->setWidth(400);
            if (item->height() <= 0.0) item->setHeight(72);
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            QVERIFY(!window.grabWindow().isNull());
            ScenePaint::setFontProbeForTesting({});
            QSet<FontUse> wanted;
            for (const auto& use : expected) wanted.insert({scaledTextPx(use.first, ThemeManager::scaleFactorForPercent(percent)), use.second});
            QSet<FontUse> missing = wanted;
            missing.subtract(used);
            QVERIFY2(missing.isEmpty(), qPrintable(QStringLiteral("at %1%: not drawn %2; drawn %3").arg(percent).arg(describe(missing), describe(used))));
            QSet<FontUse> extra = used;
            extra.subtract(wanted);
            if (!qml.startsWith("ConversationRowItem"))
                QVERIFY2(extra.isEmpty(), qPrintable(QStringLiteral("at %1%: unexpected %2").arg(percent).arg(describe(extra))));
        }
        QCOMPARE(families, QSet<QString>{theme.systemFontFamily()});
        QVERIFY(smooth);
    }

    void testScreensUseTheirRole() {
        ZaloClient client;
        ThemeManager theme;
        SystemTrayController tray;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-type"), QStringLiteral("Fixture Type"), QString());
        emit client.apiClient()->session()->messagesReceived(
            QJsonArray{QJsonObject{{"msgId", "1"}, {"cliMsgId", "1"}, {"uidFrom", "u-type"}, {"idTo", "u-me"}, {"msgType", "webchat"},
                                   {"content", "Fixture message"}, {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}}, false, true);
        const auto restore = qScopeGuard([&theme] { theme.setInterfaceScalePercent(100); });
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window);
        selectConversationSettled(client, QStringLiteral("u-type"), QStringLiteral("Fixture Type"), QString());
        const auto verify = [&](const char* name, TextRole role, QFont::Weight weight) {
            QQuickItem* item = nullptr;
            QTRY_VERIFY2((item = window->findChild<QQuickItem*>(QString::fromLatin1(name))) != nullptr, name);
            for (const int percent : kScales) {
                theme.setInterfaceScalePercent(percent);
                const QFont font = item->property("font").value<QFont>();
                QVERIFY2(font.pixelSize() == scaledTextPx(role, ThemeManager::scaleFactorForPercent(percent)),
                         qPrintable(QStringLiteral("%1 at %2%: %3 px").arg(QLatin1String(name)).arg(percent).arg(font.pixelSize())));
                QVERIFY2(font.weight() == weight, qPrintable(QStringLiteral("%1: weight %2").arg(QLatin1String(name)).arg(font.weight())));
                QCOMPARE(font.family(), theme.systemFontFamily());
            }
            theme.setInterfaceScalePercent(100);
        };
        verify("chatHeaderName", TextRole::Title, QFont::DemiBold);
        verify("msgInput", TextRole::Body, QFont::Normal);
        client.openSettings(QStringLiteral("appearance"));
        verify("settingsRailTitle", TextRole::Title, QFont::DemiBold);
        verify("settingsPageTitle", TextRole::Body, QFont::DemiBold);
        verify("fontChoiceBox", TextRole::Compact, QFont::Medium);
    }

    void testIdentityColorsQuoteAndSidebarPrefix() {
        ThemeManager theme;
        QSet<size_t> seenSlots;
        for (int i = 0; i < 64; ++i) {
            const QString key = QStringLiteral("id-fixture-%1").arg(i);
            seenSlots.insert(ThemeManager::identityColorSlot(key));
            QVERIFY(ThemeManager::contrastRatio(theme.avatarFillColor(key), QColor(Qt::white)) >= 4.5);
        }
        QCOMPARE(seenSlots.size(), size_t(8));

        Zalos::Core::Paint::AvatarItem avatar;
        avatar.setName(QStringLiteral("Alice"));
        avatar.setColorKey(QStringLiteral("u-peer"));
        const QColor expectedAvatar = theme.avatarFillColor(QStringLiteral("u-peer"));
        QCOMPARE(avatar.fallbackFillColorForTesting(), expectedAvatar);
        avatar.setName(QStringLiteral("Renamed Alice"));
        QCOMPARE(avatar.fallbackFillColorForTesting(), expectedAvatar);

        Zalos::Core::Models::MessageRowData msg;
        msg.id = QStringLiteral("m-quote");
        msg.senderId = QStringLiteral("u-me");
        msg.isMine = true;
        msg.text = QStringLiteral("Reply");
        msg.displayText = msg.text;
        msg.quoteMsgId = QStringLiteral("m-orig");
        msg.quoteSenderId = QStringLiteral("u-peer");
        msg.quoteSender = QStringLiteral("Peer");
        msg.quoteText = QStringLiteral("Original");
        msg.quoteDisplayText = msg.quoteText;
        Zalos::Core::Paint::MessageRowItem msgRow;
        msgRow.setRowData(msg);
        QCOMPARE(msgRow.quoteAccentColor(), theme.senderNameColor(QStringLiteral("u-peer")));
        msg.quoteSenderId.clear();
        msgRow.setRowData(msg);
        QCOMPARE(msgRow.quoteAccentColor(), theme.senderNameColor(QStringLiteral("Peer")));

        const auto makeRowData = [] {
            ConversationRowData d;
            d.id = QStringLiteral("g-1");
            d.name = QStringLiteral("Fixture Group");
            d.previewPrefix = QStringLiteral("Bạn: ");
            d.previewText = QStringLiteral("Bạn: Xin chào");
            d.hasLastMessage = true;
            d.isGroup = true;
            return d;
        };
        QQmlEngine engine;
        prepareEngine(engine);
        const auto restore = qScopeGuard([&theme] { theme.setInterfaceScalePercent(100); });
        for (const int percent : {100, 125, 150}) {
            theme.setInterfaceScalePercent(percent);
            QQuickWindow window;
            window.resize(400, 100);
            ConversationRowItem row;
            row.setParentItem(window.contentItem());
            row.setSize(QSizeF(320, 72));
            row.setRowData(makeRowData());
            QCOMPARE(row.subtitlePrefix(), QStringLiteral("Bạn: "));
            QCOMPARE(row.subtitle(), QStringLiteral("Bạn: Xin chào"));
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            QVERIFY(!window.grabWindow().isNull());
        }

        struct ReadyRow : ConversationRowItem {
            using ConversationRowItem::componentComplete;
        };
        ReadyRow check;
        check.componentComplete();
        ConversationRowData d = makeRowData();
        check.setRowData(d);
        QCOMPARE(check.subtitlePrefix(), QStringLiteral("Bạn: "));
        d.isTyping = true;
        check.setRowData(d);
        QCOMPARE(check.subtitlePrefix(), QString());
        d.isTyping = false;
        d.isHidden = true;
        check.setRowData(d);
        QCOMPARE(check.subtitlePrefix(), QString());
        d.isHidden = false;
        d.hasDraft = true;
        check.setRowData(d);
        QCOMPARE(check.subtitlePrefix(), QString());
        d.hasDraft = false;
        check.setRowData(d);
        QCOMPARE(check.subtitlePrefix(), QStringLiteral("Bạn: "));
        check.setContentHidden(true);
        QCOMPARE(check.subtitlePrefix(), QString());
        check.setContentHidden(false);
        QCOMPARE(check.subtitlePrefix(), QStringLiteral("Bạn: "));
        d.previewPrefix.clear();
        d.previewText = QStringLiteral("18:46 gặp nhau");
        check.setRowData(d);
        QCOMPARE(check.subtitlePrefix(), QString());

        Zalos::Core::Paint::PersonRowItem member;
        member.setSize(QSizeF(280, 44));
        member.setAvatarSize(32);
        member.setPersonName(QStringLiteral("Peer"));
        member.setColorKey(QStringLiteral("u-peer"));
        member.setIdentityTitleColor(true);
        member.setTitleColor(Qt::transparent);
        QCOMPARE(member.resolvedTitleColor(), theme.senderNameColor(QStringLiteral("u-peer")));
        QVERIFY(member.avatar());
        QCOMPARE(member.avatar()->fallbackFillColorForTesting(), theme.avatarFillColor(QStringLiteral("u-peer")));
        member.setTitleColor(theme.secondaryTextColor());
        QCOMPARE(member.resolvedTitleColor(), theme.secondaryTextColor());

        const auto probeRestore = qScopeGuard([] { ScenePaint::setFontProbeForTesting({}); });
        for (const int percent : {100, 125, 150}) {
            theme.setInterfaceScalePercent(percent);
            QSet<FontUse> used;
            QQuickWindow window;
            window.resize(360, 120);
            ScenePaint::setFontProbeForTesting([&](const QFont& font) {
                used.insert({font.pixelSize(), int(font.weight())});
            });
            const auto infoObject = create(engine, "InfoMemberRow { memberId: 'u-peer'; memberName: 'Peer'; memberAvatar: ''; memberRole: 'owner'; memberIsMe: false; myRole: 'member'; width: 280 }");
            auto* infoRow = qobject_cast<Zalos::Core::Paint::PersonRowItem*>(infoObject.get());
            QVERIFY(infoRow);
            infoRow->setParentItem(window.contentItem());
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            QVERIFY(!window.grabWindow().isNull());
            ScenePaint::setFontProbeForTesting({});
            QVERIFY(infoRow->avatar());
            const int avatarInitialPx = qMax(9, int(infoRow->avatar()->scaledSize() * 0.42));
            const QSet<FontUse> expected{
                {scaledTextPx(TextRole::Caption, ThemeManager::scaleFactorForPercent(percent)), int(QFont::DemiBold)},
                {scaledTextPx(TextRole::Caption, ThemeManager::scaleFactorForPercent(percent)), int(QFont::Normal)},
                {avatarInitialPx, int(QFont::DemiBold)}
            };
            QVERIFY2(used.contains({scaledTextPx(TextRole::Caption, ThemeManager::scaleFactorForPercent(percent)), int(QFont::DemiBold)}),
                     qPrintable(QStringLiteral("at %1%: missing Caption DemiBold in %2").arg(percent).arg(describe(used))));
            QVERIFY2(used.contains({scaledTextPx(TextRole::Caption, ThemeManager::scaleFactorForPercent(percent)), int(QFont::Normal)}),
                     qPrintable(QStringLiteral("at %1%: missing Caption Normal in %2").arg(percent).arg(describe(used))));
            QCOMPARE(used, expected);
            QCOMPARE(infoRow->resolvedTitleColor(), theme.senderNameColor(QStringLiteral("u-peer")));
            QCOMPARE(infoRow->detailColor(), theme.secondaryTextColor());
            QVERIFY(infoRow->avatar());
            QCOMPARE(infoRow->avatar()->fallbackFillColorForTesting(), theme.avatarFillColor(QStringLiteral("u-peer")));
        }
        theme.setInterfaceScalePercent(100);
    }

private:
    static std::unique_ptr<QObject> create(QQmlEngine& engine, const QByteArray& qml) {
        QQmlComponent component(&engine);
        component.setData("import QtQuick\nimport Zalos\n" + qml, QUrl());
        std::unique_ptr<QObject> object(component.create());
        if (!object) qWarning("%s", qPrintable(component.errorString()));
        return object;
    }
};

int main(int argc, char** argv) {
    QTemporaryDir isolatedHome(QDir::tempPath() + QStringLiteral("/zalos-test-typography-XXXXXX"));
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
    TestTypography test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_typography.moc"
