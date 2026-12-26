#pragma once

#include <QtQml/qqmlregistration.h>

#include "call/call_views.h"
#include "media/voice_playback.h"
#include "media/voice_recorder.h"
#include "network/bank_directory.h"
#include "network/hidden_chats.h"
#include "network/message_translator.h"
#include "network/people_finder.h"
#include "network/quick_messages.h"
#include "platform/app_lock.h"
#include "platform/shortcut_map.h"
#include "platform/storage_manager.h"

namespace Zalos::QmlSingletons {

struct HiddenChatsForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Network::HiddenChats)
    QML_ANONYMOUS
};

struct QuickMessagesForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Network::QuickMessages)
    QML_ANONYMOUS
};

struct MessageTranslatorForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Network::MessageTranslator)
    QML_ANONYMOUS
};

struct BankDirectoryForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Network::BankDirectory)
    QML_ANONYMOUS
};

struct VoicePlaybackForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Media::VoicePlayback)
    QML_ANONYMOUS
};

struct VoiceRecorderForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Media::VoiceRecorder)
    QML_ANONYMOUS
};

struct CallMemberViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Call::CallMemberView)
    QML_NAMED_ELEMENT(CallMemberView)
    QML_UNCREATABLE("Read it from ZaloClient.calls.groupMembers")
};

struct CallVideoSourceViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Call::CallVideoSourceView)
    QML_NAMED_ELEMENT(CallVideoSourceView)
    QML_UNCREATABLE("Read it from ZaloClient.calls.groupVideoSources")
};

struct CallScreenSourceViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Call::CallScreenSourceView)
    QML_NAMED_ELEMENT(CallScreenSourceView)
    QML_UNCREATABLE("Read it from ZaloClient.calls.screenSources")
};

struct CallDeviceViewForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Call::CallDeviceView)
    QML_NAMED_ELEMENT(CallDeviceView)
    QML_UNCREATABLE("Read it from ZaloClient.calls device lists")
};

struct UserLookupForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Network::UserLookup)
    QML_NAMED_ELEMENT(UserLookup)
    QML_UNCREATABLE("Read it from ZaloClient.people")
};

struct FriendSearchForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Network::FriendSearch)
    QML_NAMED_ELEMENT(FriendSearch)
    QML_UNCREATABLE("Read it from ZaloClient.people")
};

struct AppLockForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Platform::AppLock)
    QML_ANONYMOUS
};

struct ShortcutMapForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Platform::ShortcutMap)
    QML_ANONYMOUS
};

struct StorageManagerForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Platform::StorageManager)
    QML_ANONYMOUS
};

}
