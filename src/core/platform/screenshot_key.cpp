#include "platform/screenshot_key.h"

#include "base/app_settings.h"

#include <QRegularExpression>
#include <QStringList>

#include <utility>

namespace Zalos::Core::Platform {

namespace {

const QString kScreenshotKeySetting = QStringLiteral("settings/screenshotKeyEverywhere");
constexpr int kScreenshotKeyRetryMs = 3000;
constexpr qint64 kScreenshotKeyRetryGapMs = 60000;

}

ScreenshotKey::ScreenshotKey(Translate translate, QObject* parent) : QObject(parent), m_translate(std::move(translate)) {
    m_retry.setSingleShot(true);
    m_retry.setInterval(kScreenshotKeyRetryMs);
    connect(&m_retry, &QTimer::timeout, this, [this]() {
        if (m_state == State::Lost) ask(State::Restoring);
    });
}

QString ScreenshotKey::portalTrigger(const QString& keys) {
    static const QRegularExpression character(QStringLiteral("^[A-Za-z0-9]$"));
    static const QRegularExpression named(QStringLiteral("^(F[0-9]{1,2}|Print)$"));
    QStringList parts = keys.split(QLatin1Char('+'));
    QString key = parts.takeLast();
    if (character.match(key).hasMatch()) {
        if (parts.isEmpty()) return {};
        key = key.toLower();
    } else if (!named.match(key).hasMatch()) {
        return {};
    }
    QStringList trigger;
    for (const QString& part : std::as_const(parts)) {
        const QString modifier = part.toUpper();
        if (modifier == QLatin1String("META")) trigger << QStringLiteral("LOGO");
        else if (modifier == QLatin1String("CTRL") || modifier == QLatin1String("ALT") || modifier == QLatin1String("SHIFT")) trigger << modifier;
        else return {};
    }
    trigger << key;
    return trigger.join(QLatin1Char('+'));
}

QString ScreenshotKey::hint() const {
    switch (m_state) {
    case State::Off:
    case State::Restoring: return {};
    case State::Asking: return m_translate("Chờ bạn chọn phím trong cửa sổ của hệ thống", "Waiting for you to choose the keys in the system window");
    case State::Lost: return m_translate("Tạm thời chưa dùng được", "Not available right now");
    case State::Active: break;
    }
    return m_trigger.isEmpty() ? m_translate("Chọn phím trong cài đặt phím tắt của hệ thống", "Choose the keys in the system's shortcut settings")
                               : m_trigger;
}

bool ScreenshotKey::ensurePortal() {
    if (!m_portal) {
        if (ShortcutPortal* portal = ShortcutPortal::create(this)) usePortal(portal);
    }
    return m_portal != nullptr;
}

void ScreenshotKey::usePortal(ShortcutPortal* portal) {
    if (m_portal) m_portal->deleteLater();
    m_portal = portal;
    portal->setParent(this);
    connect(portal, &ShortcutPortal::probed, this, [this](bool available) {
        if (m_available == available) return;
        m_available = available;
        emit changed();
    });
    connect(portal, &ShortcutPortal::finished, this, &ScreenshotKey::onFinished);
    connect(portal, &ShortcutPortal::triggerChanged, this, [this](const QString& trigger) {
        if (m_state != State::Active || m_trigger == trigger) return;
        m_trigger = trigger;
        emit changed();
    });
    connect(portal, &ShortcutPortal::activated, this, [this](const QString& token) {
        if (m_state == State::Active) emit pressed(token);
    });
    connect(portal, &ShortcutPortal::lost, this, [this]() {
        if (m_state == State::Asking) refuse();
        else if (m_state != State::Off) drop();
    });
    connect(portal, &ShortcutPortal::returned, this, [this]() {
        if (m_state != State::Lost) return;
        m_lastRetry.start();
        ask(State::Restoring);
    });
}

void ScreenshotKey::probe() {
    if (ensurePortal()) m_portal->probe();
}

void ScreenshotKey::restore() {
    if (m_state == State::Off && AppSettings::readBool(kScreenshotKeySetting) && ensurePortal()) ask(State::Restoring);
}

void ScreenshotKey::setEnabled(bool on) {
    if (on == enabled()) return;
    if (!on) {
        turnOff();
    } else if (ensurePortal()) {
        ask(State::Asking);
    } else {
        refuse();
    }
}

void ScreenshotKey::ask(State state) {
    m_retry.stop();
    m_trigger.clear();
    m_state = state;
    emit changed();
    m_portal->bind({QStringLiteral("take-screenshot"), m_translate("Chụp màn hình", "Take a screenshot"), portalTrigger(m_preferredKeys)});
}

void ScreenshotKey::turnOff() {
    m_retry.stop();
    m_state = State::Off;
    m_trigger.clear();
    AppSettings::removeKey(kScreenshotKeySetting);
    if (m_portal) m_portal->release();
    emit changed();
}

void ScreenshotKey::refuse() {
    turnOff();
    emit notice(m_translate("Hệ thống chưa cho Zalos dùng phím chụp màn hình ở mọi ứng dụng.",
                            "The system didn't let Zalos use its screenshot shortcut in every app."));
}

void ScreenshotKey::drop() {
    m_state = State::Lost;
    m_trigger.clear();
    if (!m_lastRetry.isValid() || m_lastRetry.hasExpired(kScreenshotKeyRetryGapMs)) {
        m_lastRetry.start();
        m_retry.start();
    }
    emit changed();
}

void ScreenshotKey::onFinished(ShortcutPortal::Outcome outcome, const QString& trigger) {
    const bool asked = m_state == State::Asking;
    if (!asked && m_state != State::Restoring) return;
    switch (outcome) {
    case ShortcutPortal::Outcome::Cancelled: turnOff(); return;
    case ShortcutPortal::Outcome::Denied: refuse(); return;
    case ShortcutPortal::Outcome::Unreachable:
        if (asked) refuse();
        else drop();
        return;
    case ShortcutPortal::Outcome::Bound: break;
    }
    m_state = State::Active;
    m_trigger = trigger;
    AppSettings::writeBool(kScreenshotKeySetting, true);
    emit changed();
    if (asked && trigger.isEmpty()) m_portal->configure();
}

}
