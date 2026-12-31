#include "views/chat_scroll_views.h"

#include <algorithm>

namespace Zalos::Core::Views {

namespace {

constexpr qreal kEndSlack = 2.0;
constexpr qreal kFollowNear = 48.0;
constexpr qreal kScrollSlack = 0.5;
constexpr qreal kOlderViewports = 1.5;
constexpr int kRevealSettles = 2;
constexpr qreal kDateHiddenNear = 48.0;
constexpr qint64 kOpenSettleMs = 1000;

}

ChatScrollPolicy::ChatScrollPolicy(QObject* parent) : QObject(parent) {}

qreal ChatScrollPolicy::endY() const {
    return m_originY + m_contentHeight + m_bottomMargin - m_viewHeight;
}

qreal ChatScrollPolicy::scrollMaxY() const {
    return m_originY + std::max(0.0, m_contentHeight + m_bottomMargin - m_viewHeight);
}

qreal ChatScrollPolicy::distanceToEnd() const {
    return std::max(0.0, endY() - m_contentY);
}

qreal ChatScrollPolicy::minRevealY() const {
    return m_originY - m_topMargin;
}

qreal ChatScrollPolicy::maxRevealY() const {
    return std::max(minRevealY(), endY());
}

void ChatScrollPolicy::setStick(bool value) {
    m_detachedByMove = false;
    if (value == m_stickToBottom) return;
    m_stickToBottom = value;
    emit stickToBottomChanged();
}

void ChatScrollPolicy::setNewBelow(int value) {
    if (value == m_newBelow) return;
    m_newBelow = value;
    emit newBelowChanged();
}

void ChatScrollPolicy::setDateShown(bool value) {
    if (value == m_dateShown) return;
    m_dateShown = value;
    emit dateShownChanged();
}

void ChatScrollPolicy::checkAtEnd() {
    if (distanceToEnd() <= kEndSlack) setNewBelow(0);
}

void ChatScrollPolicy::settleReveal() {
    if (m_revealSettles <= 0 || m_moving) return;
    --m_revealSettles;
    emit revealSettleRequested(m_revealRow);
}

void ChatScrollPolicy::cancelReveal() {
    m_revealSettles = 0;
}

void ChatScrollPolicy::setContentY(qreal value) {
    if (value == m_contentY) return;
    const qreal previous = m_contentY;
    m_contentY = value;
    const bool scrolledUp = value < previous - kScrollSlack;
    if (scrolledUp) m_olderAsked = false;
    checkAtEnd();
    if (m_autoScrolling || m_resetting || m_count == 0 || m_viewHeight <= 0) return;

    const qreal distance = distanceToEnd();
    if (distance <= kEndSlack) m_endReached = true;
    if (scrolledUp && distance > kEndSlack && m_endReached) {
        const bool wasStuck = m_stickToBottom || m_detachedByMove;
        setStick(false);
        m_detachedByMove = wasStuck;
    } else if (distance <= kEndSlack || (value > previous + kScrollSlack && distance < kFollowNear)) {
        setStick(true);
    }
    if (scrolledUp && (value - m_originY) < m_viewHeight * kOlderViewports) requestOlder();
}

void ChatScrollPolicy::setContentHeight(qreal value) {
    if (value == m_contentHeight) return;
    m_contentHeight = value;
    checkAtEnd();
    if (m_detachedByMove && distanceToEnd() <= kEndSlack) setStick(true);
    if (m_stickToBottom && !m_moving) emit followEndRequested(true);
    settleReveal();
}

void ChatScrollPolicy::setViewHeight(qreal value) {
    if (value == m_viewHeight) return;
    m_viewHeight = value;
    checkAtEnd();
    if (m_stickToBottom || distanceToEnd() < kFollowNear) emit followEndRequested(false);
}

void ChatScrollPolicy::setCount(int value) {
    if (value == m_count) return;
    m_count = value;
    checkAtEnd();
    if (m_stickToBottom) emit followEndRequested(true);
}

void ChatScrollPolicy::setMoving(bool value) {
    if (value == m_moving) return;
    m_moving = value;
    if (value) cancelReveal();
}

void ChatScrollPolicy::setFlicking(bool value) {
    if (value == m_flicking) return;
    m_flicking = value;
    if (value) cancelReveal();
}

void ChatScrollPolicy::setAtYBeginning(bool value) {
    if (value == m_atYBeginning) return;
    m_atYBeginning = value;
    if (value && !m_olderAsked) requestOlder();
}

bool ChatScrollPolicy::wantsOlder() const {
    return m_count > 0 && !m_stickToBottom && !m_loadingHistory && !m_historyExhausted;
}

void ChatScrollPolicy::requestOlder() {
    if (m_olderQueued || !wantsOlder()) return;
    m_olderQueued = true;
    QMetaObject::invokeMethod(this, [this]() {
        m_olderQueued = false;
        if (!wantsOlder()) return;
        m_olderAsked = true;
        emit loadOlderRequested();
    }, Qt::QueuedConnection);
}

void ChatScrollPolicy::beginAutoScroll() {
    cancelReveal();
    m_autoScrolling = true;
}

void ChatScrollPolicy::endAutoScroll() {
    m_autoScrolling = false;
    setStick(true);
    m_endReached = m_viewHeight > 0;
}

bool ChatScrollPolicy::scrollIdle() const {
    return !m_autoScrolling && !m_resetting;
}

qreal ChatScrollPolicy::endTargetY(qreal current) const {
    return std::max(current, endY());
}

qreal ChatScrollPolicy::scrolledY(qreal delta) const {
    return std::max(m_originY, std::min(scrollMaxY(), m_contentY + delta));
}

void ChatScrollPolicy::noteUserScroll(qreal y) {
    cancelReveal();
    setStick((scrollMaxY() - y) < kFollowNear);
}

void ChatScrollPolicy::beginConversation(bool stick) {
    cancelReveal();
    m_endReached = false;
    m_olderAsked = false;
    setNewBelow(0);
    setStick(stick);
}

void ChatScrollPolicy::openConversation(int scrollRow) {
    const bool stick = scrollRow < 0;
    m_opened.start();
    beginConversation(stick);
    if (stick) emit followEndRequested(true);
    m_dateTs = -1;
    hideDate();
    emit dateRefreshRequested();
    if (!stick) emit rowScrollRequested(scrollRow);
}

bool ChatScrollPolicy::settled() const {
    return !m_opened.isValid() || m_opened.hasExpired(kOpenSettleMs - 1);
}

bool ChatScrollPolicy::wantsDate(qreal distance, int rows) {
    if (distance > kDateHiddenNear && rows > 0) return true;
    hideDate();
    return false;
}

bool ChatScrollPolicy::showDate(double ts, const QString& label, bool separatorAtTop) {
    if (ts != m_dateTs) {
        if (label.isEmpty()) return false;
        m_dateTs = ts;
        if (label != m_dateLabel) {
            m_dateLabel = label;
            emit dateLabelChanged();
        }
    }
    setDateShown(!separatorAtTop);
    return true;
}

void ChatScrollPolicy::hideDate() {
    setDateShown(false);
}

void ChatScrollPolicy::beginReveal(int row) {
    setStick(false);
    m_revealRow = row;
    m_revealSettles = row >= 0 ? kRevealSettles : 0;
}

qreal ChatScrollPolicy::revealContentY(qreal itemY, qreal itemHeight, qreal overlayTop) const {
    const qreal visibleHeight = std::max(0.0, m_viewHeight - overlayTop - m_bottomMargin);
    const qreal offset = std::min(std::max(0.0, (visibleHeight - itemHeight) / 2), visibleHeight / 3);
    return std::max(minRevealY(), std::min(maxRevealY(), itemY - overlayTop - offset));
}

int ChatScrollPolicy::markerScrollRow(int row) {
    if (row < 0) return -1;
    setStick(false);
    return row;
}

void ChatScrollPolicy::noteIncoming(int added) {
    if (added > 0 && !m_stickToBottom) setNewBelow(m_newBelow + added);
}

void ChatScrollPolicy::clearNewBelow() {
    setNewBelow(0);
}

void ChatScrollPolicy::beginReset(const QString& topMsgId) {
    m_resetAnchor = topMsgId;
    m_resetting = true;
}

void ChatScrollPolicy::endReset() {
    m_resetting = false;
}

int ChatScrollPolicy::rowAfterReset(int anchorRow) const {
    return m_stickToBottom ? -1 : anchorRow;
}

int ChatScrollPolicy::rowAfterPrepend(int added, qreal headerHeight) const {
    const bool firstRowInView = m_contentY - m_originY <= headerHeight;
    return !m_stickToBottom && !m_resetting && firstRowInView ? added : -1;
}

ChatRevealFlow::ChatRevealFlow(QObject* parent) : QObject(parent) {}

void ChatRevealFlow::start(int kind, const QString& msgId, const QString& cliMsgId, int after) {
    m_kind = kind;
    m_msgId = msgId;
    m_cliMsgId = cliMsgId;
    m_after = after;
    emit requested(msgId);
}

void ChatRevealFlow::beginReactionWalk() {
    m_reactionBudget = kReactionSkips;
    emit nextReactionNeeded();
}

void ChatRevealFlow::showReply(const QString& msgId, int direction) {
    if (msgId.isEmpty()) {
        if (direction > 0) emit endRequested();
        return;
    }
    const int row = m_model ? m_model->rowOfMessage(msgId) : -1;
    if (row >= 0) emit shown(row, msgId, None, Stay);
}

void ChatRevealFlow::setModel(Models::MessageModel* model) {
    if (m_model == model) return;
    m_model = model;
    emit modelChanged();
}

void ChatRevealFlow::finish(const QString& msgId) {
    const int row = m_model ? m_model->rowOfMessage(msgId) : -1;
    resolve(msgId, row, row >= 0 ? m_model->messageIdAt(row) : QString());
}

void ChatRevealFlow::resolve(const QString& msgId, int row, const QString& rowMsgId) {
    if (m_kind == None || msgId != m_msgId) return;
    if (row < 0 && m_kind == Jump && !m_cliMsgId.isEmpty()) {
        m_msgId = std::exchange(m_cliMsgId, QString());
        emit requested(m_msgId);
        return;
    }
    const int kind = std::exchange(m_kind, int(None));
    if (row >= 0) {
        emit shown(row, rowMsgId.isEmpty() ? msgId : rowMsgId, kind, kind == Jump ? m_after : int(Stay));
    } else if (kind == Jump) {
        emit missing();
    } else if (kind == Reaction && m_reactionBudget > 0) {
        --m_reactionBudget;
        emit nextReactionNeeded();
    }
}

}
