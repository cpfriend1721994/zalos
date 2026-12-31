#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QString>

#include "../models/message_model.h"

namespace Zalos::Core::Views {

class ChatScrollPolicy : public QObject {
    Q_OBJECT
    Q_PROPERTY(qreal contentY READ contentY WRITE setContentY FINAL)
    Q_PROPERTY(qreal originY READ originY WRITE setOriginY FINAL)
    Q_PROPERTY(qreal contentHeight READ contentHeight WRITE setContentHeight FINAL)
    Q_PROPERTY(qreal topMargin READ topMargin WRITE setTopMargin FINAL)
    Q_PROPERTY(qreal bottomMargin READ bottomMargin WRITE setBottomMargin FINAL)
    Q_PROPERTY(qreal viewHeight READ viewHeight WRITE setViewHeight FINAL)
    Q_PROPERTY(int count READ count WRITE setCount FINAL)
    Q_PROPERTY(bool moving READ moving WRITE setMoving FINAL)
    Q_PROPERTY(bool flicking READ flicking WRITE setFlicking FINAL)
    Q_PROPERTY(bool atYBeginning READ atYBeginning WRITE setAtYBeginning FINAL)
    Q_PROPERTY(bool loadingHistory READ loadingHistory WRITE setLoadingHistory FINAL)
    Q_PROPERTY(bool historyExhausted READ historyExhausted WRITE setHistoryExhausted FINAL)
    Q_PROPERTY(bool stickToBottom READ stickToBottom NOTIFY stickToBottomChanged FINAL)
    Q_PROPERTY(int newBelow READ newBelow NOTIFY newBelowChanged FINAL)
    Q_PROPERTY(QString dateLabel READ dateLabel NOTIFY dateLabelChanged FINAL)
    Q_PROPERTY(bool dateShown READ dateShown NOTIFY dateShownChanged FINAL)

public:
    explicit ChatScrollPolicy(QObject* parent = nullptr);

    qreal contentY() const { return m_contentY; }
    void setContentY(qreal value);
    qreal originY() const { return m_originY; }
    void setOriginY(qreal value) { m_originY = value; }
    qreal contentHeight() const { return m_contentHeight; }
    void setContentHeight(qreal value);
    qreal topMargin() const { return m_topMargin; }
    void setTopMargin(qreal value) { m_topMargin = value; }
    qreal bottomMargin() const { return m_bottomMargin; }
    void setBottomMargin(qreal value) { m_bottomMargin = value; }
    qreal viewHeight() const { return m_viewHeight; }
    void setViewHeight(qreal value);
    int count() const { return m_count; }
    void setCount(int value);
    bool moving() const { return m_moving; }
    void setMoving(bool value);
    bool flicking() const { return m_flicking; }
    void setFlicking(bool value);
    bool atYBeginning() const { return m_atYBeginning; }
    void setAtYBeginning(bool value);
    bool loadingHistory() const { return m_loadingHistory; }
    void setLoadingHistory(bool value) { m_loadingHistory = value; }
    bool historyExhausted() const { return m_historyExhausted; }
    void setHistoryExhausted(bool value) { m_historyExhausted = value; }

    bool stickToBottom() const { return m_stickToBottom; }
    int newBelow() const { return m_newBelow; }
    QString dateLabel() const { return m_dateLabel; }
    bool dateShown() const { return m_dateShown; }

    Q_INVOKABLE void beginAutoScroll();
    Q_INVOKABLE void endAutoScroll();
    Q_INVOKABLE bool scrollIdle() const;
    Q_INVOKABLE qreal endTargetY(qreal current) const;
    Q_INVOKABLE qreal scrolledY(qreal delta) const;
    Q_INVOKABLE void noteUserScroll(qreal y);
    void beginConversation(bool stick);
    Q_INVOKABLE void openConversation(int scrollRow);
    Q_INVOKABLE bool settled() const;
    Q_INVOKABLE bool wantsDate(qreal distance, int rows);
    Q_INVOKABLE bool showDate(double ts, const QString& label, bool separatorAtTop);
    Q_INVOKABLE void hideDate();
    Q_INVOKABLE void beginReveal(int row);
    Q_INVOKABLE qreal revealContentY(qreal itemY, qreal itemHeight, qreal overlayTop) const;
    Q_INVOKABLE int markerScrollRow(int row);
    Q_INVOKABLE void noteIncoming(int added);
    Q_INVOKABLE void clearNewBelow();
    Q_INVOKABLE void beginReset(const QString& topMsgId);
    Q_INVOKABLE QString resetAnchor() const { return m_resetAnchor; }
    Q_INVOKABLE void endReset();
    Q_INVOKABLE int rowAfterReset(int anchorRow) const;
    Q_INVOKABLE int rowAfterPrepend(int added, qreal headerHeight) const;

signals:
    void stickToBottomChanged();
    void newBelowChanged();
    void dateLabelChanged();
    void dateShownChanged();
    void dateRefreshRequested();
    void rowScrollRequested(int row);
    void loadOlderRequested();
    void followEndRequested(bool deferred);
    void revealSettleRequested(int row);

private:
    qreal endY() const;
    qreal scrollMaxY() const;
    qreal distanceToEnd() const;
    qreal minRevealY() const;
    qreal maxRevealY() const;
    void setStick(bool value);
    void setNewBelow(int value);
    void setDateShown(bool value);
    void checkAtEnd();
    bool wantsOlder() const;
    void requestOlder();
    void settleReveal();
    void cancelReveal();

    qreal m_contentY{0};
    qreal m_originY{0};
    qreal m_contentHeight{0};
    qreal m_topMargin{0};
    qreal m_bottomMargin{0};
    qreal m_viewHeight{0};
    int m_count{0};
    bool m_moving{false};
    bool m_flicking{false};
    bool m_atYBeginning{false};
    bool m_olderQueued{false};
    bool m_olderAsked{false};
    bool m_loadingHistory{false};
    bool m_historyExhausted{false};
    bool m_stickToBottom{true};
    bool m_endReached{false};
    bool m_detachedByMove{false};
    bool m_autoScrolling{false};
    bool m_resetting{false};
    QString m_resetAnchor;
    int m_newBelow{0};
    int m_revealRow{-1};
    int m_revealSettles{0};
    QElapsedTimer m_opened;
    double m_dateTs{-1};
    QString m_dateLabel;
    bool m_dateShown{false};
};

class ChatRevealFlow : public QObject {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Models::MessageModel* model READ model WRITE setModel NOTIFY modelChanged FINAL)

public:
    enum Kind { None = 0, Jump = 1, Search = 2, Found = 3, Reaction = 4, ReactionJump = 5 };
    Q_ENUM(Kind)
    enum After { Stay = 0, ClosePin = 1, CollapsePin = 2 };
    Q_ENUM(After)
    static constexpr int kReactionSkips = 20;

    explicit ChatRevealFlow(QObject* parent = nullptr);
    Models::MessageModel* model() const { return m_model.data(); }
    void setModel(Models::MessageModel* model);

    Q_INVOKABLE void start(int kind, const QString& msgId, const QString& cliMsgId = QString(), int after = Stay);
    Q_INVOKABLE void beginReactionWalk();
    Q_INVOKABLE void showReply(const QString& msgId, int direction);
    Q_INVOKABLE void finish(const QString& msgId);
    void resolve(const QString& msgId, int row, const QString& rowMsgId);

signals:
    void modelChanged();
    void requested(const QString& msgId);
    void shown(int row, const QString& msgId, int kind, int after);
    void missing();
    void nextReactionNeeded();
    void endRequested();

private:
    QPointer<Models::MessageModel> m_model;
    int m_kind{None};
    int m_after{Stay};
    int m_reactionBudget{0};
    QString m_msgId;
    QString m_cliMsgId;
};

}
