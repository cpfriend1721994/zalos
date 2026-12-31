#include "ui_state.h"

#include <algorithm>
#include <utility>

namespace Zalos::Core::Platform {

UiState::UiState(QObject* parent) : QObject(parent), m_confirm(new ConfirmService(this)) {}

void UiState::addOverlay(Overlay overlay) { m_overlays.push_back(std::move(overlay)); }

bool UiState::anyModalOpen() const {
    return std::any_of(m_overlays.cbegin(), m_overlays.cend(), [](const Overlay& overlay) { return overlay.isOpen(); });
}

void UiState::closeTopModal() {
    const auto top = std::find_if(m_overlays.cbegin(), m_overlays.cend(),
                                  [](const Overlay& overlay) { return overlay.close && overlay.isOpen(); });
    if (top != m_overlays.cend()) top->close();
}

void UiState::setShowShortcutsHelp(bool show) {
    if (m_showShortcutsHelp == show) return;
    m_showShortcutsHelp = show;
    emit shortcutsHelpChanged();
}

void UiState::setShowSettingsModal(bool show) {
    if (m_showSettingsModal == show) return;
    m_showSettingsModal = show;
    emit settingsModalChanged();
}

void UiState::showSettings(const QString& target) {
    m_settingsInitialTab = target.isEmpty() ? QStringLiteral("appearance") : target.section(QLatin1Char(':'), 0, 0);
    m_settingsInitialSection = target.section(QLatin1Char(':'), 1, 1);
    m_showSettingsModal = true;
    setShowUserProfileModal(false);
    setShowMyDocsProfileModal(false);
    emit settingsModalChanged();
}

void UiState::closeSettings() { setShowSettingsModal(false); }

void UiState::setShowUserProfileModal(bool show) {
    if (m_showUserProfileModal == show) return;
    m_showUserProfileModal = show;
    emit userProfileModalChanged();
}

void UiState::setShowMyDocsProfileModal(bool show) {
    if (m_showMyDocsProfileModal == show) return;
    m_showMyDocsProfileModal = show;
    emit myDocsProfileModalChanged();
}

void UiState::setShowAddFriendModal(bool show) {
    if (m_showAddFriendModal == show) return;
    m_showAddFriendModal = show;
    emit addFriendModalChanged();
}

void UiState::openAddFriend() {
    setShowCreateGroupModal(false);
    setShowAddFriendModal(true);
}

void UiState::closeAddFriend() { setShowAddFriendModal(false); }

void UiState::setShowCreateGroupModal(bool show) {
    if (m_showCreateGroupModal == show) return;
    m_showCreateGroupModal = show;
    emit createGroupModalChanged();
}

void UiState::openCreateGroup() {
    setShowAddFriendModal(false);
    m_addMembersGroupId.clear();
    setShowCreateGroupModal(true);
    emit createGroupModalChanged();
}

void UiState::openAddMembers(const QString& groupId) {
    if (groupId.isEmpty()) return;
    setShowAddFriendModal(false);
    m_addMembersGroupId = groupId;
    setShowCreateGroupModal(true);
    emit createGroupModalChanged();
}

void UiState::closeCreateGroup() {
    m_addMembersGroupId.clear();
    setShowCreateGroupModal(false);
}

void UiState::setShowConversationInfo(bool show) {
    if (m_showConversationInfo == show) return;
    m_showConversationInfo = show;
    if (!show && !m_pendingInfoSection.isEmpty()) {
        m_pendingInfoSection.clear();
        emit conversationInfoSectionRequested();
    }
    emit conversationInfoChanged();
}

void UiState::toggleConversationInfo() { setShowConversationInfo(!m_showConversationInfo); }

void UiState::openConversationInfoSection(const QString& section) {
    m_pendingInfoSection = section;
    emit conversationInfoSectionRequested();
    setShowConversationInfo(true);
}

QString UiState::takeConversationInfoSection() {
    if (m_pendingInfoSection.isEmpty()) return {};
    const QString section = std::exchange(m_pendingInfoSection, QString());
    emit conversationInfoSectionRequested();
    return section;
}

void UiState::setShowForwardModal(bool show) {
    if (m_showForwardModal == show) return;
    m_showForwardModal = show;
    emit forwardModalChanged();
}

void UiState::openForward(ForwardRequest request) {
    m_forward = std::move(request);
    m_showForwardModal = true;
    emit forwardModalChanged();
}

void UiState::closeForwardModal() {
    m_showForwardModal = false;
    m_forward = ForwardRequest{QStringLiteral("message"), {}, {}, {}, {}};
    emit forwardModalChanged();
}

void UiState::setShowCreatePollModal(bool show) {
    if (m_showCreatePollModal == show) return;
    m_showCreatePollModal = show;
    emit createPollModalChanged();
}

void UiState::openCreatePollModal() { setShowCreatePollModal(true); }

void UiState::closeCreatePollModal() { setShowCreatePollModal(false); }

void UiState::setShowBusinessToolsModal(bool show) {
    if (m_showBusinessToolsModal == show) return;
    m_showBusinessToolsModal = show;
    emit businessToolsModalChanged();
}

void UiState::closeBusinessTools() { setShowBusinessToolsModal(false); }

void UiState::openBankAccounts(const QString& prefillText) {
    m_bankPrefillText = prefillText;
    m_showBankAccountsModal = true;
    emit bankAccountsModalChanged();
}

void UiState::closeBankAccounts() {
    if (!m_showBankAccountsModal && m_bankPrefillText.isEmpty()) return;
    m_showBankAccountsModal = false;
    m_bankPrefillText.clear();
    emit bankAccountsModalChanged();
}

void UiState::openGroupCallPicker(const QString& groupId, bool inviting) {
    if (groupId.isEmpty() || (m_groupCallPickerId == groupId && m_groupCallInviting == inviting)) return;
    m_groupCallPickerId = groupId;
    m_groupCallInviting = inviting;
    emit groupCallPickerChanged();
}

void UiState::setLabelMembers(int labelId) {
    if (labelId <= 0 || m_labelMembersId == labelId) return;
    m_labelMembersId = labelId;
    emit labelMembersChanged();
}

void UiState::closeLabelMembers() {
    if (m_labelMembersId == 0) return;
    m_labelMembersId = 0;
    emit labelMembersChanged();
}

void UiState::closeGroupCallPicker() {
    if (m_groupCallPickerId.isEmpty()) return;
    m_groupCallPickerId.clear();
    m_groupCallInviting = false;
    emit groupCallPickerChanged();
}

void UiState::reset() {
    m_confirm->dismiss();
    setShowSettingsModal(false);
    setShowUserProfileModal(false);
    setShowMyDocsProfileModal(false);
    closeGroupCallPicker();
    m_forward.sourceMsgIds.clear();
}

}
