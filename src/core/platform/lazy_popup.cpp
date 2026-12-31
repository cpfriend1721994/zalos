#include "lazy_popup.h"

#include <QDebug>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>

namespace Zalos::Core::Platform {

bool LazyPopup::opened() const {
    return m_item && m_item->property("opened").toBool();
}

QObject* LazyPopup::ensure() {
    if (!m_item && !m_popup && !m_source.isEmpty()) m_popup = new QQmlComponent(qmlEngine(this), m_source, this);
    if (m_item || !m_popup) return m_item;
    QQmlContext* declared = m_popup->creationContext();
    QObject* created = m_popup->beginCreate(declared ? declared : qmlContext(this));
    if (!created) {
        qWarning().noquote() << "LazyPopup:" << m_popup->errorString();
        return nullptr;
    }
    created->setParent(parent());
    QObject* host = parent();
    while (host && !qobject_cast<QQuickItem*>(host) && !qobject_cast<QQuickWindow*>(host)) host = host->parent();
    if (auto* window = qobject_cast<QQuickWindow*>(host)) host = window->contentItem();
    if (host) created->setProperty("parent", QVariant::fromValue(static_cast<QQuickItem*>(host)));
    m_popup->completeCreate();
    m_item = created;
    connect(created, SIGNAL(openedChanged()), this, SIGNAL(openedChanged()));
    if (m_destroyOnClose) connect(created, SIGNAL(closed()), this, SLOT(releaseItem()));
    emit itemChanged();
    return created;
}

void LazyPopup::open() {
    if (QObject* popup = ensure()) QMetaObject::invokeMethod(popup, "open");
}

void LazyPopup::close() {
    if (m_item) QMetaObject::invokeMethod(m_item.data(), "close");
}

void LazyPopup::releaseItem() {
    QObject* closing = m_item;
    if (!closing) return;
    closing->disconnect(this);
    m_item = nullptr;
    emit itemChanged();
    emit openedChanged();
    closing->deleteLater();
}

}
