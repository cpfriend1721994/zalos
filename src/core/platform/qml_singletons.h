#pragma once

#include <QJSEngine>
#include <QtQml/qqml.h>
#include <QtQml/qqmlregistration.h>

#include "network/zalo_client.h"
#include "platform/system_tray.h"
#include "platform/theme_manager.h"

class QQmlEngine;

namespace Zalos::QmlSingletons {

template <typename T>
T* existingInstance() {
    if (!T::s_instance) new T();
    QJSEngine::setObjectOwnership(T::s_instance, QJSEngine::CppOwnership);
    return T::s_instance;
}

struct ZaloClientSingleton {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Network::ZaloClient)
    QML_NAMED_ELEMENT(ZaloClient)
    QML_SINGLETON
public:
    static Zalos::Core::Network::ZaloClient* create(QQmlEngine*, QJSEngine*) {
        return existingInstance<Zalos::Core::Network::ZaloClient>();
    }
};

struct ThemeManagerSingleton {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Platform::ThemeManager)
    QML_NAMED_ELEMENT(ThemeManager)
    QML_SINGLETON
public:
    static Zalos::Core::Platform::ThemeManager* create(QQmlEngine*, QJSEngine*) {
        return existingInstance<Zalos::Core::Platform::ThemeManager>();
    }
};

struct TrayControllerSingleton {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Platform::SystemTrayController)
    QML_NAMED_ELEMENT(TrayController)
    QML_SINGLETON
public:
    static Zalos::Core::Platform::SystemTrayController* create(QQmlEngine*, QJSEngine*) {
        return existingInstance<Zalos::Core::Platform::SystemTrayController>();
    }
};

struct VoiceRecorderForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Media::VoiceRecorder)
    QML_ANONYMOUS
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

struct MessageSearchModelForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::MessageSearchModel)
    QML_ANONYMOUS
};

struct RichComposerForeign {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Models::RichComposer)
    QML_ANONYMOUS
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
