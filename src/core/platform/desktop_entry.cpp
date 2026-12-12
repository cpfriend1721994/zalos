#include "desktop_entry.h"

namespace Zalos::Core::Platform {

QString desktopEntryExecQuote(const QString& arg) {
    QString quoted;
    quoted.reserve(arg.size() + 2);
    quoted += QLatin1Char('"');
    for (const QChar c : arg) {
        switch (c.unicode()) {
        case '%':
            quoted += QStringLiteral("%%");
            break;
        case '"':
        case '`':
        case '$':
            quoted += QLatin1String("\\\\");
            quoted += c;
            break;
        case '\\':
            quoted += QLatin1String("\\\\\\\\");
            break;
        default:
            quoted += c;
            break;
        }
    }
    quoted += QLatin1Char('"');
    return quoted;
}

}
