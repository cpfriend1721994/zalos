#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <optional>

#include "models/message_model.h"

namespace Zalos::Core::Network {

inline constexpr int kMessageParseVersion = 10;

namespace Detail {
void applyRecalled(Models::MessageItem* item, const QString& text, const QString& kind, bool dropExtra);
}

QString recalledText(bool deleted, bool english);

class MessageContext {
public:
    MessageContext(const QString& myUid, bool english) : m_myUid(myUid), m_english(english) {}
    virtual ~MessageContext() = default;

    const QString& myUid() const { return m_myUid; }
    bool english() const { return m_english; }

    virtual QString displayName(const QString&) const { return {}; }
    virtual QString alias(const QString&) const { return {}; }
    virtual std::optional<QString> knownName(const QString&) const { return std::nullopt; }
    virtual QString avatar(const QString&) const { return {}; }
    virtual QString senderName(const Models::MessageItem& item) const { return item.isMine ? QString() : item.senderName; }
    virtual Models::MessageItem storedMessage(const QString&, const QString&) const { return {}; }
    virtual QVariantMap stickerInfo(const QString&) const { return {}; }
    virtual QVariantMap pollView(qint64) const { return {}; }
    virtual QVariantList banks() const { return {}; }

private:
    QString m_myUid;
    bool m_english;
};

class MessageParser {
public:
    MessageParser(const MessageContext& context, const QJsonObject& msg, bool isGroup)
        : c(context), msg(msg), isGroup(isGroup), english(context.english()) {}

    Models::MessageItem run(QString* threadIdOut, QString* preview);

    static QString linkHrefOf(const QJsonObject& obj, const QJsonObject& params);

private:
    using Handler = bool (MessageParser::*)();

    struct WebContent {
        QString title;
        QString href;
        QString localized;
        QString templateId;
        QJsonObject custom;
        int webType{0};
        QString mainTitle;
        QString mainDesc;
        QString mainImg;
        QString mainButtonLabel;
        QString mainButtonUrl;
    };

    QString quotePreviewText(const QJsonObject& quote) const;
    QString fillHighlights(const QString& text, const QJsonArray& highlights) const;
    void callLogItem(bool missed);
    void parseHeader();
    void parseQuote();
    void parseUrgency();
    void parseSender();
    void decodeContent();
    void dispatch();
    void finalize(QString* preview);

    bool applyStyles(const QJsonObject& props);
    void applyPropertyExtStyle();
    bool handleText();
    bool handleRtf();
    bool handleActionList();
    bool handlePhoto();
    bool handleSharedFile();
    bool handleSticker();
    bool handleVoice();
    bool handleVideo();
    bool handleLocation();
    bool handleEcard();
    bool handleListAction();
    bool handleWebContent();
    void webBankCard(const WebContent& w);
    void webBirthday(const WebContent& w);
    void webLinkTemplate(const WebContent& w);
    void webMainContentCard(const WebContent& w);
    QJsonObject mainContentOf() const;
    void webLocalizedNotice(const WebContent& w);
    void webFallback(const WebContent& w);
    bool handleTodo();
    bool handleRecommended();
    void recommendedCard();
    void recommendedLink();
    QString linkThumb() const;
    QString linkSummary(const QString& title) const;
    bool handlePoll();
    bool handleContact();
    void handleUnknown();
    bool isRecommendedType() const {
        return type == QLatin1String("chat.recommended") || type == QLatin1String("chat.link");
    }
    QString L(const QString& vi, const QString& en) const { return english ? en : vi; }
    QString unsupportedText() const;

    const MessageContext& c;
    const QJsonObject& msg;
    const bool isGroup;
    const bool english;
    Models::MessageItem item;
    QString threadId;
    QString uidFrom;
    QString type;
    QJsonValue content;
    QJsonObject obj;
    QJsonObject objParams;
    QJsonObject propertyExt;
    QString label;
};

}
