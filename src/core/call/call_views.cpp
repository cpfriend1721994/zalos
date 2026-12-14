#include "call_views.h"

#include <QStringList>

namespace Zalos::Core::Call {

CallMemberView::CallMemberView(QObject* parent) : QObject(parent) {}

void CallMemberView::apply(const QVariantMap& map) {
    const int src = map.value(QStringLiteral("src")).toInt();
    const QString name = map.value(QStringLiteral("name")).toString();
    const QString avatar = map.value(QStringLiteral("avatar")).toString();
    const QString state = map.value(QStringLiteral("state")).toString();
    const bool camOff = map.value(QStringLiteral("camOff")).toBool();
    const bool muted = map.value(QStringLiteral("muted")).toBool();
    const QStringList parts = name.split(QLatin1Char(' '));
    const QString lastWord = parts.isEmpty() ? QString() : parts.last();
    if (src == m_src && name == m_name && avatar == m_avatar && state == m_state && camOff == m_camOff
        && muted == m_muted && lastWord == m_lastWord) {
        return;
    }
    m_src = src;
    m_name = name;
    m_avatar = avatar;
    m_state = state;
    m_camOff = camOff;
    m_muted = muted;
    m_lastWord = lastWord;
    emit changed();
}

CallVideoSourceView::CallVideoSourceView(QObject* parent) : QObject(parent) {}

void CallVideoSourceView::apply(const QVariantMap& map) {
    const int src = map.value(QStringLiteral("src")).toInt();
    if (src == m_src) return;
    m_src = src;
    emit changed();
}

CallScreenSourceView::CallScreenSourceView(QObject* parent) : QObject(parent) {}

void CallScreenSourceView::apply(const QVariantMap& map) {
    const QString sourceId = map.value(QStringLiteral("id")).toString();
    const int index = map.value(QStringLiteral("index")).toInt();
    const QString name = map.value(QStringLiteral("name")).toString();
    const int width = map.value(QStringLiteral("width")).toInt();
    const int height = map.value(QStringLiteral("height")).toInt();
    const bool isPrimary = map.value(QStringLiteral("isPrimary")).toBool();
    const bool isAll = map.value(QStringLiteral("isAll")).toBool();
    const int screenCount = map.value(QStringLiteral("screenCount")).toInt();
    const QString preview = map.value(QStringLiteral("preview")).toString();
    if (sourceId == m_sourceId && index == m_index && name == m_name && width == m_width && height == m_height
        && isPrimary == m_isPrimary && isAll == m_isAll && screenCount == m_screenCount && preview == m_preview) {
        return;
    }
    m_sourceId = sourceId;
    m_index = index;
    m_name = name;
    m_width = width;
    m_height = height;
    m_isPrimary = isPrimary;
    m_isAll = isAll;
    m_screenCount = screenCount;
    m_preview = preview;
    emit changed();
}

CallDeviceView::CallDeviceView(QObject* parent) : QObject(parent) {}

void CallDeviceView::apply(const QVariantMap& map) {
    const QString deviceId = map.value(QStringLiteral("id")).toString();
    const QString name = map.value(QStringLiteral("name")).toString();
    if (deviceId == m_deviceId && name == m_name) return;
    m_deviceId = deviceId;
    m_name = name;
    emit changed();
}

}
