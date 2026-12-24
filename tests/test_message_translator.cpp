#include "network/message_translator.h"

#include "test_support_loopback.h"

#include <QSignalSpy>
#include <QTest>
#include <QUrlQuery>

#include <atomic>

using Zalos::Core::Network::MessageTranslator;

namespace {

QByteArray httpStatus(const QByteArray& status, const QByteArray& headers = {}) {
    return "HTTP/1.1 " + status + "\r\n" + headers + "Content-Length: 0\r\nConnection: close\r\n\r\n";
}

const QByteArray kPrimaryReply = R"({"sentences":[{"trans":"Xin chào. "},{"trans":"Hẹn gặp lại."},{"translit":"x"}],"src":"en"})";
const QByteArray kFallbackReply = R"([["Xin chào","en"]])";

}

class TestMessageTranslator : public QObject {
    Q_OBJECT

    static void attach(MessageTranslator& translator, const TestSupport::LoopbackApi& api) {
        translator.setEndpointsForTesting(QUrl(api.baseUrl() + QStringLiteral("/primary?dj=1")),
                                          QUrl(api.baseUrl() + QStringLiteral("/fallback?client=x")));
        translator.restore(QStringLiteral("on"), QStringLiteral("vi"));
    }

private slots:
    void parsesReplies() {
        const auto primary = MessageTranslator::parsePrimary(kPrimaryReply);
        QVERIFY(primary.has_value());
        QCOMPARE(primary->text, QStringLiteral("Xin chào. Hẹn gặp lại."));
        QCOMPARE(primary->source, QStringLiteral("en"));
        QVERIFY(!MessageTranslator::parsePrimary("<html></html>").has_value());
        QVERIFY(!MessageTranslator::parsePrimary(R"({"sentences":[]})").has_value());
        const auto pair = MessageTranslator::parseFallback(kFallbackReply);
        QVERIFY(pair.has_value());
        QCOMPARE(pair->text, QStringLiteral("Xin chào"));
        QCOMPARE(pair->source, QStringLiteral("en"));
        const auto flat = MessageTranslator::parseFallback(R"(["Xin chào"])");
        QVERIFY(flat.has_value());
        QVERIFY(flat->source.isEmpty());
        QVERIFY(!MessageTranslator::parseFallback("[]").has_value());
        QVERIFY(!MessageTranslator::parseFallback("{}").has_value());
    }

    void sendsNothingWithoutConsent() {
        TestSupport::LoopbackApi api([](const auto&) { return kPrimaryReply; });
        QStringList saved;
        MessageTranslator translator([&saved](const QString& key, const QString& value) { saved << key + u'=' + value; });
        attach(translator, api);
        translator.restore(QString(), QString());
        QCOMPARE(translator.mode(), QStringLiteral("ask"));
        translator.translate(QStringLiteral("m1"), QStringLiteral("Hello"));
        translator.setEnabled(false);
        translator.acceptConsent();
        QCOMPARE(translator.mode(), QStringLiteral("off"));
        translator.translate(QStringLiteral("m1"), QStringLiteral("Hello"));
        QTest::qWait(50);
        QCOMPARE(api.total(), 0);
        QVERIFY(translator.stateOf(QStringLiteral("m1")).isEmpty());
        translator.setEnabled(true);
        QCOMPARE(translator.mode(), QStringLiteral("ask"));
        translator.acceptConsent();
        QCOMPARE(translator.mode(), QStringLiteral("on"));
        QCOMPARE(saved, QStringList({QStringLiteral("settings/messageTranslation=off"),
                                     QStringLiteral("settings/messageTranslation=ask"),
                                     QStringLiteral("settings/messageTranslation=on")}));
    }

    void postsTextInBodyOnly() {
        TestSupport::LoopbackApi api([](const auto&) { return kPrimaryReply; });
        MessageTranslator translator({});
        attach(translator, api);
        const QString text = QStringLiteral("a & b = c + 😀\nnext");
        translator.translate(QStringLiteral("m1"), text);
        QCOMPARE(translator.stateOf(QStringLiteral("m1")), QStringLiteral("loading"));
        translator.translate(QStringLiteral("m1"), text);
        QTRY_COMPARE(translator.stateOf(QStringLiteral("m1")), QStringLiteral("done"));
        QCOMPARE(api.total(), 1);
        QCOMPARE(api.lastRequest().target, QStringLiteral("/primary?dj=1&sl=auto&tl=vi"));
        QCOMPARE(QUrl::fromPercentEncoding(api.lastRequest().body), QStringLiteral("q=") + text);
        QCOMPARE(translator.textOf(QStringLiteral("m1")), QStringLiteral("Xin chào. Hẹn gặp lại."));
        QCOMPARE(translator.sourceOf(QStringLiteral("m1")), QStringLiteral("en"));
        translator.hide(QStringLiteral("m1"));
        QVERIFY(translator.stateOf(QStringLiteral("m1")).isEmpty());
    }

    void failures_data() {
        QTest::addColumn<QByteArray>("primary");
        QTest::addColumn<QByteArray>("fallback");
        QTest::addColumn<QString>("state");
        QTest::addColumn<int>("requests");
        QTest::newRow("broken primary") << QByteArray("<html>") << kFallbackReply << "done" << 2;
        QTest::newRow("rejected primary") << httpStatus("403 Forbidden") << kFallbackReply << "done" << 2;
        QTest::newRow("both broken") << httpStatus("500 Error") << QByteArray("{}") << "failed" << 2;
        QTest::newRow("limited") << httpStatus("429 Too Many Requests") << kFallbackReply << "done" << 2;
        QTest::newRow("captcha redirect") << httpStatus("302 Found", "Location: /sorry\r\n") << kFallbackReply << "done" << 2;
        QTest::newRow("fallback limited") << QByteArray("{}") << httpStatus("429 Too Many Requests") << "limited" << 2;
        QTest::newRow("same language") << QByteArray(R"({"sentences":[{"trans":"Hello"}],"src":"vi"})") << QByteArray() << "same" << 1;
        QTest::newRow("nothing to do") << QByteArray(R"({"sentences":[{"trans":"Hello"}],"src":"en"})") << QByteArray() << "nothing" << 1;
    }

    void failures() {
        QFETCH(QByteArray, primary);
        QFETCH(QByteArray, fallback);
        QFETCH(QString, state);
        QFETCH(int, requests);
        TestSupport::LoopbackApi api([&](const auto& request) {
            return request.target.startsWith(QLatin1String("/primary")) ? primary : fallback;
        });
        MessageTranslator translator({});
        attach(translator, api);
        translator.translate(QStringLiteral("m1"), QStringLiteral("Hello"));
        QTRY_COMPARE(translator.stateOf(QStringLiteral("m1")), state);
        QTest::qWait(30);
        QCOMPARE(api.total(), requests);
    }

    void remembersFallbackUntilItFails() {
        std::atomic<bool> fallbackBroken{false};
        TestSupport::LoopbackApi api([&](const auto& request) -> QByteArray {
            if (request.target.startsWith(QLatin1String("/primary"))) return httpStatus("429 Too Many Requests");
            return fallbackBroken ? httpStatus("500 Error") : kFallbackReply;
        });
        MessageTranslator translator({});
        attach(translator, api);
        translator.translate(QStringLiteral("m1"), QStringLiteral("Hello"));
        QTRY_COMPARE(translator.stateOf(QStringLiteral("m1")), QStringLiteral("done"));
        QCOMPARE(api.total(), 2);
        translator.translate(QStringLiteral("m2"), QStringLiteral("Hello"));
        QTRY_COMPARE(translator.stateOf(QStringLiteral("m2")), QStringLiteral("done"));
        QCOMPARE(api.total(), 3);
        QVERIFY(api.lastRequest().target.startsWith(QLatin1String("/fallback")));
        fallbackBroken = true;
        translator.translate(QStringLiteral("m3"), QStringLiteral("Hello"));
        QTRY_COMPARE(translator.stateOf(QStringLiteral("m3")), QStringLiteral("failed"));
        QCOMPARE(api.total(), 4);
        translator.translate(QStringLiteral("m4"), QStringLiteral("Hello"));
        QTRY_COMPARE(translator.stateOf(QStringLiteral("m4")), QStringLiteral("failed"));
        QTest::qWait(30);
        QCOMPARE(api.total(), 6);
    }

    void retriesAfterConnectionFailure() {
        MessageTranslator translator({});
        QUrl closed;
        {
            const TestSupport::LoopbackApi gone;
            closed = QUrl(gone.baseUrl());
        }
        translator.setEndpointsForTesting(closed, closed);
        translator.restore(QStringLiteral("on"), QStringLiteral("vi"));
        translator.translate(QStringLiteral("m1"), QStringLiteral("Hello"));
        QTRY_COMPARE(translator.stateOf(QStringLiteral("m1")), QStringLiteral("offline"));
        TestSupport::LoopbackApi api([](const auto&) { return kPrimaryReply; });
        attach(translator, api);
        translator.translate(QStringLiteral("m1"), QStringLiteral("Hello"));
        QTRY_COMPARE(translator.stateOf(QStringLiteral("m1")), QStringLiteral("done"));
    }

    void dropsLateReplies() {
        TestSupport::LoopbackApi api([](const auto&) { return QByteArray(); });
        MessageTranslator translator({});
        attach(translator, api);
        translator.translate(QStringLiteral("m1"), QStringLiteral("Hello"));
        QTRY_COMPARE(api.held(), 1);
        translator.hide(QStringLiteral("m1"));
        api.answerHeld(kPrimaryReply);
        QTest::qWait(50);
        QVERIFY(translator.stateOf(QStringLiteral("m1")).isEmpty());
        translator.translate(QStringLiteral("m2"), QStringLiteral("Hello"));
        QTRY_COMPARE(api.held(), 1);
        translator.setTargetLanguage(QStringLiteral("en"));
        QTest::qWait(30);
        QVERIFY(translator.stateOf(QStringLiteral("m2")).isEmpty());
        QCOMPARE(api.total(), 2);
    }

    void sendsEveryTargetLanguage() {
        QCOMPARE(MessageTranslator::targetLanguages().size(), 12);
        for (const QString& code : MessageTranslator::targetLanguages()) {
            MessageTranslator translator({});
            translator.restore(QStringLiteral("on"), code);
            QCOMPARE(translator.targetLanguage(), code);
            QVERIFY(!translator.languageName(code, false).isEmpty());
            const QUrlQuery query{QUrl(translator.webUrl(QStringLiteral("a")))};
            QCOMPARE(query.queryItemValue(QStringLiteral("tl")), code);
        }
        MessageTranslator translator({});
        translator.setTargetLanguage(QStringLiteral("xx"));
        QCOMPARE(translator.targetLanguage(), QStringLiteral("vi"));
    }

    void dropsEnglishLabelForTextWithoutLatinLetters() {
        const TestSupport::LoopbackApi api([](const auto&) {
            return QByteArray(R"({"sentences":[{"trans":"Hẹn gặp ngày mai"}],"src":"en"})");
        });
        MessageTranslator translator({});
        attach(translator, api);
        translator.translate(QStringLiteral("m1"), QStringLiteral("明天見"));
        QTRY_COMPARE(translator.stateOf(QStringLiteral("m1")), QStringLiteral("done"));
        QVERIFY(translator.sourceOf(QStringLiteral("m1")).isEmpty());
        translator.translate(QStringLiteral("m2"), QStringLiteral("See you tomorrow"));
        QTRY_COMPARE(translator.stateOf(QStringLiteral("m2")), QStringLiteral("done"));
        QCOMPARE(translator.sourceOf(QStringLiteral("m2")), QStringLiteral("en"));
    }

    void findsLeftoverEnglish_data() {
        QTest::addColumn<QString>("source");
        QTest::addColumn<QString>("translated");
        QTest::addColumn<QString>("target");
        QTest::addColumn<bool>("found");
        const QString source = QStringLiteral("Cuộc họp dời sang thứ sáu. Nhớ mang theo tài liệu.");
        const QString english = QStringLiteral("The meeting is moved to Friday.");
        QTest::newRow("japanese") << source << english + QStringLiteral(" 資料を忘れずに。") << "ja" << true;
        QTest::newRow("short question") << source << QStringLiteral("Are we still meeting today? 資料") << "ja" << true;
        QTest::newRow("french") << source << english + QStringLiteral(" N'oubliez pas les documents.") << "fr" << true;
        QTest::newRow("target english") << source << english << "en" << false;
        QTest::newRow("quoted in source") << QStringLiteral("Phim \"The Road to the Old House\" hay")
                                          << QStringLiteral("映画「The Road to the Old House」は面白い") << "ja" << false;
        QTest::newRow("clean japanese") << source << QStringLiteral("会議は金曜日です。GitHub と Linux") << "ja" << false;
        QTest::newRow("clean french") << source << QStringLiteral("On a mis la table dans le salon") << "fr" << false;
        QTest::newRow("clean german") << source << QStringLiteral("Er war in der Stadt am Abend an der Bar") << "de" << false;
        QTest::newRow("clean vietnamese") << source << QStringLiteral("Lan mua hai cây kem to cho em") << "vi" << false;
        QTest::newRow("names") << source << QStringLiteral("Nguyen Van An Tran Thi Binh さん") << "ja" << false;
    }

    void findsLeftoverEnglish() {
        QFETCH(QString, source);
        QFETCH(QString, translated);
        QFETCH(QString, target);
        QFETCH(bool, found);
        QCOMPARE(MessageTranslator::leftoverEnglish(source, translated, target) > 0, found);
    }

    void asksAgainWhenEnglishIsLeft_data() {
        QTest::addColumn<QByteArray>("fallback");
        QTest::addColumn<QString>("text");
        const QString draft = QStringLiteral("The meeting is moved to Friday. 資料を忘れずに。");
        QTest::newRow("complete") << QByteArray(R"([["会議は金曜日です。","vi"]])") << QStringLiteral("会議は金曜日です。");
        QTest::newRow("still english") << QByteArray(R"([["The meeting is moved to Friday. Bring the documents with you.","vi"]])")
                                       << draft;
        QTest::newRow("limited") << httpStatus("429 Too Many Requests") << draft;
        QTest::newRow("broken") << QByteArray("{}") << draft;
    }

    void asksAgainWhenEnglishIsLeft() {
        QFETCH(QByteArray, fallback);
        QFETCH(QString, text);
        TestSupport::LoopbackApi api([&](const auto& request) {
            return request.target.startsWith(QLatin1String("/primary"))
                       ? QByteArray(R"({"sentences":[{"trans":"The meeting is moved to Friday. "},{"trans":"資料を忘れずに。"}],"src":"vi"})")
                       : fallback;
        });
        MessageTranslator translator({});
        attach(translator, api);
        translator.restore(QStringLiteral("on"), QStringLiteral("ja"));
        translator.translate(QStringLiteral("m1"), QStringLiteral("Cuộc họp dời sang thứ sáu. Nhớ mang theo tài liệu."));
        QTRY_COMPARE(translator.stateOf(QStringLiteral("m1")), QStringLiteral("done"));
        QCOMPARE(translator.textOf(QStringLiteral("m1")), text);
        QCOMPARE(translator.sourceOf(QStringLiteral("m1")), QStringLiteral("vi"));
        QTest::qWait(30);
        QCOMPARE(api.total(), 2);
    }

    void refusesOverlongText() {
        TestSupport::LoopbackApi api([](const auto&) { return kPrimaryReply; });
        MessageTranslator translator({});
        attach(translator, api);
        translator.translate(QStringLiteral("m1"), QString(MessageTranslator::kMaxChars + 1, u'a'));
        QCOMPARE(translator.stateOf(QStringLiteral("m1")), QStringLiteral("toolong"));
        QTest::qWait(30);
        QCOMPARE(api.total(), 0);
    }

    void namesAndWebLink() {
        const MessageTranslator translator({});
        QCOMPARE(translator.languageName(QStringLiteral("zh-CN"), false), QStringLiteral("tiếng Trung (giản thể)"));
        QCOMPARE(translator.languageName(QStringLiteral("zh"), false), QStringLiteral("tiếng Trung"));
        QCOMPARE(translator.languageName(QStringLiteral("en-GB"), true), QStringLiteral("English"));
        QCOMPARE(translator.languageName(QStringLiteral("en"), true), QStringLiteral("English"));
        QVERIFY(translator.languageName(QStringLiteral("xx"), true).isEmpty());
        const QUrlQuery query{QUrl(translator.webUrl(QStringLiteral("a & b # c")))};
        QCOMPARE(query.queryItemValue(QStringLiteral("text"), QUrl::FullyDecoded), QStringLiteral("a & b # c"));
        QCOMPARE(query.queryItemValue(QStringLiteral("tl")), QStringLiteral("vi"));
    }
};

QTEST_GUILESS_MAIN(TestMessageTranslator)
#include "test_message_translator.moc"
