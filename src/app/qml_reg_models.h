#pragma once

#include <QtQml/qqmlregistration.h>

#include "models/cloud_items_model.h"
#include "models/contact_model.h"
#include "models/conversation_model.h"
#include "models/conversation_shared_model.h"
#include "models/counted_proxy_model.h"
#include "models/emoji_catalog.h"
#include "models/message_model.h"
#include "models/message_search_model.h"
#include "models/poll_view.h"
#include "models/recent_search_model.h"
#include "models/rich_composer.h"
#include "models/row_list_model.h"
#include "models/selection_set.h"
#include "models/variant_row_model.h"

namespace Zalos::QmlSingletons {

struct PollViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::PollView)
    QML_NAMED_ELEMENT(PollView)
    QML_UNCREATABLE("Use ZaloClient.polls.object")
};

struct PollOptionViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::PollOptionView)
    QML_NAMED_ELEMENT(PollOptionView)
    QML_UNCREATABLE("Read it from PollView.options")
};

struct PollVoterViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::PollVoterView)
    QML_NAMED_ELEMENT(PollVoterView)
    QML_UNCREATABLE("Read it from PollOptionView.voters")
};

struct PollVoteDraftForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::PollVoteDraft)
    QML_NAMED_ELEMENT(PollVoteDraft)
};

struct PollCreateDraftForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::PollCreateDraft)
    QML_NAMED_ELEMENT(PollCreateDraft)
};

struct RowListModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::RowListModel)
    QML_ANONYMOUS
};

struct EmojiRowModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::EmojiRowModel)
    QML_NAMED_ELEMENT(EmojiRowModel)
};

struct ContactModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::ContactModel)
    QML_ANONYMOUS
};

struct ConversationModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::ConversationModel)
    QML_ANONYMOUS
};

struct EmojiCatalogForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::EmojiCatalog)
    QML_ANONYMOUS
};

struct MessageModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::MessageModel)
    QML_ANONYMOUS
};

struct MessageKindsForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::MessageKinds)
    QML_NAMED_ELEMENT(MessageKinds)
    QML_UNCREATABLE("Read the enum values directly")
};

struct MessageSearchModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::MessageSearchModel)
    QML_ANONYMOUS
};

struct RecentSearchModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::RecentSearchModel)
    QML_ANONYMOUS
};

struct CloudItemsModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::CloudItemsModel)
    QML_ANONYMOUS
};

struct VariantRowModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::VariantRowModel)
    QML_NAMED_ELEMENT(VariantRowModel)
};

struct RichComposerForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::RichComposer)
    QML_ANONYMOUS
};

struct SelectionSetForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::SelectionSet)
    QML_NAMED_ELEMENT(SelectionSet)
};

struct ConversationSharedModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::ConversationSharedModel)
    QML_NAMED_ELEMENT(ConversationSharedModel)
};

struct CountedProxyModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::CountedProxyModel)
    QML_ANONYMOUS
};

struct ConversationSharedFilterModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::ConversationSharedFilterModel)
    QML_NAMED_ELEMENT(ConversationSharedFilterModel)
};

}
