#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

Q_MOC_INCLUDE("views/message_selection.h")

namespace Zalos::Core::Network { class ZaloClient; }

namespace Zalos::Core::Views {

class MessageSelection;

class ChatAreaState : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(ChatAreaState)
    Q_PROPERTY(Zalos::Core::Views::MessageSelection* selection MEMBER m_selection NOTIFY selectionChanged FINAL)
    Q_PROPERTY(bool resultsOpen MEMBER m_resultsOpen NOTIFY resultsOpenChanged FINAL)
    Q_PROPERTY(bool infoCovers MEMBER m_infoCovers NOTIFY infoCoversChanged FINAL)
    Q_PROPERTY(bool docsWanted READ docsWanted WRITE setDocsWanted NOTIFY docsChanged FINAL)
    Q_PROPERTY(bool docsShown READ docsShown NOTIFY docsChanged FINAL)
    Q_PROPERTY(bool searchOpen READ searchOpen WRITE setSearchOpen NOTIFY searchOpenChanged FINAL)
    Q_PROPERTY(QStringList hits READ hits WRITE setHits NOTIFY hitsChanged FINAL)
    Q_PROPERTY(int cursor READ cursor WRITE setCursor NOTIFY hitsChanged FINAL)
    Q_PROPERTY(QString hitId READ hitId NOTIFY hitsChanged FINAL)

public:
    explicit ChatAreaState(QObject* parent = nullptr);

    bool docsWanted() const { return m_docsWanted; }
    void setDocsWanted(bool wanted);
    bool docsShown() const;
    bool searchOpen() const { return m_searchOpen; }
    void setSearchOpen(bool open);
    QStringList hits() const { return m_hits; }
    void setHits(const QStringList& hits);
    int cursor() const { return m_cursor; }
    void setCursor(int cursor);
    QString hitId() const { return m_hits.value(m_cursor); }

    Q_INVOKABLE void openSearch();
    Q_INVOKABLE void closeSearch();
    Q_INVOKABLE void toggleSearch();
    Q_INVOKABLE void toggleDocs();
    Q_INVOKABLE bool takeSearchFocus();
    Q_INVOKABLE bool escape();
    Q_INVOKABLE bool goBack();
    Q_INVOKABLE void openHeaderTarget() const;

signals:
    void selectionChanged();
    void resultsOpenChanged();
    void infoCoversChanged();
    void docsChanged();
    void searchOpenChanged();
    void hitsChanged();
    void searchOpening();
    void searchFocusRequested();
    void searchClosing();
    void resultsCloseRequested();

private:
    QPointer<Network::ZaloClient> m_client;
    MessageSelection* m_selection{nullptr};
    QStringList m_hits;
    int m_cursor{-1};
    bool m_searchOpen{false};
    bool m_searchFocusPending{false};
    bool m_resultsOpen{false};
    bool m_docsWanted{false};
    bool m_infoCovers{false};
};

class EmojiPickerState : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(EmojiPickerState)
    Q_PROPERTY(bool open READ isOpen WRITE setOpen NOTIFY openChanged FINAL)
    Q_PROPERTY(int tab READ tab NOTIFY tabChanged FINAL)
    Q_PROPERTY(bool byHover READ byHover NOTIFY byHoverChanged FINAL)
    Q_PROPERTY(bool split MEMBER m_split NOTIFY splitChanged FINAL)
    Q_PROPERTY(bool searching MEMBER m_searching NOTIFY searchingChanged FINAL)
    Q_PROPERTY(bool popupHovered READ popupHovered WRITE setPopupHovered NOTIFY popupHoveredChanged FINAL)
    Q_PROPERTY(int buttonTab READ buttonTab WRITE setButtonTab NOTIFY buttonTabChanged FINAL)

public:
    explicit EmojiPickerState(QObject* parent = nullptr);

    bool isOpen() const { return m_open; }
    void setOpen(bool open);
    int tab() const { return m_tab; }
    bool byHover() const { return m_byHover; }
    bool popupHovered() const { return m_popupHovered; }
    void setPopupHovered(bool hovered);
    int buttonTab() const { return m_buttonTab; }
    void setButtonTab(int tab);

    Q_INVOKABLE void show(int tab);

signals:
    void openChanged();
    void tabChanged();
    void tabShown(int tab);
    void byHoverChanged();
    void splitChanged();
    void searchingChanged();
    void popupHoveredChanged();
    void buttonTabChanged();

private:
    void setByHover(bool byHover);
    void showTab(int tab);
    void prepare() const;
    void closeAfterInput();

    QPointer<Network::ZaloClient> m_client;
    QTimer m_leaveTimer;
    int m_tab{0};
    int m_buttonTab{-1};
    bool m_open{false};
    bool m_byHover{false};
    bool m_split{false};
    bool m_searching{false};
    bool m_popupHovered{false};
};

}
