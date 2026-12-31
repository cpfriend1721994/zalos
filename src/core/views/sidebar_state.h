#pragma once

#include <QColor>
#include <QObject>
#include <QPointer>
#include <QQmlParserStatus>
#include <QQuickItem>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Network { class ZaloClient; }

namespace Zalos::Core::Views {

class LabelView;

class SidebarState : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(SidebarState)
    Q_PROPERTY(bool lookupEligible MEMBER m_lookupEligible NOTIFY emptyChanged FINAL)
    Q_PROPERTY(bool bannerShown READ bannerShown NOTIFY bannerChanged FINAL)
    Q_PROPERTY(bool paused READ paused NOTIFY bannerChanged FINAL)
    Q_PROPERTY(bool live READ live NOTIFY bannerChanged FINAL)
    Q_PROPERTY(QString bannerText READ bannerText NOTIFY bannerChanged FINAL)
    Q_PROPERTY(QString emptyIcon READ emptyIcon NOTIFY emptyChanged FINAL)
    Q_PROPERTY(QString emptyTitle READ emptyTitle NOTIFY emptyChanged FINAL)
    Q_PROPERTY(QString emptyHint READ emptyHint NOTIFY emptyChanged FINAL)
    Q_PROPERTY(bool typeFiltered READ typeFiltered NOTIFY filterChanged FINAL)
    Q_PROPERTY(QString typeTip READ typeTip NOTIFY filterChanged FINAL)
    Q_PROPERTY(bool labelFiltered READ labelFiltered NOTIFY filterChanged FINAL)
    Q_PROPERTY(bool labelHasColor READ labelHasColor NOTIFY filterChanged FINAL)
    Q_PROPERTY(QColor labelColor READ labelColor NOTIFY filterChanged FINAL)
    Q_PROPERTY(QString labelTip READ labelTip NOTIFY filterChanged FINAL)

public:
    explicit SidebarState(QObject* parent = nullptr);

    bool bannerShown() const;
    bool paused() const;
    bool live() const;
    QString bannerText() const;
    QString emptyIcon() const;
    QString emptyTitle() const;
    QString emptyHint() const;
    bool typeFiltered() const;
    QString typeTip() const;
    bool labelFiltered() const;
    bool labelHasColor() const;
    QColor labelColor() const;
    QString labelTip() const;

signals:
    void bannerChanged();
    void emptyChanged();
    void filterChanged();

private:
    const LabelView* label() const;

    QPointer<Network::ZaloClient> m_client;
    bool m_lookupEligible{false};
};

class ConversationListDriver : public QObject, public QQmlParserStatus {
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    QML_NAMED_ELEMENT(ConversationListDriver)
    Q_PROPERTY(QQuickItem* list READ list WRITE setList NOTIFY listChanged FINAL)

public:
    explicit ConversationListDriver(QObject* parent = nullptr);

    void classBegin() override {}
    void componentComplete() override;

    QQuickItem* list() const { return m_list.data(); }
    void setList(QQuickItem* list);

    Q_INVOKABLE void selectRow(int row);
    Q_INVOKABLE void scrollEnded();
    Q_INVOKABLE void claimIdleFocus();

signals:
    void listChanged();

private:
    int listCount() const;
    int currentRow() const;
    void syncAnchor();
    void showRow(int row);
    void keepTop(int changedRow);

    QPointer<Network::ZaloClient> m_client;
    QPointer<QQuickItem> m_list;
    bool m_pinnedToTop{true};
    bool m_topQueued{false};
};

}
