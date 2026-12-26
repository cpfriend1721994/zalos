#include "views/conversation_info_view.h"

#include <QVariantMap>

#include <algorithm>
#include <array>
#include <utility>

#include "models/message_model.h"
#include "network/group_admin.h"
#include "network/reminder_board.h"
#include "network/shared_media.h"
#include "network/zalo_client.h"
#include "platform/text_utils.h"
#include "platform/ui_state.h"

namespace Zalos::Core::Views {

namespace {
constexpr std::array<qint64, 4> kTtlOptions{0, 86400000, 604800000, 1209600000};
}

ConversationInfoView::ConversationInfoView(QObject* parent) : QObject(parent) {
    m_sharedTimer.setSingleShot(true);
    m_sharedTimer.setInterval(kSharedRefreshDelayMs);
    connect(&m_sharedTimer, &QTimer::timeout, this, &ConversationInfoView::refreshShared);
}

Network::ZaloClient* ConversationInfoView::client() const {
    return m_client.data();
}

void ConversationInfoView::setClient(Network::ZaloClient* client) {
    if (m_client || !client) return;
    m_client = client;

    using Network::ZaloClient;
    connect(client, &ZaloClient::conversationFlagsChanged, this, [this]() {
        refreshTtl();
        refreshHide();
    });
    connect(client, &ZaloClient::currentConversationChanged, this, &ConversationInfoView::onCurrentConversationChanged);
    connect(client, &ZaloClient::currentConversationDetailsChanged, this, [this]() {
        refreshMembers();
        refreshGroupDesc();
        if (m_active) prefetchAvatar();
    });
    connect(client, &ZaloClient::fullAvatarChanged, this, &ConversationInfoView::upgradeShownAvatar);
    connect(client, &ZaloClient::groupDescriptionChanged, this, [this](const QString& groupId) {
        if (m_client && groupId == m_client->currentConversationId()) refreshGroupDesc();
    });
    connect(client, &ZaloClient::groupMembersChanged, this, [this](const QString& groupId) {
        if (m_client && groupId == m_client->currentConversationId()) refreshMembers();
    });
    connect(client->sharedMedia(), &Network::SharedMedia::updated, this, [this](const QString& convId) {
        if (m_client && convId == m_client->currentConversationId()) refreshShared();
    });
    connect(client->ui(), &Platform::UiState::conversationInfoSectionRequested,
            this, &ConversationInfoView::consumeSectionRequest);
    connect(client->groupAdmin(), &Network::GroupAdmin::settingsChanged, this, &ConversationInfoView::updateFlags);
    connect(client->groupAdmin(), &Network::GroupAdmin::groupMetaChanged, this, &ConversationInfoView::updateFlags);
    const auto restartSharedTimer = [this]() { m_sharedTimer.start(); };
    connect(client->messageModel(), &Models::MessageModel::rowsInserted, this, restartSharedTimer);
    connect(client->messageModel(), &Models::MessageModel::modelReset, this, restartSharedTimer);
    connect(client->messageModel(), &Models::MessageModel::rowsRemoved, this, restartSharedTimer);

    emit clientChanged();
    m_trackedConvId = client->currentConversationId();
    refreshMembers();
    refreshShared();
    requestServerShared();
    refreshTtl();
    refreshHide();
    refreshGroupDesc();
    consumeSectionRequest();
}

void ConversationInfoView::setActive(bool active) {
    if (m_active == active) return;
    m_active = active;
    emit activeChanged();
    if (!m_active) setDetailSection(QString());
    else prefetchAvatar();
    refreshMembers();
    refreshShared();
    requestServerShared();
}

void ConversationInfoView::setDetailSection(const QString& section) {
    if (m_detailSection == section) return;
    m_detailSection = section;
    emit detailSectionChanged();
}

int ConversationInfoView::ttlIndex() const {
    if (m_ttl <= 0) return 0;
    if (m_ttl < kTtlOptions[2]) return 1;
    if (m_ttl < kTtlOptions[3]) return 2;
    return 3;
}

void ConversationInfoView::setTtlIndex(int index) {
    if (!m_client || index < 0 || index >= int(kTtlOptions.size())) return;
    m_client->setConversationAutoDelete(m_client->currentConversationId(), kTtlOptions[size_t(index)]);
    refreshTtl();
}

void ConversationInfoView::openViewer(const QString& msgId) {
    if (!m_client) return;
    Models::MessageModel* model = m_client->messageModel();
    const int found = model->mediaIndexOf(msgId);
    if (found >= 0) {
        emit viewerRequested(model->mediaItems(), found);
        return;
    }
    const QVariantList items = m_client->sharedMedia()->items(m_client->currentConversationId(),
                                                               QStringLiteral("media"), 60);
    if (!items.isEmpty()) emit viewerRequested(items, std::max(0, m_client->msgIndexIn(items, msgId)));
}

void ConversationInfoView::saveReminder(const QString& reminderId, const QString& title, const QString& dateText,
                                        const QString& timeText, const QString& emoji, int repeat) {
    const QString text = title.trimmed();
    const double ms = Platform::parseReminderMs(dateText, timeText);
    if (!m_client || text.isEmpty() || ms <= 0) return;
    if (reminderId.isEmpty()) m_client->reminderBoard()->create(text, qint64(ms), emoji.trimmed(), repeat);
    else m_client->reminderBoard()->edit(reminderId, text, qint64(ms), emoji.trimmed(), repeat);
}

void ConversationInfoView::openAvatar() {
    if (!m_client) return;
    const QString avatar = m_client->currentConversationAvatar();
    if (avatar.isEmpty()) {
        if (!m_client->currentConversationIsGroup()) m_client->viewProfile(m_client->currentConversationId());
        return;
    }
    const QString full = m_client->fullAvatarOf(m_client->currentConversationId());
    m_shownThumb = full.isEmpty() ? avatar : QString();
    if (full.isEmpty()) prefetchAvatar();
    emit viewerRequested(avatarItems(full.isEmpty() ? avatar : full), 0);
}

QVariantList ConversationInfoView::avatarItems(const QString& url) const {
    return {QVariantMap{{QStringLiteral("url"), url},
                        {QStringLiteral("thumb"), m_client->currentConversationAvatar()},
                        {QStringLiteral("senderName"), m_client->currentConversationName()},
                        {QStringLiteral("isVideo"), false}}};
}

void ConversationInfoView::prefetchAvatar() {
    if (m_client && !m_client->currentConversationAvatar().isEmpty()) m_client->requestFullAvatar(m_client->currentConversationId());
}

void ConversationInfoView::upgradeShownAvatar(const QString& threadId) {
    if (!m_client || m_shownThumb.isEmpty() || threadId != m_client->currentConversationId()) return;
    const QString full = m_client->fullAvatarOf(threadId);
    const QString shown = std::exchange(m_shownThumb, QString());
    if (!full.isEmpty() && full != shown) emit viewerUpgraded(shown, avatarItems(full));
}

void ConversationInfoView::onCurrentConversationChanged() {
    if (!m_client) return;
    refreshTtl();
    refreshHide();
    const QString cid = m_client->currentConversationId();
    const bool switched = cid != m_trackedConvId;
    m_trackedConvId = cid;
    if (switched) {
        m_shownThumb.clear();
        setDetailSection(QString());
        if (m_active) prefetchAvatar();
    }
    refreshShared();
    if (switched) requestServerShared();
}

void ConversationInfoView::refreshMembers() {
    if (!m_client) return;
    if (!m_active || !m_client->currentConversationIsGroup()) {
        m_members.clear();
        m_myRole.clear();
    } else {
        const QString cid = m_client->currentConversationId();
        m_members = m_client->groupMembers(cid);
        m_myRole = m_client->myGroupRole(cid);
    }
    m_memberPreview = m_members.mid(0, kMemberPreviewLimit);
    emit membersChanged();
    updateFlags();
}

void ConversationInfoView::refreshShared() {
    if (!m_client || !m_active) return;
    const QString cid = m_client->currentConversationId();
    const Network::SharedMedia* shared = m_client->sharedMedia();
    m_sharedMedia = shared->items(cid, QStringLiteral("media"), 200);
    m_sharedFiles = shared->items(cid, QStringLiteral("file"), 100);
    m_sharedLinks = shared->items(cid, QStringLiteral("link"), 100);
    emit sharedChanged();
}

void ConversationInfoView::requestServerShared() {
    if (!m_client || !m_active || m_client->currentConversationId().isEmpty()) return;
    m_client->sharedMedia()->fetch(m_client->currentConversationId());
}

void ConversationInfoView::refreshTtl() {
    if (!m_client) return;
    const qint64 ttl = m_client->conversationAutoDelete(m_client->currentConversationId());
    if (m_ttl == ttl) return;
    m_ttl = ttl;
    emit ttlChanged();
}

void ConversationInfoView::refreshHide() {
    if (!m_client) return;
    m_hidden = m_client->isConversationHidden(m_client->currentConversationId());
    m_canHide = m_client->canHideConversation(m_client->currentConversationId());
    updateFlags();
}

void ConversationInfoView::refreshGroupDesc() {
    if (!m_client) return;
    const QString desc = m_client->groupDescription(m_client->currentConversationId());
    if (m_groupDesc == desc) return;
    m_groupDesc = desc;
    emit groupDescChanged();
}

void ConversationInfoView::consumeSectionRequest() {
    if (!m_client) return;
    const QString section = m_client->ui()->takeConversationInfoSection();
    if (!section.isEmpty()) setDetailSection(section);
}

void ConversationInfoView::updateFlags() {
    if (!m_client) return;
    const Flags flags = computeFlags();
    if (flags == m_flags) return;
    m_flags = flags;
    emit flagsChanged();
}

ConversationInfoView::Flags ConversationInfoView::computeFlags() const {
    const QString cid = m_client->currentConversationId();
    const Network::GroupAdmin* admin = m_client->groupAdmin();
    const bool isGroup = m_client->currentConversationIsGroup();
    const bool isCloud = m_client->currentConversationIsCloud();
    const bool isOfficial = m_client->currentConversationIsOfficial();
    const bool isOwner = m_myRole == QLatin1String("owner");

    Flags f;
    f.hasConversation = !cid.isEmpty();
    f.hiddenNow = m_hidden;
    f.showHide = f.hasConversation && !isCloud && (m_hidden || m_canHide);
    f.showManage = isGroup && (isOwner || m_myRole == QLatin1String("admin"));
    f.showAdd = m_client->currentConversationCanCreateGroup() && admin->canAddMembers(cid);
    f.showDisband = isGroup && isOwner;
    f.showLeave = isGroup;
    f.showDeleteHistory = f.hasConversation && !isCloud;
    f.showBlockReport = f.hasConversation && !isGroup && !isCloud && !isOfficial;
    f.canRename = f.hasConversation && !isCloud && !isOfficial && (!isGroup || admin->canEditInfo(cid))
                  && !m_client->currentConversationIsDeleted();
    f.isCommunity = isGroup && admin->isCommunityFor(cid);
    f.actionCount = 2 + int(f.showHide) + int(f.showManage) + int(f.showAdd) + int(f.showDeleteHistory)
                    + (f.showBlockReport ? 2 : 0) + int(f.showDisband) + int(f.showLeave);
    const int rows = std::max(1, (f.actionCount + 2) / 3);
    f.actionColumns = std::max(1, (f.actionCount + rows - 1) / rows);
    return f;
}

}
