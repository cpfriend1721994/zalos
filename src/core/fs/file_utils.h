#pragma once

#include <QProcessEnvironment>
#include <QString>

namespace Zalos::Core::Fs {

class FileUtils {
public:
    static bool openLocalPath(const QString& path);
    static bool linkOrCopy(const QString& source, const QString& target);
    static QString uniqueFilePath(const QString& dir, const QString& fileName);

    static bool sandboxed();

    static QProcessEnvironment launchEnvironment(const QProcessEnvironment& env);
    static QString trustedAppImagePath();

    static void hideInheritedFilesFromChildren();

    static QString urlLauncher();

    static bool openUrlDetached(const QString& url, const QString& failureFile);
};

}
