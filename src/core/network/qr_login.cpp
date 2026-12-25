#include "qr_login.h"

#include "platform/qr_image_provider.h"
#include "qr_encoder.h"

#include <QTimer>

#include <utility>

namespace Zalos::Core::Network {

namespace {
constexpr int kLifetimeSeconds = 120;
}

QrLogin::QrLogin(Hooks hooks, QObject* parent)
    : SessionService(hooks, parent), m_hooks(std::move(hooks)), m_secondsRemaining(kLifetimeSeconds) {}

void QrLogin::reset() {
    dropPendingReplies();
    m_secondsRemaining = kLifetimeSeconds;
    clearScan();
    m_imageUrl.clear();
    m_codeData.clear();
    generateMatrix();
    emit codeChanged();
    emit timerTick();
    emit stepChanged();
}

void QrLogin::refresh() {
    reset();
    m_hooks.requestCode();
}

void QrLogin::cancelScan() {
    clearScan();
    emit stepChanged();
    refresh();
}

void QrLogin::clearScan() {
    m_step = 0;
    m_scannedUserName.clear();
    m_scannedUserAvatar.clear();
}

void QrLogin::startTimer() {
    if (m_timer) {
        m_timer->start(1000);
        return;
    }
    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, [this]() {
        if (m_hooks.isLoggedIn()) {
            m_timer->stop();
            return;
        }
        if (m_hooks.isLoggingIn() || m_step >= 1 || m_imageUrl.isEmpty()) return;
        if (m_secondsRemaining > 0) {
            m_secondsRemaining--;
            emit timerTick();
        } else {
            refresh();
        }
    });
    m_timer->start(1000);
}

void QrLogin::showCode(const QString& imageUrl, const QString& token) {
    m_imageUrl = imageUrl;
    m_codeData = token;
    m_step = 0;
    m_secondsRemaining = kLifetimeSeconds;
    if (m_timer && !m_timer->isActive()) m_timer->start(1000);
    emit codeChanged();
    emit timerTick();
    emit stepChanged();
    generateMatrix();
}

void QrLogin::showScanned(const QString& name, const QString& avatar) {
    m_step = 1;
    m_scannedUserName = name;
    m_scannedUserAvatar = avatar;
    emit stepChanged();
}

void QrLogin::dropImage() {
    m_imageUrl.clear();
    emit codeChanged();
}

void QrLogin::generateMatrix() {
    m_size = 0;
    m_matrix.clear();
    m_renderedUrl.clear();
    if (!m_codeData.isEmpty()) {
        if (const auto qr = QrEncoder::encodeBytes(m_codeData.toUtf8())) {
            m_size = qr->size;
            m_matrix.reserve(static_cast<qsizetype>(qr->modules.size()));
            QList<bool> bits;
            bits.reserve(static_cast<qsizetype>(qr->modules.size()));
            for (uint8_t module : qr->modules) {
                m_matrix.append(module != 0);
                bits.append(module != 0);
            }
            m_renderedUrl = Platform::QrImageProvider::publish(m_size, bits, Platform::QrImageProvider::Style::ZaloEyes);
        }
    }
    emit matrixChanged();
}

}
