#include "call_stage_item.h"

namespace Zalos::Core::Call {

CallStageItem::CallStageItem(QQuickItem* parent) : QQuickItem(parent) {}

void CallStageItem::setMinimized(bool minimized) {
    if (m_minimized == minimized) return;
    m_minimized = minimized;
    emit minimizedChanged();
    emit barInsetChanged();
}

void CallStageItem::setControlBarHeight(qreal height) {
    if (m_controlBarHeight == height) return;
    m_controlBarHeight = height;
    emit controlBarHeightChanged();
    emit barInsetChanged();
}

}
