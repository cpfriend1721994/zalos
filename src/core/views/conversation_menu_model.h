#pragma once

#include <QPointer>

#include "views/action_menu_model.h"
#include "views/conversation_selection.h"

namespace Zalos::Core::Views {

class ConversationMenuModel : public ActionMenuModel {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Views::ConversationMenuModel::Menu menu READ menu WRITE setMenu NOTIFY inputsChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::ConversationSelection* selection READ selection WRITE setSelection NOTIFY inputsChanged FINAL)
    Q_PROPERTY(QString msgId MEMBER m_msgId WRITE setMsgId NOTIFY inputsChanged FINAL)
    Q_PROPERTY(QString convId MEMBER m_convId WRITE setConvId NOTIFY inputsChanged FINAL)
    Q_PROPERTY(QString text MEMBER m_text WRITE setText NOTIFY inputsChanged FINAL)

public:
    enum Menu { None, Conversation, Bulk, SearchHit };
    Q_ENUM(Menu)

    explicit ConversationMenuModel(QObject* parent = nullptr);

    Menu menu() const { return m_menu; }
    void setMenu(Menu menu) { assign(m_menu, menu); }
    ConversationSelection* selection() const { return m_selection.data(); }
    void setSelection(ConversationSelection* selection);
    void setMsgId(const QString& id) { assign(m_msgId, id); }
    void setConvId(const QString& id) { assign(m_convId, id); }
    void setText(const QString& text) { assign(m_text, text); }

protected:
    void fill(MenuRows& rows) override;

private:
    using Pick = std::function<void(int value)>;

    void fillConversation(MenuRows& rows);
    void fillBulk(MenuRows& rows);
    void fillSearchHit(MenuRows& rows);
    void addVisibility(MenuRows& rows);
    void addMute(MenuRows& rows, const char* id, const char* icon, const Pick& mute);
    void addLabels(MenuRows& rows, const char* id, const char* icon, int current, const Pick& label);

    Menu m_menu{None};
    QPointer<ConversationSelection> m_selection;
    QString m_msgId;
    QString m_convId;
    QString m_text;
};

}
