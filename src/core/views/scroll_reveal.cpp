#include "views/scroll_reveal.h"

#include <QPointF>

#include <algorithm>
#include <cmath>

namespace Zalos::Core::Views {

ScrollReveal::ScrollReveal(QObject* parent) : QObject(parent) {}

void ScrollReveal::setTriesLeft(int tries) {
    if (m_triesLeft == tries) return;
    m_triesLeft = tries;
    emit triesLeftChanged();
}

void ScrollReveal::setSection(const QString& section) {
    if (m_section == section) return;
    m_section = section;
    emit sectionChanged();
}

void ScrollReveal::setContentY(double y) {
    if (m_contentY == y) return;
    m_contentY = y;
    emit contentYChanged();
}

void ScrollReveal::start(const QString& section) {
    m_lastY = -1.0;
    setSection(section);
    setTriesLeft(section.isEmpty() ? 0 : kSectionTries);
}

bool ScrollReveal::revealItem(QQuickItem* target, QQuickItem* content, double topPadding, double maxY) {
    if (m_triesLeft <= 0) return false;
    setTriesLeft(m_triesLeft - 1);
    if (!target || target->height() <= 0 || target->y() <= 0) return false;
    const double y = target->mapToItem(content, QPointF()).y() - topPadding;
    const bool settled = std::abs(y - m_lastY) < 1.0;
    m_lastY = y;
    setContentY(std::max(0.0, std::min(y, maxY)));
    if (settled && y <= maxY) setTriesLeft(0);
    if (m_triesLeft == 0) setSection(QString());
    return true;
}

bool ScrollReveal::revealHeader(QQuickItem* header, double maxY, bool loaded, bool userScrolling) {
    if (m_triesLeft <= 0 || !header) return false;
    setTriesLeft(userScrolling ? 0 : m_triesLeft - 1);
    if (userScrolling || !header->isVisible()) return false;
    const double bottom = std::max(0.0, maxY);
    const double y = header->y();
    setContentY(std::min(y, bottom));
    if (loaded && y <= bottom) setTriesLeft(0);
    return true;
}

}
