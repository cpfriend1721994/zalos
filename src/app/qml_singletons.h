#pragma once

#include <QJSEngine>
#include <QtQml/qqml.h>
#include <QtQml/qqmlregistration.h>

#include "network/zalo_client.h"
#include "platform/input_activity.h"
#include "platform/input_method_control.h"
#include "platform/popup_placement.h"
#include "platform/system_tray.h"
#include "platform/text_utils.h"
#include "platform/theme_manager.h"
#include "platform/tooltip_controller.h"
#include "platform/variant_roles.h"
#include "views/confirm_actions.h"
#include "views/media_views.h"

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

struct InputMethodControlSingleton {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Platform::InputMethodControl)
    QML_NAMED_ELEMENT(InputMethodControl)
    QML_SINGLETON
public:
    static Zalos::Core::Platform::InputMethodControl* create(QQmlEngine*, QJSEngine*) {
        return existingInstance<Zalos::Core::Platform::InputMethodControl>();
    }
};

struct InputActivitySingleton {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Platform::InputActivity)
    QML_NAMED_ELEMENT(InputActivity)
    QML_SINGLETON
public:
    static Zalos::Core::Platform::InputActivity* create(QQmlEngine*, QJSEngine*) {
        return existingInstance<Zalos::Core::Platform::InputActivity>();
    }
};

struct TextUtilsSingleton {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Platform::TextUtils)
    QML_NAMED_ELEMENT(TextUtils)
    QML_SINGLETON
public:
    static Zalos::Core::Platform::TextUtils* create(QQmlEngine*, QJSEngine*) {
        return existingInstance<Zalos::Core::Platform::TextUtils>();
    }
};

struct PopupPlacementSingleton {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Platform::PopupPlacement)
    QML_NAMED_ELEMENT(PopupPlacement)
    QML_SINGLETON
public:
    static Zalos::Core::Platform::PopupPlacement* create(QQmlEngine*, QJSEngine*) {
        return existingInstance<Zalos::Core::Platform::PopupPlacement>();
    }
};

struct TooltipsSingleton {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Platform::TooltipController)
    QML_NAMED_ELEMENT(Tooltips)
    QML_SINGLETON
public:
    static Zalos::Core::Platform::TooltipController* create(QQmlEngine*, QJSEngine*) {
        return existingInstance<Zalos::Core::Platform::TooltipController>();
    }
};

struct VariantRolesSingleton {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Platform::VariantRoles)
    QML_NAMED_ELEMENT(VariantRoles)
    QML_SINGLETON
public:
    static Zalos::Core::Platform::VariantRoles* create(QQmlEngine*, QJSEngine*) {
        return existingInstance<Zalos::Core::Platform::VariantRoles>();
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

struct ConfirmSingleton {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ConfirmActions)
    QML_NAMED_ELEMENT(Confirm)
    QML_SINGLETON
public:
    static Zalos::Core::Views::ConfirmActions* create(QQmlEngine*, QJSEngine*) {
        return new Zalos::Core::Views::ConfirmActions();
    }
};

struct ImageViewerStateSingleton {
    Q_GADGET
    QML_FOREIGN(Zalos::Core::Views::ImageViewerState)
    QML_NAMED_ELEMENT(ImageViewerState)
    QML_SINGLETON
public:
    static Zalos::Core::Views::ImageViewerState* create(QQmlEngine*, QJSEngine*) {
        return new Zalos::Core::Views::ImageViewerState();
    }
};

}
