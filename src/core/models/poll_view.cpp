#include "models/poll_view.h"

#include <array>

namespace Zalos::Core::Models {

namespace {

template <typename T>
qsizetype listCount(QQmlListProperty<T>* property) {
    return static_cast<QList<T*>*>(property->data)->size();
}

template <typename T>
T* listAt(QQmlListProperty<T>* property, qsizetype index) {
    return static_cast<QList<T*>*>(property->data)->at(index);
}

template <typename T>
void resizeObjects(QList<T*>& items, QObject* parent, qsizetype count) {
    while (items.size() > count) items.takeLast()->deleteLater();
    while (items.size() < count) items.append(new T(parent));
}

}

PollVoterView::PollVoterView(QObject* parent) : QObject(parent) {}

void PollVoterView::apply(const QVariantMap& map) {
    m_uid = map.value(QStringLiteral("uid")).toString();
    m_name = map.value(QStringLiteral("name")).toString();
    m_avatar = map.value(QStringLiteral("avatar")).toString();
    m_isMe = map.value(QStringLiteral("isMe")).toBool();
    emit changed();
}

PollOptionView::PollOptionView(QObject* parent) : QObject(parent) {}

void PollOptionView::apply(const QVariantMap& map) {
    m_optionId = map.value(QStringLiteral("option_id")).toLongLong();
    m_content = map.value(QStringLiteral("content")).toString();
    m_votes = map.value(QStringLiteral("votes")).toInt();
    m_voted = map.value(QStringLiteral("voted")).toBool();
    m_weight = map.value(QStringLiteral("weight")).toDouble();
    m_percent = map.value(QStringLiteral("percent")).toInt();
    const QVariantList voters = map.value(QStringLiteral("voters")).toList();
    resizeObjects(m_voters, this, voters.size());
    for (qsizetype i = 0; i < voters.size(); ++i) m_voters[i]->apply(voters.at(i).toMap());
    m_preview = map.value(QStringLiteral("preview")).toList();
    emit changed();
}

QQmlListProperty<PollVoterView> PollOptionView::voters() {
    return QQmlListProperty<PollVoterView>(this, &m_voters, &listCount<PollVoterView>, &listAt<PollVoterView>);
}

PollView::PollView(QObject* parent) : QObject(parent) {}

void PollView::apply(qint64 pollId, const QVariantMap& map) {
    m_pollId = pollId;
    m_loaded = map.value(QStringLiteral("loaded")).toBool();
    m_question = map.value(QStringLiteral("question")).toString();
    m_closed = map.value(QStringLiteral("closed")).toBool();
    m_joined = map.value(QStringLiteral("joined")).toBool();
    m_expired = map.value(QStringLiteral("expired")).toBool();
    m_expiredTime = map.value(QStringLiteral("expired_time")).toLongLong();
    m_createdTime = map.value(QStringLiteral("created_time")).toLongLong();
    m_creatorName = map.value(QStringLiteral("creator_name")).toString();
    m_creatorIsMe = map.value(QStringLiteral("creator_is_me")).toBool();
    m_allowMultiChoices = map.value(QStringLiteral("allow_multi_choices")).toBool();
    m_allowAddNewOption = map.value(QStringLiteral("allow_add_new_option")).toBool();
    m_isAnonymous = map.value(QStringLiteral("is_anonymous")).toBool();
    m_isHideVotePreview = map.value(QStringLiteral("is_hide_vote_preview")).toBool();
    m_voterCount = map.value(QStringLiteral("voter_count")).toInt();
    m_hideResults = map.value(QStringLiteral("hide_results")).toBool();
    m_canVote = map.value(QStringLiteral("can_vote")).toBool();
    m_canAddOption = map.value(QStringLiteral("can_add_option")).toBool();
    m_canManage = map.value(QStringLiteral("can_manage")).toBool();
    m_canViewVoters = map.value(QStringLiteral("can_view_voters")).toBool();
    m_lockReason = map.value(QStringLiteral("lock_reason")).toString();
    m_action = map.value(QStringLiteral("action")).toString();
    m_settingsCardVi = map.value(QStringLiteral("settings_card_vi")).toString();
    m_settingsCardEn = map.value(QStringLiteral("settings_card_en")).toString();
    m_settingsFullVi = map.value(QStringLiteral("settings_full_vi")).toString();
    m_settingsFullEn = map.value(QStringLiteral("settings_full_en")).toString();
    const QVariantList options = map.value(QStringLiteral("options")).toList();
    resizeObjects(m_options, this, options.size());
    for (qsizetype i = 0; i < options.size(); ++i) m_options[i]->apply(options.at(i).toMap());
    emit changed();
}

QQmlListProperty<PollOptionView> PollView::options() {
    return QQmlListProperty<PollOptionView>(this, &m_options, &listCount<PollOptionView>, &listAt<PollOptionView>);
}

}

namespace Zalos::Core::Models {

QVariantList PollView::voterRows(bool english) const {
    QVariantList rows;
    if (!m_canViewVoters) return rows;
    const QString noVotes = english ? QStringLiteral("No votes yet") : QStringLiteral("Chưa có ai chọn");
    for (const PollOptionView* option : m_options) {
        rows.append(QVariantMap{{QStringLiteral("kind"), QStringLiteral("header")}, {QStringLiteral("label"), option->content()},
                                {QStringLiteral("avatar"), QString()}, {QStringLiteral("isMe"), false},
                                {QStringLiteral("votes"), option->votes()}, {QStringLiteral("percent"), option->percent()},
                                {QStringLiteral("weight"), option->weight()}});
        if (option->voterList().isEmpty()) {
            rows.append(QVariantMap{{QStringLiteral("kind"), QStringLiteral("empty")}, {QStringLiteral("label"), noVotes},
                                    {QStringLiteral("avatar"), QString()}, {QStringLiteral("isMe"), false},
                                    {QStringLiteral("votes"), 0}, {QStringLiteral("percent"), 0}, {QStringLiteral("weight"), 0}});
            continue;
        }
        for (const PollVoterView* voter : option->voterList()) {
            rows.append(QVariantMap{{QStringLiteral("kind"), QStringLiteral("voter")}, {QStringLiteral("label"), voter->name()},
                                    {QStringLiteral("avatar"), voter->avatar()}, {QStringLiteral("isMe"), voter->isMe()},
                                    {QStringLiteral("votes"), 0}, {QStringLiteral("percent"), 0}, {QStringLiteral("weight"), 0}});
        }
    }
    return rows;
}

}

namespace Zalos::Core::Models {

namespace {

const QStringList& voterRowKeys() {
    static const QStringList keys{QStringLiteral("kind"), QStringLiteral("label"), QStringLiteral("avatar"),
                                  QStringLiteral("isMe"), QStringLiteral("votes"), QStringLiteral("percent"),
                                  QStringLiteral("weight")};
    return keys;
}

}

PollVoterRowModel::PollVoterRowModel(QObject* parent) : QAbstractListModel(parent) {}

int PollVoterRowModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant PollVoterRowModel::data(const QModelIndex& index, int role) const {
    const int column = role - Qt::UserRole;
    if (!index.isValid() || index.row() >= m_rows.size() || column < 0 || column >= voterRowKeys().size()) return {};
    return m_rows.at(index.row()).toMap().value(voterRowKeys().at(column));
}

QHash<int, QByteArray> PollVoterRowModel::roleNames() const {
    QHash<int, QByteArray> names;
    const QStringList& keys = voterRowKeys();
    for (qsizetype i = 0; i < keys.size(); ++i) names.insert(Qt::UserRole + static_cast<int>(i), keys.at(i).toUtf8());
    return names;
}

void PollVoterRowModel::setRows(const QVariantList& rows) {
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

PollVoteDraft::PollVoteDraft(QObject* parent) : QObject(parent), m_voters(new PollVoterRowModel(this)) {}

void PollVoteDraft::setPoll(PollView* view) {
    if (m_poll.data() == view) return;
    if (m_poll.data()) QObject::disconnect(m_pollConnection);
    m_poll = view;
    m_dirty = false;
    m_selected.clear();
    m_selectedSet.clear();
    m_addedTexts.clear();
    m_addedVotes.clear();
    if (view) m_pollConnection = connect(view, &PollView::changed, this, &PollVoteDraft::onPollChanged);
    syncFromPoll();
    notifyChanged();
}

bool PollVoteDraft::hasChange() const {
    return !m_addedTexts.isEmpty() || !sameAsSaved();
}

bool PollVoteDraft::isSelected(qint64 optionId) const {
    return m_selectedSet.contains(optionId);
}

bool PollVoteDraft::isAddedVoted(int index) const {
    return index >= 0 && index < m_addedVotes.size() && m_addedVotes.at(index);
}

void PollVoteDraft::toggle(qint64 optionId) {
    if (optionId <= 0 || !canVote()) return;
    if (multiChoice()) {
        if (m_selectedSet.remove(optionId)) {
            m_selected.removeAll(optionId);
        } else {
            m_selectedSet.insert(optionId);
            m_selected.append(optionId);
        }
    } else {
        const bool wasSelected = m_selectedSet.contains(optionId);
        m_selected.clear();
        m_selectedSet.clear();
        if (!wasSelected) {
            m_selected.append(optionId);
            m_selectedSet.insert(optionId);
        }
        clearAddedVotes();
    }
    m_dirty = true;
    notifyChanged();
}

void PollVoteDraft::toggleAdded(int index) {
    if (index < 0 || index >= m_addedVotes.size()) return;
    const bool multi = multiChoice();
    for (qsizetype i = 0; i < m_addedVotes.size(); ++i) {
        m_addedVotes[i] = i == index ? !m_addedVotes.at(i) : (multi && m_addedVotes.at(i));
    }
    if (!multi && m_addedVotes.at(index)) {
        m_selected.clear();
        m_selectedSet.clear();
    }
    m_dirty = true;
    notifyChanged();
}

bool PollVoteDraft::isDuplicateOption(const QString& text) const {
    const QString value = text.trimmed();
    if (value.isEmpty()) return false;
    const QString key = value.toLower();
    if (m_poll.data()) {
        for (const PollOptionView* option : m_poll->optionList()) {
            if (option->content().trimmed().toLower() == key) return true;
        }
    }
    for (const QString& added : m_addedTexts) {
        if (added.toLower() == key) return true;
    }
    return false;
}

void PollVoteDraft::addOption(const QString& text) {
    const QString value = text.trimmed();
    if (value.isEmpty() || isDuplicateOption(value)) return;
    m_addedTexts.append(value);
    m_addedVotes.append(false);
    toggleAdded(static_cast<int>(m_addedTexts.size()) - 1);
}

void PollVoteDraft::removeAdded(int index) {
    if (index < 0 || index >= m_addedTexts.size()) return;
    m_addedTexts.removeAt(index);
    m_addedVotes.removeAt(index);
    m_dirty = true;
    notifyChanged();
}

bool PollVoteDraft::canSubmit() const {
    return !m_selected.isEmpty() || !m_addedTexts.isEmpty() || (m_poll.data() && m_poll->joined());
}

QVariantList PollVoteDraft::selectedIds() const {
    QVariantList ids;
    for (qint64 id : m_selected) ids.append(QVariant::fromValue(id));
    return ids;
}

QVariantList PollVoteDraft::addedVotes() const {
    QVariantList votes;
    for (bool voted : m_addedVotes) votes.append(voted);
    return votes;
}

void PollVoteDraft::clearAdded() {
    m_addedTexts.clear();
    m_addedVotes.clear();
    notifyChanged();
}

void PollVoteDraft::markClean() {
    m_dirty = false;
}

void PollVoteDraft::rebuildVoters(bool english) {
    m_voters->setRows(m_poll.data() ? m_poll->voterRows(english) : QVariantList{});
}

bool PollVoteDraft::sameAsSaved() const {
    qsizetype savedCount = 0;
    if (m_poll.data()) {
        for (const PollOptionView* option : m_poll->optionList()) {
            if (!option->voted()) continue;
            ++savedCount;
            if (!m_selectedSet.contains(option->optionId())) return false;
        }
    }
    return savedCount == m_selectedSet.size();
}

void PollVoteDraft::syncFromPoll() {
    if (m_dirty || !m_poll.data() || !m_poll->loaded()) return;
    m_selected.clear();
    m_selectedSet.clear();
    for (const PollOptionView* option : m_poll->optionList()) {
        if (option->voted() && option->optionId() > 0 && !m_selectedSet.contains(option->optionId())) {
            m_selectedSet.insert(option->optionId());
            m_selected.append(option->optionId());
        }
    }
}

void PollVoteDraft::clearAddedVotes() {
    m_addedVotes.fill(false);
}

void PollVoteDraft::onPollChanged() {
    syncFromPoll();
    notifyChanged();
}

void PollVoteDraft::notifyChanged() {
    ++m_revision;
    emit changed();
}

PollCreateDraft::PollCreateDraft(QObject* parent) : QObject(parent), m_options{QString(), QString()} {}

QString PollCreateDraft::optionAt(int index) const {
    return index >= 0 && index < m_options.size() ? m_options.at(index) : QString();
}

void PollCreateDraft::setOption(int index, const QString& text) {
    if (index < 0 || index >= m_options.size() || m_options.at(index) == text) return;
    m_options[index] = text;
    notifyChanged();
}

void PollCreateDraft::appendOption() {
    m_options.append(QString());
    notifyChanged();
}

void PollCreateDraft::removeOption(int index) {
    if (index < 0 || index >= m_options.size()) return;
    m_options.removeAt(index);
    notifyChanged();
}

void PollCreateDraft::reset() {
    m_options = QStringList{QString(), QString()};
    notifyChanged();
    m_settings = {};
    emit settingsChanged();
    setSubmitting(false);
}

void PollCreateDraft::setSubmitting(bool submitting) {
    if (m_submitting == submitting) return;
    m_submitting = submitting;
    emit submittingChanged();
}

QVariantMap PollCreateDraft::requestSettings(qint64 nowMs) const {
    static constexpr std::array<qint64, 5> kDeadlineMs{0, 3600000, 86400000, 259200000, 604800000};
    const int index = m_settings.deadlineIndex;
    const qint64 span = index >= 0 && index < int(kDeadlineMs.size()) ? kDeadlineMs[size_t(index)] : 0;
    return {{QStringLiteral("allowMultiChoices"), m_settings.multiChoice},
            {QStringLiteral("allowAddNewOption"), m_settings.allowAddOption && !m_settings.hideResults},
            {QStringLiteral("hideVotePreview"), m_settings.hideResults},
            {QStringLiteral("isAnonymous"), m_settings.hideVoters},
            {QStringLiteral("pinAct"), m_settings.pinToTop},
            {QStringLiteral("expiredTime"), span > 0 ? nowMs + span : qint64(0)}};
}

void PollCreateDraft::notifyChanged() {
    ++m_revision;
    emit changed();
}

}
