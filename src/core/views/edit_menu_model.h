#pragma once

#include <QPointer>
#include <QQuickItem>

#include "views/action_menu_model.h"

namespace Zalos::Core::Views {

class EditMenuModel : public ActionMenuModel {
    Q_OBJECT
    Q_PROPERTY(QQuickItem* target READ target WRITE setTarget NOTIFY inputsChanged FINAL)
    Q_PROPERTY(bool formattingEnabled MEMBER m_formattingEnabled WRITE setFormattingEnabled NOTIFY inputsChanged FINAL)

public:
    explicit EditMenuModel(QObject* parent = nullptr);

    QQuickItem* target() const { return m_target.data(); }
    void setTarget(QQuickItem* target);
    void setFormattingEnabled(bool enabled) { assign(m_formattingEnabled, enabled); }

public slots:
    void refreshSoon();

signals:
    void formatStyleRequested(const QString& style);
    void formatListRequested(const QString& listStyle);
    void clearFormattingRequested();

protected:
    void fill(MenuRows& rows) override;

private:
    bool on(const char* property) const { return m_target && m_target->property(property).toBool(); }
    bool holds(const char* property) const { return m_target && !m_target->property(property).toString().isEmpty(); }
    void addEdit(MenuRows& rows, const char* action, const char* vi, const char* en, bool enabled);
    void addFormatting(MenuRows& rows);
    void run(const char* action);

    QPointer<QQuickItem> m_target;
    bool m_formattingEnabled{false};
    bool m_refreshQueued{false};
};

}
