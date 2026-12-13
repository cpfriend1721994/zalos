#include "popup_placement.h"

#include <QPointF>
#include <algorithm>

namespace Zalos::Core::Platform {

namespace {
constexpr double kEdge = 8.0;
}

PopupPlacement::PopupPlacement(QObject* parent) : QObject(parent) {
    s_instance = this;
}

PopupPlacement::~PopupPlacement() {
    if (s_instance == this) s_instance = nullptr;
}

double PopupPlacement::mapX(QQuickItem* from, QQuickItem* to, double x, double y) const {
    if (from == nullptr) return x;
    return from->mapToItem(to, QPointF(x, y)).x();
}

double PopupPlacement::mapY(QQuickItem* from, QQuickItem* to, double x, double y) const {
    if (from == nullptr) return y;
    return from->mapToItem(to, QPointF(x, y)).y();
}

double PopupPlacement::dropdownLeft(double anchorX, double anchorWidth, double menuWidth, double rootWidth, double gap) const {
    return std::max(kEdge, std::min(anchorX + anchorWidth - menuWidth, rootWidth - menuWidth - gap));
}

double PopupPlacement::dropdownTop(double anchorY, double anchorHeight, double menuHeight, double rootHeight, double gap) const {
    double top = anchorY + anchorHeight + gap;
    if (top + menuHeight > rootHeight - kEdge) top = anchorY - menuHeight - gap;
    return std::max(kEdge, std::min(top, rootHeight - menuHeight - kEdge));
}

double PopupPlacement::contextLeft(double x, double menuWidth, double rootWidth) const {
    return std::max(kEdge, std::min(x, rootWidth - menuWidth - kEdge));
}

double PopupPlacement::contextTop(double y, double menuHeight, double rootHeight) const {
    return std::max(kEdge, y + menuHeight > rootHeight - kEdge ? y - menuHeight : y);
}

}
