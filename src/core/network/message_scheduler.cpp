#include "message_scheduler.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include "../platform/app_settings.h"
#include <QTimer>
#include <QVariantMap>

#include <memory>

namespace Zalos::Core::Network {

namespace {

constexpr int kCheckIntervalMs = 15000;
constexpr qint64 kMinLeadMs = 30000;

QString settingsKey(const QString& uid) { return QStringLiteral("scheduler/") + uid; }

}

MessageScheduler::MessageScheduler(QObject* parent) : QObject(parent) {
    m_timer = new QTimer(this);
    m_timer->setInterval(kCheckIntervalMs);
    connect(m_timer, &QTimer::timeout, this, [this]() { runDue(QDateTime::currentMSecsSinceEpoch()); });
}

void MessageScheduler::updateTimer() {
    bool hasPending = false;
    for (const auto& e : m_entries) {
        if (e.state == QLatin1String("pending")) {
            hasPending = true;
            break;
        }
    }
    if (hasPending) {
        if (!m_timer->isActive()) m_timer->start();
    } else if (m_timer->isActive()) {
        m_timer->stop();
    }
}

void MessageScheduler::setAccount(const QString& uid) {
    ++m_gen;
    m_uid = uid;
    m_entries.clear();
    bool recovered = false;
    if (!m_uid.isEmpty()) {
        const QJsonArray arr = QJsonDocument::fromJson(Zalos::Core::Platform::AppSettings::readString(settingsKey(m_uid)).toUtf8()).array();
        for (const QJsonValue& v : arr) {
            const QJsonObject o = v.toObject();
            Entry e;
            e.id = o.value("id").toString();
            e.convId = o.value("convId").toString();
            e.isGroup = o.value("isGroup").toBool();
            e.text = o.value("text").toString();
            e.mentions = o.value("mentions").toArray();
            e.sendAt = o.value("sendAt").toVariant().toLongLong();
            e.state = o.value("state").toString("pending");
            if (e.state == QLatin1String("sending")) {
                e.state = QStringLiteral("failed");
                recovered = true;
            }
            if (!e.id.isEmpty() && !e.convId.isEmpty() && !e.text.isEmpty()) m_entries.append(e);
        }
        if (recovered) save();
    }
    updateTimer();
    emit changed();
}

void MessageScheduler::clear() {
    ++m_gen;
    m_uid.clear();
    m_entries.clear();
    updateTimer();
    emit changed();
}

bool MessageScheduler::schedule(const QString& convId, bool isGroup, const QString& text, qint64 sendAtMs,
                                QString* error, const QJsonArray& mentions) {
    const QString clean = text.trimmed();
    if (clean.isEmpty() || convId.isEmpty()) {
        if (error) error->clear();
        return false;
    }
    if (sendAtMs <= QDateTime::currentMSecsSinceEpoch() + kMinLeadMs) {
        if (error) *error = QStringLiteral("past");
        return false;
    }
    Entry e;
    e.id = QStringLiteral("sched-%1-%2").arg(QDateTime::currentMSecsSinceEpoch()).arg(++m_seq);
    e.convId = convId;
    e.isGroup = isGroup;
    e.text = clean;
    if (isGroup) e.mentions = mentions;
    e.sendAt = sendAtMs;
    e.state = QStringLiteral("pending");
    m_entries.append(e);
    save();
    updateTimer();
    emit changed();
    return true;
}

void MessageScheduler::cancel(const QString& id) {
    for (qsizetype i = 0; i < m_entries.size(); ++i) {
        const Entry& e = m_entries.at(i);
        if (e.id == id && (e.state == "pending" || e.state == "failed")) {
            m_entries.removeAt(i);
            save();
            updateTimer();
            emit changed();
            return;
        }
    }
}

QVariantList MessageScheduler::entriesFor(const QString& convId) const {
    QVariantList out;
    for (const auto& e : m_entries) {
        if (e.convId != convId || e.state == "sent" || e.state == "cancelled") continue;
        out.append(QVariantMap{{"id", e.id}, {"text", e.text}, {"sendAt", e.sendAt}, {"state", e.state}});
    }
    return out;
}

void MessageScheduler::runDue(qint64 nowMs) {
    if (!m_sender || (m_ready && !m_ready())) return;
    struct DueItem {
        QString id;
        QString convId;
        bool isGroup{false};
        QString text;
        QJsonArray mentions;
    };
    QVector<DueItem> due;
    for (auto& e : m_entries) {
        if (e.state != "pending" || e.sendAt > nowMs) continue;
        e.state = QStringLiteral("sending");
        due.append({e.id, e.convId, e.isGroup, e.text, e.mentions});
    }
    if (due.isEmpty()) {
        updateTimer();
        return;
    }
    save();
    QPointer<MessageScheduler> self(this);
    const quint64 gen = m_gen;
    auto remaining = std::make_shared<qsizetype>(due.size());
    for (const auto& item : due) {
        if (!self) return;
        const QString id = item.id;
        m_sender(item.convId, item.isGroup, item.text, item.mentions, [self, id, gen, remaining](bool ok, const QString& error) {
            if (!self || self->m_gen != gen) return;
            for (qsizetype i = 0; i < self->m_entries.size(); ++i) {
                if (self->m_entries.at(i).id != id) continue;
                if (ok) {
                    self->m_entries.removeAt(i);
                } else {
                    self->m_entries[i].state = QStringLiteral("failed");
                    emit self->sendFailed(error);
                }
                break;
            }
            if (!self || self->m_gen != gen) return;
            if (--*remaining == 0) self->save();
            self->updateTimer();
            emit self->changed();
        });
    }
    if (!self) return;
    updateTimer();
    emit changed();
}

void MessageScheduler::save() const {
    if (m_uid.isEmpty()) return;
    QJsonArray arr;
    for (const auto& e : m_entries) {
        if (e.state == "sent" || e.state == "cancelled") continue;
        QJsonObject row{{"id", e.id}, {"convId", e.convId}, {"isGroup", e.isGroup}, {"text", e.text},
                        {"sendAt", e.sendAt}, {"state", e.state}};
        if (!e.mentions.isEmpty()) row.insert("mentions", e.mentions);
        arr.append(row);
    }
    Zalos::Core::Platform::AppSettings::writeString(settingsKey(m_uid), QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact)));
}

}
