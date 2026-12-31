#include "tooltip_controller.h"

namespace Zalos::Core::Platform {

TooltipController::TooltipController(QObject* parent) : QObject(parent) {
    s_instance = this;
}

TooltipController::~TooltipController() {
    if (s_instance == this) s_instance = nullptr;
}

void TooltipController::show(QQuickItem* target, const QString& text, int delay) {
    if (!target || text.isEmpty()) {
        hide(target);
        return;
    }
    if (m_target == target && m_text == text && m_delay == delay) return;
    m_target = target;
    m_text = text;
    m_delay = delay;
    emit changed();
}

void TooltipController::hide(QQuickItem* target) {
    if ((target && m_target != target) || (!m_target && m_text.isEmpty())) return;
    m_target = nullptr;
    m_text.clear();
    emit changed();
}

}
