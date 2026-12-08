#include "views/chat_pin_views.h"

#include <QStringList>

namespace Zalos::Core::Views {

PinImageView::PinImageView(QObject* parent) : QObject(parent) {}

void PinImageView::apply(const QString& value) {
    m_url = value;
    emit changed();
}

PinDetailView::PinDetailView(QObject* parent) : QObject(parent) {}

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
    const QStringList urls = map.value(QStringLiteral("images")).toStringList();
    m_images.resize(this, urls.size());
    for (qsizetype i = 0; i < urls.size(); ++i) m_images[i]->apply(urls.at(i));
    emit changed();
}

QQmlListProperty<PinImageView> PinDetailView::images() {
    return m_images.qmlProperty(this);
}

}
