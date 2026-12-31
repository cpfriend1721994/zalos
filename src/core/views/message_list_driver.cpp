#include "views/message_list_driver.h"

#include "models/message_model.h"
#include "models/message_search_model.h"
#include "network/reaction_board.h"
#include "network/zalo_client.h"
#include "platform/language.h"
#include "platform/text_utils.h"
#include "views/chat_controller_views.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace Zalos::Core::Views {

using namespace std::chrono_literals;

namespace {

constexpr int kAtTop = 0;
constexpr int kAtCenter = 1;
constexpr qreal kViewportStep = 120.0;
constexpr qreal kNearEnd = 48.0;
constexpr qreal kPageShare = 0.85;
constexpr qreal kPageSteps = 1.875;
constexpr qreal kOlderSteps = 1.25;
constexpr qreal kTopProbeX = 20.0;
constexpr qreal kProbeGap = 4.0;
constexpr qreal kSeparatorSlack = 8.0;

}

MessageListDriver::MessageListDriver(QObject* parent)
    : ChatScrollPolicy(parent), m_client(Network::ZaloClient::s_instance) {
    const auto prepare = [this](QTimer& timer, std::chrono::milliseconds wait, auto action) {
        timer.setSingleShot(true);
        timer.setInterval(wait);
        connect(&timer, &QTimer::timeout, this, action);
    };
    prepare(m_dateTimer, 1200ms, [this]() { hideDate(); });
    prepare(m_flashTimer, 900ms, [this]() { setFlash(QString()); });
    prepare(m_anchorTimer, 400ms, [this]() {
        if (settled() && m_client) saveAnchor(m_client->currentConversationId());
    });
    connectPolicy();
    connectReveal();
}

void MessageListDriver::setList(QQuickItem* list) {
    if (m_list == list) return;
    if (m_list) m_list->disconnect(this);
    m_list = list;
    emit listChanged();
}

void MessageListDriver::componentComplete() {
    if (m_client) {
        connectClient();
        connectModel();
        syncHistory();
    }
    if (!m_list) return;
    connect(m_list, SIGNAL(originYChanged()), this, SLOT(syncOriginY()));
    connect(m_list, SIGNAL(topMarginChanged()), this, SLOT(syncMargins()));
    connect(m_list, SIGNAL(bottomMarginChanged()), this, SLOT(syncMargins()));
    connect(m_list, SIGNAL(heightChanged()), this, SLOT(syncHeight()));
    connect(m_list, SIGNAL(contentHeightChanged()), this, SLOT(syncContentHeight()));
    connect(m_list, SIGNAL(countChanged()), this, SLOT(syncCount()));
    connect(m_list, SIGNAL(contentYChanged()), this, SLOT(syncContentY()));
    connect(m_list, SIGNAL(flickingChanged()), this, SLOT(syncFlicking()));
    connect(m_list, SIGNAL(atYBeginningChanged()), this, SLOT(syncAtBeginning()));
    syncOriginY();
    syncMargins();
    syncHeight();
    syncContentHeight();
    syncCount();
    syncContentY();
    syncFlicking();
    syncAtBeginning();
}

void MessageListDriver::connectPolicy() {
    connect(this, &ChatScrollPolicy::loadOlderRequested, this, [this]() {
        if (m_client) m_client->loadOlderMessages();
    });
    connect(this, &ChatScrollPolicy::followEndRequested, this, [this](bool deferred) {
        if (deferred) defer(StickyFollow);
        else scrollToEnd();
    });
    connect(this, &ChatScrollPolicy::revealSettleRequested, this, [this](int row) { defer(SettleRow, row); });
    connect(this, &ChatScrollPolicy::rowScrollRequested, this, [this](int row) { defer(OpenRow, row); });
    connect(this, &ChatScrollPolicy::dateRefreshRequested, this, &MessageListDriver::refreshDate);
}

void MessageListDriver::connectReveal() {
    connect(&m_reveal, &ChatRevealFlow::requested, this, [this](const QString& msgId) {
        if (m_client) m_client->requestReveal(msgId);
    });
    connect(&m_reveal, &ChatRevealFlow::nextReactionNeeded, this, [this]() {
        if (m_client) revealReaction(ChatRevealFlow::Reaction, m_client->reactionBoard()->nextUnreadId());
    });
    connect(&m_reveal, &ChatRevealFlow::endRequested, this, &MessageListDriver::scrollToEnd);
    connect(&m_reveal, &ChatRevealFlow::missing, this, [this]() {
        if (m_client) m_client->showNotice(Platform::L("Tin nhắn này không có trong lịch sử đã lưu trên máy.",
                                                       "This message is not in the history stored on this device."));
    });
    connect(&m_reveal, &ChatRevealFlow::shown, this, [this](int row, const QString& msgId, int kind, int after) {
        if (kind == ChatRevealFlow::Found) setFound(msgId);
        showRow(row, msgId);
        if (after != ChatRevealFlow::Stay) emit revealed(after);
    });
}

void MessageListDriver::connectModel() {
    using Models::MessageModel;
    MessageModel* const model = m_client->messageModel();
    m_reveal.setModel(model);
    connect(model, &MessageModel::incomingAppended, this, &MessageListDriver::noteIncoming);
    connect(model, &MessageModel::outgoingAppended, this, [this]() {
        jumpToBottom();
        defer(StickyFollow);
    });
    connect(model, &MessageModel::unreadMarkerChanged, this, [this](int row) {
        const int target = markerScrollRow(row);
        if (target >= 0) defer(MarkerRow, target);
    });
    connect(model, &MessageModel::modelAboutToBeReset, this, [this]() {
        saveAnchor(m_draftConvId);
        beginReset(topMessageId());
    });
    connect(model, &MessageModel::modelReset, this, [this, model]() {
        const int row = rowAfterReset(model->rowOfMessage(resetAnchor()));
        defer(row >= 0 ? ResetRow : StickyFollow, row);
        defer(EndReset);
    });
    connect(model, &MessageModel::olderPrepended, this, [this](int added) {
        const auto* header = m_list ? m_list->property("headerItem").value<QQuickItem*>() : nullptr;
        const int row = rowAfterPrepend(added, header ? header->height() : 0);
        if (row >= 0) defer(PrependRow, row);
    });
}

void MessageListDriver::connectClient() {
    using Network::ZaloClient;
    connect(m_client, &ZaloClient::historyLoadingChanged, this, &MessageListDriver::syncHistory);
    connect(m_client, &ZaloClient::currentConversationChanged, this, [this]() {
        syncHistory();
        clearFound();
    });
    connect(m_client, &ZaloClient::revealRequested, this, [this](const QString& msgId) {
        m_requestedMsgId = msgId;
        defer(FoundRow);
    });
    connect(m_client, &ZaloClient::revealFinished, this, [this](const QString& msgId) { m_reveal.finish(msgId); });
    connect(m_client, &ZaloClient::reactionJumpRequested, this, [this](const QString& msgId) {
        revealReaction(ChatRevealFlow::ReactionJump, msgId);
    });
    auto* const search = m_client->messageSearch();
    connect(search, &Models::MessageSearchModel::countChanged, this, [this, search]() {
        if (search->count() == 0) clearFound();
    });
}

void MessageListDriver::syncHistory() {
    setLoadingHistory(m_client->isLoadingHistory());
    setHistoryExhausted(m_client->historyExhausted());
}

qreal MessageListDriver::listValue(const char* name) const {
    return m_list ? m_list->property(name).toReal() : 0;
}

void MessageListDriver::setListY(qreal y) {
    if (m_list) m_list->setProperty("contentY", y);
}

void MessageListDriver::showRowAt(int row, int mode) {
    if (m_list) QMetaObject::invokeMethod(m_list, "positionViewAtIndex", Q_ARG(int, row), Q_ARG(int, mode));
}

QQuickItem* MessageListDriver::rowItem(int row) const {
    QQuickItem* item = nullptr;
    if (m_list) QMetaObject::invokeMethod(m_list, "itemAtIndex", Q_RETURN_ARG(QQuickItem*, item), Q_ARG(int, row));
    return item;
}

QQuickItem* MessageListDriver::itemAt(qreal x, qreal y) const {
    QQuickItem* item = nullptr;
    if (m_list) QMetaObject::invokeMethod(m_list, "itemAt", Q_RETURN_ARG(QQuickItem*, item), Q_ARG(qreal, x), Q_ARG(qreal, y));
    return item;
}

QString MessageListDriver::topMessageId() const {
    int row = -1;
    if (m_list) {
        QMetaObject::invokeMethod(m_list, "indexAt", Q_RETURN_ARG(int, row), Q_ARG(qreal, kTopProbeX),
                                  Q_ARG(qreal, listValue("contentY") + topMargin() + kProbeGap));
    }
    const QQuickItem* item = row >= 0 ? rowItem(row) : nullptr;
    return item ? item->property("msgId").toString() : QString();
}

void MessageListDriver::syncContentY() {
    setContentY(listValue("contentY"));
    emit distanceChanged();
    const qreal viewportY = std::floor(contentY() / kViewportStep) * kViewportStep;
    if (viewportY == m_viewportY) return;
    m_viewportY = viewportY;
    emit viewportYChanged();
    refreshIdleDate();
    if (!moving() && scrollIdle()) m_anchorTimer.start();
}

void MessageListDriver::syncOriginY() {
    setOriginY(listValue("originY"));
    emit distanceChanged();
}

void MessageListDriver::syncContentHeight() {
    setContentHeight(listValue("contentHeight"));
    emit distanceChanged();
}

void MessageListDriver::syncMargins() {
    setTopMargin(listValue("topMargin"));
    setBottomMargin(listValue("bottomMargin"));
    emit distanceChanged();
}

void MessageListDriver::syncHeight() {
    setViewHeight(listValue("height"));
    emit distanceChanged();
}

void MessageListDriver::syncCount() {
    setCount(m_list->property("count").toInt());
}

void MessageListDriver::syncFlicking() {
    setFlicking(m_list->property("flicking").toBool());
}

void MessageListDriver::syncAtBeginning() {
    setAtYBeginning(m_list->property("atYBeginning").toBool());
}

void MessageListDriver::defer(Step step, int row) {
    const int ticket = ++m_tickets[step];
    QMetaObject::invokeMethod(this, [this, step, row, ticket]() {
        if (ticket == m_tickets[step]) run(step, row);
    }, Qt::QueuedConnection);
}

void MessageListDriver::run(Step step, int row) {
    switch (step) {
    case FollowEnd: scrollToEnd(); break;
    case StickyFollow: if (stickToBottom()) scrollToEnd(); break;
    case MarkerRow:
    case OpenRow:
    case ResetRow:
    case PrependRow: showRowAt(row, kAtTop); break;
    case SettleRow: placeRow(row); break;
    case EndReset: endReset(); break;
    case FoundRow: m_reveal.start(ChatRevealFlow::Found, m_requestedMsgId); break;
    case StepCount: break;
    }
}

void MessageListDriver::scrollToEnd() {
    if (!m_list) return;
    beginAutoScroll();
    QMetaObject::invokeMethod(m_list, "positionViewAtEnd");
    setListY(endTargetY(listValue("contentY")));
    endAutoScroll();
}

void MessageListDriver::jumpToBottom() {
    scrollToEnd();
    clearNewBelow();
}

void MessageListDriver::keepEnd() {
    if (stickToBottom() || distanceToEnd() < kNearEnd) defer(FollowEnd);
}

void MessageListDriver::scrollBy(qreal delta) {
    if (count() <= 0) return;
    const qreal y = scrolledY(delta);
    setListY(y);
    noteUserScroll(y);
    if (delta < 0 && y <= originY() + m_lineStep * kOlderSteps && m_client) m_client->loadOlderMessages();
}

void MessageListDriver::scrollPage(int direction) {
    scrollBy(direction * std::max(m_lineStep * kPageSteps, viewHeight() * kPageShare));
}

void MessageListDriver::scrollEnded() {
    refreshIdleDate();
    m_anchorTimer.start();
}

void MessageListDriver::leaveConversation(const QString& draft, MessageSelection* selection,
                                          ChatSuggestController* suggestions, DraftAttachmentModel* attachments) {
    if (!m_client) return;
    m_openRow = m_client->chatController()->switchConversation(m_draftConvId, draft, selection, suggestions, attachments);
}

int MessageListDriver::pressKey(int key, int modifiers, const QString& text, bool composerShown, bool chatFocused) {
    constexpr int kCommandKeys = Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier;
    switch (key) {
    case Qt::Key_Up: scrollBy(-m_lineStep); return Handled;
    case Qt::Key_Down: scrollBy(m_lineStep); return Handled;
    case Qt::Key_PageUp: scrollPage(-1); return Handled;
    case Qt::Key_PageDown: scrollPage(1); return Handled;
    case Qt::Key_Home: scrollBy(-(contentHeight() + viewHeight())); return Handled;
    case Qt::Key_End: jumpToBottom(); return Handled;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (composerShown) return ToComposer;
        break;
    case Qt::Key_Left:
        if (modifiers == Qt::NoModifier && !chatFocused) return ToSidebar;
        break;
    case Qt::Key_Escape:
        if (!chatFocused) return Escape;
        break;
    default: break;
    }
    const bool types = !text.isEmpty() && text.at(0) >= QLatin1Char(' ') && (modifiers & kCommandKeys) == 0;
    return composerShown && types ? TypeInComposer : Ignored;
}

QString MessageListDriver::pickedAt(qreal x, qreal y, int modifiers) const {
    const bool ranged = (modifiers & Qt::ShiftModifier) != 0;
    if (!ranged && (modifiers & Qt::ControlModifier) == 0) return {};
    const QQuickItem* row = itemAt(x, y + contentY());
    if (!row || (ranged && row->property("selectingText").toBool())) return {};
    return row->property("msgId").toString();
}

void MessageListDriver::jumpToMessage(const QString& msgId, const QString& cliMsgId, int after) {
    m_reveal.start(ChatRevealFlow::Jump, msgId, cliMsgId, after);
}

void MessageListDriver::showHit(const QString& msgId) {
    if (!msgId.isEmpty()) m_reveal.start(ChatRevealFlow::Search, msgId);
}

void MessageListDriver::showReply(int direction) {
    if (m_client) m_reveal.showReply(m_client->stepReplyTarget(direction), direction);
}

void MessageListDriver::showNextReaction() {
    m_reveal.beginReactionWalk();
}

void MessageListDriver::revealReaction(int kind, const QString& msgId) {
    if (msgId.isEmpty()) return;
    m_reveal.start(kind, msgId);
    m_client->reactionBoard()->markSeen(msgId);
}

void MessageListDriver::showRow(int row, const QString& msgId) {
    const bool valid = row >= 0 && row < count();
    beginReveal(valid ? row : -1);
    if (valid) {
        if (!rowItem(row)) showRowAt(row, kAtCenter);
        placeRow(row);
    }
    flash(msgId);
}

void MessageListDriver::placeRow(int row) {
    if (const QQuickItem* item = rowItem(row)) setListY(revealContentY(item->y(), item->height(), m_revealTop));
}

void MessageListDriver::flash(const QString& msgId) {
    setFlash(QString());
    setFlash(msgId);
    m_flashTimer.start();
}

void MessageListDriver::setFlash(const QString& msgId) {
    if (m_flashMsgId == msgId) return;
    m_flashMsgId = msgId;
    emit flashMsgIdChanged();
}

void MessageListDriver::setFound(const QString& msgId) {
    if (m_foundMsgId == msgId) return;
    m_foundMsgId = msgId;
    emit foundMsgIdChanged();
}

void MessageListDriver::clearFound() {
    setFound(QString());
}

void MessageListDriver::saveAnchor(const QString& convId) {
    if (convId.isEmpty() || !m_client) return;
    if (stickToBottom() || distanceToEnd() < kNearEnd) {
        m_client->setScrollAnchor(convId, QString());
        return;
    }
    const QString top = topMessageId();
    if (!top.isEmpty()) m_client->setScrollAnchor(convId, top);
}

void MessageListDriver::refreshIdleDate() {
    if (scrollIdle() && count() > 0) refreshDate();
}

void MessageListDriver::refreshDate() {
    const auto* words = Platform::TextUtils::s_instance;
    if (!wantsDate(distanceToEnd(), count()) || !m_list || !words) return;
    const qreal viewTop = listValue("contentY") + m_dateTop;
    const QQuickItem* row = itemAt(m_list->width() / 2, viewTop + m_dateHeight + kProbeGap);
    if (!row) return;
    const double ts = row->property("ts").toDouble();
    const QString label = words->dayLabel(ts, Platform::Language::instance().english());
    const bool separatorAtTop = row->property("dateSeparator").toBool() && row->y() >= viewTop - kSeparatorSlack;
    if (showDate(ts, label, separatorAtTop)) m_dateTimer.start();
}

}
