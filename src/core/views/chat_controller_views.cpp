#include "views/chat_controller_views.h"

#include "models/message_model.h"
#include "models/rich_composer.h"
#include "network/bank_directory.h"
#include "network/group_admin.h"
#include "network/zalo_client.h"
#include "views/chat_composer_views.h"
#include "views/chat_suggest_controller.h"
#include "views/message_selection.h"

namespace Zalos::Core::Views {

ChatController::ChatController(Network::ZaloClient* client) : QObject(client), m_client(client) {}

bool ChatController::submitComposer(const QString& text, const QStringList& attachmentUrls) {
    Models::RichComposer* composer = m_client->composer();
    composer->flushPreedit();
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty() && attachmentUrls.isEmpty()) return false;
    if (!attachmentUrls.isEmpty() && !m_client->canSendFiles(attachmentUrls)) return false;
    const QVariantList styles = composer->styles();
    const QVariantList mentions = m_client->currentConversationIsGroup()
        ? m_client->currentMembersOnly(m_client->currentConversationId(), composer->mentionsFor(text)) : QVariantList();
    if (attachmentUrls.isEmpty()) {
        if (!m_client->sendComposedMessage(text, mentions, styles)) return false;
    } else {
        const bool singleImage = attachmentUrls.size() == 1 && !trimmed.isEmpty()
                                 && m_client->fileInfoForUrl(attachmentUrls.first()).value(QStringLiteral("isImage")).toBool();
        const bool mentionedGif = singleImage && !mentions.isEmpty() && m_client->currentConversationIsGroup()
                                  && attachmentUrls.first().endsWith(QLatin1String(".gif"), Qt::CaseInsensitive);
        if (singleImage && !mentionedGif && !m_client->hasReplyTarget() && m_client->fitsPhotoCaption(text, styles)) {
            m_client->sendCaptionedPhoto(attachmentUrls.first(), text, mentions);
        } else {
            if (!trimmed.isEmpty() && !m_client->sendComposedMessage(text, mentions, styles)) return false;
            m_client->sendPhotoAlbum(attachmentUrls);
            m_client->clearReplyTarget();
        }
    }
    composer->resetPreedit();
    composer->clearMentions();
    composer->clearFormatting(0, 0);
    return true;
}

QVariantMap ChatController::menuInfoFor(const QString& msgId) const {
    const QVariantMap item = m_client->messageModel()->getMessageById(msgId);
    return {
        {QStringLiteral("hasMenu"), item.value(QStringLiteral("hasMenu")).toBool()},
        {QStringLiteral("canReply"), item.value(QStringLiteral("canReply")).toBool()},
        {QStringLiteral("canForward"), item.value(QStringLiteral("canForward")).toBool()},
        {QStringLiteral("canCopy"), item.value(QStringLiteral("canCopy")).toBool()},
        {QStringLiteral("albumCount"), int(m_client->messageModel()->albumUrls(msgId).size())},
        {QStringLiteral("hasCoords"), item.value(QStringLiteral("hasCoords")).toBool()},
        {QStringLiteral("lat"), item.value(QStringLiteral("lat")).toDouble()},
        {QStringLiteral("lng"), item.value(QStringLiteral("lng")).toDouble()},
        {QStringLiteral("bankBin"), qRound(item.value(QStringLiteral("bankBin")).toDouble())},
        {QStringLiteral("bankName"), item.value(QStringLiteral("bankName")).toString()},
        {QStringLiteral("bankAccount"), item.value(QStringLiteral("bankAccount")).toString()},
        {QStringLiteral("bankHolder"), item.value(QStringLiteral("bankHolder")).toString()},
        {QStringLiteral("stickerPack"), item.value(QStringLiteral("stickerCateId")).toInt()},
    };
}

QString ChatController::bankPrefill(const QString& text, int bin, const QString& bankName, const QString& account,
                                    const QString& holder) const {
    const QString shortName = bin > 0 ? m_client->bankDirectory()->shortName(bin) : QString();
    QStringList parts{shortName.isEmpty() ? bankName : shortName, account, holder};
    parts.removeAll(QString());
    return parts.isEmpty() ? text : parts.join(QLatin1Char(' '));
}

int ChatController::switchConversation(const QString& previousConvId, const QString& previousDraft,
                                       MessageSelection* selection, ChatSuggestController* suggestions,
                                       DraftAttachmentModel* attachments) {
    if (selection) selection->exit();
    if (suggestions) suggestions->close();
    if (attachments) m_client->parkDraftAttachments(previousConvId, attachments->takeRows());
    if (!previousConvId.isEmpty()) m_client->saveComposerDraft(previousConvId, previousDraft);
    const int markerRow = m_client->messageModel()->unreadMarkerRow();
    const QString anchorId = markerRow < 0 ? m_client->scrollAnchor(m_client->currentConversationId()) : QString();
    const int anchorRow = anchorId.isEmpty() ? -1 : m_client->messageModel()->rowOfMessage(anchorId);
    return markerRow >= 0 ? markerRow : anchorRow;
}

QString ChatController::beginDraft(const QString& convId) {
    m_client->composer()->resetPreedit();
    return convId.isEmpty() ? QString() : m_client->draftFor(convId);
}

void ChatController::finishDraft(const QString& convId, DraftAttachmentModel* attachments) {
    m_client->restoreDraftMarks(convId);
    if (attachments) attachments->addRows(m_client->takeParkedAttachments(convId));
}

void ChatController::saveConversationInfo(const QString& name, const QString& description,
                                          const QString& shownDescription, const QString& avatarPath) {
    const QString convId = m_client->currentConversationId();
    const bool isGroup = m_client->currentConversationIsGroup();
    const QString newName = name.trimmed();
    if (newName != m_client->currentConversationName().trimmed()) {
        if (!isGroup) m_client->changeFriendAlias(convId, newName);
        else if (!newName.isEmpty()) m_client->groupAdmin()->changeGroupName(convId, newName);
    }
    if (!isGroup) return;
    if (description.trimmed() != shownDescription.trimmed())
        m_client->groupAdmin()->changeGroupDescription(convId, description);
    if (!avatarPath.isEmpty()) m_client->groupAdmin()->changeGroupAvatar(convId, avatarPath);
}

}
