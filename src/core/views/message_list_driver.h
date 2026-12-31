#pragma once

#include "views/chat_scroll_views.h"

#include <QQmlParserStatus>
#include <QQuickItem>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <array>

Q_MOC_INCLUDE("views/chat_composer_views.h")
Q_MOC_INCLUDE("views/chat_suggest_controller.h")
Q_MOC_INCLUDE("views/message_selection.h")

namespace Zalos::Core::Network { class ZaloClient; }

namespace Zalos::Core::Views {

class ChatSuggestController;
class DraftAttachmentModel;
class MessageSelection;

class MessageListDriver : public ChatScrollPolicy, public QQmlParserStatus {
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    QML_NAMED_ELEMENT(MessageListDriver)
    Q_PROPERTY(QQuickItem* list READ list WRITE setList NOTIFY listChanged FINAL)
    Q_PROPERTY(QString draftConvId MEMBER m_draftConvId NOTIFY layoutChanged FINAL)
    Q_PROPERTY(qreal lineStep MEMBER m_lineStep NOTIFY layoutChanged FINAL)
    Q_PROPERTY(qreal revealTop MEMBER m_revealTop NOTIFY layoutChanged FINAL)
    Q_PROPERTY(qreal dateTop MEMBER m_dateTop NOTIFY layoutChanged FINAL)
    Q_PROPERTY(qreal dateHeight MEMBER m_dateHeight NOTIFY layoutChanged FINAL)
    Q_PROPERTY(qreal distance READ distanceToEnd NOTIFY distanceChanged FINAL)
    Q_PROPERTY(qreal viewportY READ viewportY NOTIFY viewportYChanged FINAL)
    Q_PROPERTY(QString flashMsgId READ flashMsgId NOTIFY flashMsgIdChanged FINAL)
    Q_PROPERTY(QString foundMsgId READ foundMsgId NOTIFY foundMsgIdChanged FINAL)

public:
    enum Key { Ignored = 0, Handled, ToComposer, TypeInComposer, ToSidebar, Escape };
    Q_ENUM(Key)

    explicit MessageListDriver(QObject* parent = nullptr);

    void classBegin() override {}
    void componentComplete() override;

    QQuickItem* list() const { return m_list.data(); }
    void setList(QQuickItem* list);
    qreal viewportY() const { return m_viewportY; }
    QString flashMsgId() const { return m_flashMsgId; }
    QString foundMsgId() const { return m_foundMsgId; }

    Q_INVOKABLE void scrollToEnd();
    Q_INVOKABLE void jumpToBottom();
    Q_INVOKABLE void keepEnd();
    Q_INVOKABLE void scrollBy(qreal delta);
    Q_INVOKABLE void scrollPage(int direction);
    Q_INVOKABLE void scrollEnded();
    Q_INVOKABLE void leaveConversation(const QString& draft, Zalos::Core::Views::MessageSelection* selection,
                                       Zalos::Core::Views::ChatSuggestController* suggestions,
                                       Zalos::Core::Views::DraftAttachmentModel* attachments);
    Q_INVOKABLE void showConversation() { openConversation(m_openRow); }
    Q_INVOKABLE int pressKey(int key, int modifiers, const QString& text, bool composerShown, bool chatFocused);
    Q_INVOKABLE QString pickedAt(qreal x, qreal y, int modifiers) const;
    Q_INVOKABLE void jumpToMessage(const QString& msgId, const QString& cliMsgId, int after);
    Q_INVOKABLE void showHit(const QString& msgId);
    Q_INVOKABLE void showReply(int direction);
    Q_INVOKABLE void showNextReaction();
    Q_INVOKABLE void showRow(int row, const QString& msgId);
    Q_INVOKABLE void clearFound();

signals:
    void listChanged();
    void layoutChanged();
    void distanceChanged();
    void viewportYChanged();
    void flashMsgIdChanged();
    void foundMsgIdChanged();
    void revealed(int after);

private slots:
    void syncContentY();
    void syncOriginY();
    void syncContentHeight();
    void syncMargins();
    void syncHeight();
    void syncCount();
    void syncFlicking();
    void syncAtBeginning();

private:
    enum Step { FollowEnd = 0, StickyFollow, MarkerRow, OpenRow, ResetRow, PrependRow, SettleRow, EndReset, FoundRow, StepCount };

    qreal listValue(const char* name) const;
    void setListY(qreal y);
    void showRowAt(int row, int mode);
    QQuickItem* rowItem(int row) const;
    QQuickItem* itemAt(qreal x, qreal y) const;
    QString topMessageId() const;
    void defer(Step step, int row = -1);
    void run(Step step, int row);
    void connectPolicy();
    void connectReveal();
    void connectModel();
    void connectClient();
    void syncHistory();
    void refreshDate();
    void refreshIdleDate();
    void saveAnchor(const QString& convId);
    void placeRow(int row);
    void flash(const QString& msgId);
    void setFlash(const QString& msgId);
    void setFound(const QString& msgId);
    void revealReaction(int kind, const QString& msgId);

    QPointer<Network::ZaloClient> m_client;
    QPointer<QQuickItem> m_list;
    ChatRevealFlow m_reveal;
    std::array<int, StepCount> m_tickets{};
    QTimer m_dateTimer;
    QTimer m_anchorTimer;
    QTimer m_flashTimer;
    QString m_draftConvId;
    QString m_flashMsgId;
    QString m_foundMsgId;
    QString m_requestedMsgId;
    qreal m_lineStep{64};
    qreal m_revealTop{0};
    qreal m_dateTop{0};
    qreal m_dateHeight{0};
    qreal m_viewportY{0};
    int m_openRow{-1};
};

}
