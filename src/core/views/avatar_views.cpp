#include "views/avatar_views.h"

#include <QtGlobal>

namespace Zalos::Core::Views {

AvatarMemberView::AvatarMemberView(QObject* parent) : QObject(parent) {}

void AvatarMemberView::apply(const QVariantMap& map) {
    m_name = map.value(QStringLiteral("name")).toString();
    m_avatar = map.value(QStringLiteral("avatar")).toString();
    emit changed();
}

AvatarCompositeView::AvatarCompositeView(QObject* parent) : QObject(parent) {}

QVariantList AvatarCompositeView::cells() const {
    QVariantList out;
    out.reserve(m_cells.size());
    for (AvatarMemberView* cell : m_cells.active) out.append(QVariant::fromValue<QObject*>(cell));
    return out;
}

void AvatarCompositeView::assign(const QVariantList& members, int memberCount) {
    m_total = int(members.size());
    m_shownCount = memberCount > 4 ? 3 : qMin(4, m_total);
    const int take = qMin(m_shownCount, m_total);
    m_cells.resize(this, take);
    for (int i = 0; i < take; ++i) m_cells[i]->apply(members.at(i).toMap());
    emit changed();
}

}
