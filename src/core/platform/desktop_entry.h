#pragma once

#include <QString>

namespace Zalos::Core::Platform {

struct DesktopIdentity {
    QString id;
    bool fresh{false};
};

QString desktopEntryExecQuote(const QString& arg);
QString launchCommandPath();
DesktopIdentity ensureDesktopIdentity(const QString& id);
void dropDesktopIdentity(const QString& id);

}
