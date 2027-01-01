#include "views/chat_pin_views.h"

#include "network/reminder_presets.h"
#include "network/zalo_client.h"
#include "platform/language.h"

namespace Zalos::Core::Views {

using Network::ZaloClient;
using Platform::L;

namespace {

enum DetailType { NoteDetail = 1, PollDetail = 3 };

}

PinDetailView::PinDetailView(QObject* parent) : QObject(parent) {
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &PinDetailView::changed);
    if (const ZaloClient* client = ZaloClient::s_instance) connect(client, &ZaloClient::brokenMediaChanged, this, &PinDetailView::changed);
}

void PinDetailView::apply(const QVariantMap& map) {
    m_topicId = map.value(QStringLiteral("id")).toString();
    m_pollId = map.value(QStringLiteral("pollId")).toLongLong();
    m_detailType = map.value(QStringLiteral("type")).toInt();
    m_text = map.value(QStringLiteral("text")).toString();
    m_senderName = map.value(QStringLiteral("senderName")).toString();
    m_msgId = map.value(QStringLiteral("msgId")).toString();
    m_cliMsgId = map.value(QStringLiteral("cliMsgId")).toString();
    m_href = map.value(QStringLiteral("href")).toString();
    m_isLocal = map.value(QStringLiteral("local")).toBool();
    m_images = map.value(QStringLiteral("images")).toStringList();
    emit changed();
}

QString PinDetailView::image() const {
    const ZaloClient* client = ZaloClient::s_instance;
    for (const QString& url : m_images) {
        if (!client || !client->isMediaBroken(url)) return url;
    }
    return {};
}

void PinDetailView::retryImages() const {
    for (const QString& url : QStringList(m_images)) {
        if (ZaloClient* client = ZaloClient::s_instance) client->retryMedia(url);
    }
}

QString PinDetailView::title() const {
    if (m_detailType == PollDetail) return L("Bình chọn đã ghim", "Pinned poll");
    return m_detailType == NoteDetail ? L("Ghi chú đã ghim", "Pinned note") : L("Tin nhắn đã ghim", "Pinned message");
}

QString PinDetailView::glyph() const {
    if (m_detailType == PollDetail) return QStringLiteral("poll");
    return m_detailType == NoteDetail ? QStringLiteral("file") : QStringLiteral("chat");
}

ReminderDetailView::ReminderDetailView(QObject* parent) : QObject(parent) {
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &ReminderDetailView::repeatTextsChanged);
    connect(this, &ReminderDetailView::changed, this, &ReminderDetailView::repeatTextsChanged);
}

QString ReminderDetailView::repeatText() const {
    return Network::ReminderPresets::repeatText(m_repeat);
}

QStringList ReminderDetailView::repeatNames() const {
    return Network::ReminderPresets::repeatNames();
}

void ReminderDetailView::apply(const QVariantMap& map) {
    m_reminderId = map.value(QStringLiteral("id")).toString();
    m_title = map.value(QStringLiteral("title")).toString();
    m_emoji = map.value(QStringLiteral("emoji")).toString();
    m_startTime = map.value(QStringLiteral("startTime")).toDouble();
    m_repeat = map.value(QStringLiteral("repeat")).toInt();
    m_isGroup = map.value(QStringLiteral("isGroup")).toBool();
    m_loading = map.value(QStringLiteral("loading")).toBool();
    m_acceptCount = map.value(QStringLiteral("acceptCount")).toInt();
    m_rejectCount = map.value(QStringLiteral("rejectCount")).toInt();
    m_myResponse = map.value(QStringLiteral("myResponse")).toInt();
    m_accepted = map.value(QStringLiteral("acceptNames")).toList();
    m_rejected = map.value(QStringLiteral("rejectNames")).toList();
    emit changed();
}

}
