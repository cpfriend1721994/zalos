#include "views/poll_texts.h"

#include "platform/language.h"

namespace Zalos::Core::Views {

using Models::PollView;
using Platform::L;

PollTexts::PollTexts(QObject* parent) : QObject(parent) {
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &PollTexts::changed);
}

void PollTexts::setPoll(PollView* poll) {
    if (m_poll == poll) return;
    if (m_poll) disconnect(m_poll, nullptr, this, nullptr);
    m_poll = poll;
    if (m_poll) connect(m_poll, &PollView::changed, this, &PollTexts::changed);
    emit changed();
}

bool PollTexts::locked(const char* reason) const {
    return m_poll && m_poll->loaded() && m_poll->lockReason() == QLatin1String(reason);
}

QString PollTexts::cardSettings() const {
    if (!m_poll || !m_poll->loaded()) return {};
    return Platform::Language::instance().english() ? m_poll->settingsCardEn() : m_poll->settingsCardVi();
}

QString PollTexts::fullSettings() const {
    if (!m_poll) return {};
    return Platform::Language::instance().english() ? m_poll->settingsFullEn() : m_poll->settingsFullVi();
}

QString PollTexts::voters() const {
    if (!m_poll || !m_poll->loaded() || m_poll->voterCount() <= 0) return {};
    const QString text = L("%1 người bình chọn", "%1 voters").arg(m_poll->voterCount());
    return m_poll->canViewVoters() ? text + QStringLiteral("  ›") : text;
}

QString PollTexts::badge() const {
    if (locked("closed")) return L("Đã đóng", "Closed");
    return locked("expired") ? L("Đã hết hạn", "Ended") : QString();
}

QString PollTexts::lockText() const {
    if (locked("closed")) return L("Bình chọn đã khóa", "Poll closed");
    return locked("expired") ? L("Bình chọn đã hết hạn", "Poll ended") : QString();
}

QString PollTexts::reason() const {
    if (locked("after_vote")) return L("Không thể thay đổi bình chọn", "You can't change your vote");
    if (!m_poll || !m_poll->isHideVotePreview() || m_poll->joined() || !badge().isEmpty()) return {};
    return L("Bạn chỉ thấy kết quả sau khi bình chọn và không thể thay đổi lựa chọn.",
             "You'll see the results after voting, and you can't change your vote.");
}

QString PollTexts::actionText() const {
    const QString action = m_poll && m_poll->loaded() ? m_poll->action() : QString();
    if (action == QLatin1String("change")) return L("Đổi lựa chọn", "Change vote");
    return action == QLatin1String("view") ? L("Xem lựa chọn", "View options") : L("Bình chọn", "Vote");
}

}
