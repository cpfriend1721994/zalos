#include "desktop_entry.h"

#include "fs/file_utils.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringList>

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

QString launchCommandPath() {
    const QString appImage = Fs::FileUtils::trustedAppImagePath();
    return appImage.isEmpty() ? QCoreApplication::applicationFilePath() : appImage;
}

static QString ownDesktopEntryPath(const QString& id) {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications/%1-local.desktop").arg(id);
}

void dropDesktopIdentity(const QString& id) { QFile::remove(ownDesktopEntryPath(id)); }

DesktopIdentity ensureDesktopIdentity(const QString& id) {
    const QString appDir = qEnvironmentVariable("APPDIR");
    const QStringList installed = QStandardPaths::locateAll(QStandardPaths::ApplicationsLocation, id + QStringLiteral(".desktop"));
    for (const QString& path : installed) {
        if (appDir.isEmpty() || !path.startsWith(QDir::cleanPath(appDir) + QLatin1Char('/'))) return {id, false};
    }

    const DesktopIdentity own{id + QStringLiteral("-local"), true};
    const QString path = ownDesktopEntryPath(id);
    const QByteArray entry = QStringLiteral("[Desktop Entry]\nType=Application\nName=Zalos\nExec=%1\nIcon=zalos\n"
                                            "Terminal=false\nNoDisplay=true\n")
                                 .arg(desktopEntryExecQuote(launchCommandPath())).toUtf8();
    QFile current(path);
    if (current.open(QIODevice::ReadOnly) && current.read(entry.size() + 1) == entry) return {own.id, false};
    current.close();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(entry) != entry.size() || !file.commit())
        qWarning("Could not write %s", qPrintable(path));
    return own;
}

}
