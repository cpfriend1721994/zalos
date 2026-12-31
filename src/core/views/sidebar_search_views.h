#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>

namespace Zalos::Core::Network { class ZaloClient; }

namespace Zalos::Core::Views {

class SidebarSearchController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QObject* client READ client WRITE setClient NOTIFY clientChanged FINAL)
    Q_PROPERTY(int listCount READ listCount WRITE setListCount NOTIFY countsChanged FINAL)
    Q_PROPERTY(QString query READ query NOTIFY queryChanged FINAL)
    Q_PROPERTY(bool searching READ searching NOTIFY queryChanged FINAL)
    Q_PROPERTY(bool lookupEligible READ lookupEligible NOTIFY queryChanged FINAL)
    Q_PROPERTY(QString tab READ tab NOTIFY tabChanged FINAL)
    Q_PROPERTY(int chatCount READ chatCount NOTIFY countsChanged FINAL)
    Q_PROPERTY(int peopleCount READ peopleCount NOTIFY countsChanged FINAL)
    Q_PROPERTY(int messageCount READ messageCount NOTIFY countsChanged FINAL)
    Q_PROPERTY(int tabHits READ tabHits NOTIFY countsChanged FINAL)
    Q_PROPERTY(bool engaged READ engaged WRITE setEngaged NOTIFY engagedChanged FINAL)
    Q_PROPERTY(bool recentShown READ recentShown NOTIFY recentShownChanged FINAL)

public:
    explicit SidebarSearchController(QObject* parent = nullptr);

    QObject* client() const;
    void setClient(QObject* client);
    int listCount() const { return m_listCount; }
    void setListCount(int count);
    QString query() const { return m_query; }
    bool searching() const { return !m_query.isEmpty(); }
    bool lookupEligible() const;
    QString tab() const { return m_tab; }
    int chatCount() const;
    int peopleCount() const;
    int messageCount() const;
    int tabHits() const;
    bool engaged() const { return m_engaged; }
    void setEngaged(bool engaged);
    bool recentShown() const { return m_recentShown; }

    Q_INVOKABLE void setInput(const QString& text, const QString& preedit, int cursor);
    Q_INVOKABLE void selectTab(const QString& tab);
    Q_INVOKABLE void openFirstPersonHit();
    Q_INVOKABLE void cancelPendingHit();
    Q_INVOKABLE void openPerson(const QString& id, const QString& name, const QString& avatar, bool isGroup);
    Q_INVOKABLE void openMessage(const QString& convId, const QString& msgId);
    Q_INVOKABLE void noteOpened(const QString& id);
    Q_INVOKABLE void openRecent(int row);
    Q_INVOKABLE void removeRecent(int row);
    Q_INVOKABLE void clearRecent();

signals:
    void clientChanged();
    void queryChanged();
    void tabChanged();
    void countsChanged();
    void clearRequested();
    void engagedChanged();
    void recentShownChanged();
    void inputRequested(const QString& text);

private:
    void applyInput();
    void refreshQuery();
    void refreshCounts();
    void refreshRecent();
    void onPeopleCountChanged();
    void pickTab();
    void setTab(const QString& tab);

    Network::ZaloClient* m_client{nullptr};
    QList<QMetaObject::Connection> m_connections;
    QTimer m_debounce;
    QTimer m_pickTimer;
    QString m_input;
    QString m_query;
    QString m_tab{QStringLiteral("chats")};
    int m_listCount{0};
    bool m_tabPicked{false};
    bool m_pendingFirstHit{false};
    bool m_engaged{false};
    bool m_recentShown{false};
};

}
