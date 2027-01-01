#pragma once

#include "views/action_menu_model.h"

namespace Zalos::Core::Views {

class ShellMenuModel : public ActionMenuModel {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Views::ShellMenuModel::Menu menu READ menu WRITE setMenu NOTIFY inputsChanged FINAL)
    Q_PROPERTY(int labelId MEMBER m_labelId WRITE setLabelId NOTIFY inputsChanged FINAL)

public:
    enum Menu { None, Account, Screenshot, Business, AddFriend, LabelFolder, LabelFilter, TypeFilter, CloudItem };
    Q_ENUM(Menu)

    explicit ShellMenuModel(QObject* parent = nullptr);

    Menu menu() const { return m_menu; }
    void setMenu(Menu menu) { assign(m_menu, menu); }
    void setLabelId(int id) { assign(m_labelId, id); }

signals:
    void shortcutsRequested();
    void logoutRequested();
    void messageRequested(const QString& msgId);

protected:
    void fill(MenuRows& rows) override;

private:
    void fillAccount(MenuRows& rows);
    void fillScreenshot(MenuRows& rows);
    void fillBusiness(MenuRows& rows);
    void fillAddFriend(MenuRows& rows);
    void fillLabelFolder(MenuRows& rows);
    void fillLabelFilter(MenuRows& rows);
    void fillTypeFilter(MenuRows& rows);
    void fillCloudItem(MenuRows& rows);

    Menu m_menu{None};
    int m_labelId{0};
};

class ChatMenuModel : public ActionMenuModel {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Views::ChatMenuModel::Menu menu READ menu WRITE setMenu NOTIFY inputsChanged FINAL)
    Q_PROPERTY(bool searchOverflow MEMBER m_searchOverflow WRITE setSearchOverflow NOTIFY inputsChanged FINAL)
    Q_PROPERTY(bool canAddMembers MEMBER m_canAddMembers WRITE setCanAddMembers NOTIFY inputsChanged FINAL)
    Q_PROPERTY(QString targetId MEMBER m_targetId WRITE setTargetId NOTIFY inputsChanged FINAL)
    Q_PROPERTY(QString memberId MEMBER m_memberId WRITE setMemberId NOTIFY inputsChanged FINAL)
    Q_PROPERTY(QString memberName MEMBER m_memberName WRITE setMemberName NOTIFY inputsChanged FINAL)
    Q_PROPERTY(QString memberRole MEMBER m_memberRole WRITE setMemberRole NOTIFY inputsChanged FINAL)

public:
    enum Menu { None, HeaderMore, ReportReasons, Member };
    Q_ENUM(Menu)

    explicit ChatMenuModel(QObject* parent = nullptr);

    Menu menu() const { return m_menu; }
    void setMenu(Menu menu) { assign(m_menu, menu); }
    void setSearchOverflow(bool on) { assign(m_searchOverflow, on); }
    void setCanAddMembers(bool on) { assign(m_canAddMembers, on); }
    void setTargetId(const QString& id) { assign(m_targetId, id); }
    void setMemberId(const QString& id) { assign(m_memberId, id); }
    void setMemberName(const QString& name) { assign(m_memberName, name); }
    void setMemberRole(const QString& role) { assign(m_memberRole, role); }

signals:
    void searchRequested();
    void addToGroupsRequested();
    void otherReasonRequested();

protected:
    void fill(MenuRows& rows) override;

private:
    void fillHeaderMore(MenuRows& rows);
    void fillReportReasons(MenuRows& rows);
    void fillMember(MenuRows& rows);

    Menu m_menu{None};
    bool m_searchOverflow{false};
    bool m_canAddMembers{false};
    QString m_targetId;
    QString m_memberId;
    QString m_memberName;
    QString m_memberRole;
};

}
