#include "call_views.h"

#include <QStringList>

namespace Zalos::Core::Call {

CallMemberView::CallMemberView(QObject* parent) : QObject(parent) {}

void CallMemberView::apply(const QVariantMap& map) {
    m_src = map.value(QStringLiteral("src")).toInt();
    m_name = map.value(QStringLiteral("name")).toString();
    m_avatar = map.value(QStringLiteral("avatar")).toString();
    m_state = map.value(QStringLiteral("state")).toString();
    m_camOff = map.value(QStringLiteral("camOff")).toBool();
    m_muted = map.value(QStringLiteral("muted")).toBool();
    const QStringList parts = m_name.split(QLatin1Char(' '));
    m_lastWord = parts.isEmpty() ? QString() : parts.last();
    emit changed();
}

CallVideoSourceView::CallVideoSourceView(QObject* parent) : QObject(parent) {}

void CallVideoSourceView::apply(const QVariantMap& map) {
    m_src = map.value(QStringLiteral("src")).toInt();
    emit changed();
}

CallScreenSourceView::CallScreenSourceView(QObject* parent) : QObject(parent) {}

void CallScreenSourceView::apply(const QVariantMap& map) {
    m_sourceId = map.value(QStringLiteral("id")).toString();
    m_index = map.value(QStringLiteral("index")).toInt();
    m_name = map.value(QStringLiteral("name")).toString();
    m_width = map.value(QStringLiteral("width")).toInt();
    m_height = map.value(QStringLiteral("height")).toInt();
    m_isPrimary = map.value(QStringLiteral("isPrimary")).toBool();
    m_isAll = map.value(QStringLiteral("isAll")).toBool();
    m_screenCount = map.value(QStringLiteral("screenCount")).toInt();
    m_preview = map.value(QStringLiteral("preview")).toString();
    emit changed();
}

CallDeviceView::CallDeviceView(QObject* parent) : QObject(parent) {}

void CallDeviceView::apply(const QVariantMap& map) {
    m_deviceId = map.value(QStringLiteral("id")).toString();
    m_name = map.value(QStringLiteral("name")).toString();
    emit changed();
}

}
