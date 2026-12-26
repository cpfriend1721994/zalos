#include "quick_messages.h"

#include "zalo_session.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QVariantMap>

namespace Zalos::Core::Network {

QuickMessages::QuickMessages(const ServiceHooks& hooks, QObject* parent) : SessionService(hooks, parent) {}

void QuickMessages::reset() {
    dropPendingReplies();
    m_items.clear();
    emit changed();
}

void QuickMessages::load() {
    ZaloSession* s = session();
    if (!s) return;
    s->fetchQuickMessages(whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok) return;
        QVariantList items;
        for (const QJsonValue& v : data.toObject().value(QStringLiteral("items")).toArray()) {
            const QJsonObject q = v.toObject();
            const QString text = q.value(QStringLiteral("message")).toObject().value(QStringLiteral("title")).toString();
            if (text.isEmpty()) continue;
            items.append(QVariantMap{
                {QStringLiteral("id"), q.value(QStringLiteral("id")).toVariant().toLongLong()},
                {QStringLiteral("keyword"), q.value(QStringLiteral("keyword")).toString()},
                {QStringLiteral("text"), text},
                {QStringLiteral("hasMedia"), !q.value(QStringLiteral("media")).toObject().value(QStringLiteral("items")).toArray().isEmpty()},
            });
        }
        m_items = std::move(items);
        emit changed();
    }));
}

void QuickMessages::create(const QString& keyword, const QString& text) {
    ZaloSession* s = session();
    const QString k = keyword.trimmed();
    const QString body = text.trimmed();
    if (!s || k.isEmpty() || body.isEmpty()) return;
    s->createQuickMessage(k, body, whileCurrent([this](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) {
            failNotice("Không thể tạo tin nhắn nhanh: ", "Couldn't create quick message: ", error, code);
            return;
        }
        load();
    }));
}

void QuickMessages::update(qint64 id, const QString& keyword, const QString& text) {
    ZaloSession* s = session();
    const QString k = keyword.trimmed();
    const QString body = text.trimmed();
    if (!s || id <= 0 || k.isEmpty() || body.isEmpty()) return;
    s->updateQuickMessage(id, k, body, whileCurrent([this](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) {
            failNotice("Không thể cập nhật tin nhắn nhanh: ", "Couldn't update quick message: ", error, code);
            return;
        }
        load();
    }));
}

void QuickMessages::remove(qint64 id) {
    ZaloSession* s = session();
    if (!s || id <= 0) return;
    s->deleteQuickMessage(id, whileCurrent([this](bool ok, const QJsonValue&, const QString& error, int code) {
        if (!ok) {
            failNotice("Không thể xóa tin nhắn nhanh: ", "Couldn't delete quick message: ", error, code);
            return;
        }
        load();
    }));
}

}
