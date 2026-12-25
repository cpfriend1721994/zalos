#include "idle_trim.h"

#include <utility>

namespace Zalos::Core::Platform {

IdleTrim::IdleTrim(Hooks hooks, QObject* parent, int lightMs, int deepMs)
    : QObject(parent), m_hooks(std::move(hooks)), m_lightMs(lightMs), m_deepMs(deepMs) {
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &IdleTrim::step);
    m_sinceInput.start();
    m_timer.start(m_lightMs);
}

void IdleTrim::noteInput() {
    m_sinceInput.restart();
    if (m_stage == Stage::Light) return;
    m_stage = Stage::Light;
    m_timer.start(m_lightMs);
}

void IdleTrim::step() {
    const int target = m_stage == Stage::Light ? m_lightMs : m_deepMs;
    const int idle = static_cast<int>(qMin<qint64>(m_sinceInput.elapsed(), m_deepMs));
    if (idle < target) {
        m_timer.start(target - idle);
        return;
    }
    if (m_hooks.busy()) {
        m_timer.start(m_lightMs);
        return;
    }
    if (m_stage == Stage::Light) {
        m_stage = Stage::Deep;
        m_timer.start(qMax(1, m_deepMs - idle));
        m_hooks.light();
        return;
    }
    m_stage = Stage::Done;
    m_hooks.deep();
}

}
