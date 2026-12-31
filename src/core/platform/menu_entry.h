#pragma once

#include <QColor>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Platform {

struct MenuEntry {
    Q_GADGET
    QML_ANONYMOUS

public:
    enum class Kind { Action, Divider, Header, Caption };

    QString name;
    QString icon;
    QString label;
    QString shortcut;
    QColor dot;
    Kind kind{Kind::Action};
    bool enabled{true};
    bool danger{false};
    bool showDot{false};
    bool checkable{false};
    bool checked{false};
    bool keepsOpen{false};
    bool submenu{false};

    friend bool operator==(const MenuEntry&, const MenuEntry&) = default;
};

}
