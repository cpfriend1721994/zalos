#include "leftover_mounts.h"

#include "fs/file_utils.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QProcess>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>
#include <utility>

#ifdef Q_OS_LINUX
#include <unistd.h>
#endif

namespace Zalos::Core::Platform {

#ifdef Q_OS_LINUX
namespace {

constexpr int kUnmountWaitMs = 3000;

QString linkTarget(const QString& path) {
    char target[4096];
    const ssize_t size = ::readlink(QFile::encodeName(path).constData(), target, sizeof(target));
    return size > 0 ? QFile::decodeName(QByteArray(target, size)) : QString();
}

QByteArray readAll(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QHash<QString, quint32> zalosMounts(const QString& procRoot, const QString& ownAppDir) {
    QHash<QString, quint32> mounts;
    for (const QByteArray& line : readAll(procRoot + QStringLiteral("/self/mountinfo")).split('\n')) {
        const QList<QByteArray> fields = line.split(' ');
        const qsizetype separator = fields.indexOf(QByteArrayLiteral("-"));
        if (fields.size() < 6 || separator < 6 || separator + 1 >= fields.size()) continue;
        if (!fields.at(separator + 1).startsWith("fuse.") || !fields.at(2).startsWith("0:")) continue;
        const QString path = QFile::decodeName(fields.at(4));
        if (path == ownAppDir || !path.section(QLatin1Char('/'), -1).startsWith(QLatin1String(".mount_Zalos"))) continue;
        bool ok = false;
        const quint32 connection = fields.at(2).mid(2).toUInt(&ok);
        if (ok && connection > 0) mounts.insert(path, connection);
    }
    return mounts;
}

bool insideMount(const QString& target, const QString& mount) {
    return target.startsWith(mount + QLatin1Char('/'));
}

bool releaseMount(const LeftoverMount& mount) {
    QString tool = QStandardPaths::findExecutable(QStringLiteral("fusermount3"));
    if (tool.isEmpty()) tool = QStandardPaths::findExecutable(QStringLiteral("fusermount"));
    if (tool.isEmpty()) return false;
    QFile abort(QStringLiteral("/sys/fs/fuse/connections/%1/abort").arg(mount.connection));
    if (!abort.open(QIODevice::WriteOnly | QIODevice::Unbuffered | QIODevice::ExistingOnly)) return false;
    QProcess unmount;
    unmount.setProcessEnvironment(Fs::FileUtils::launchEnvironment(QProcessEnvironment::systemEnvironment()));
    unmount.start(tool, {QStringLiteral("-u"), QStringLiteral("-z"), mount.path});
    if (!unmount.waitForFinished(kUnmountWaitMs) || unmount.exitStatus() != QProcess::NormalExit || unmount.exitCode() != 0) return false;
    const bool released = abort.write("1") == 1;
    QDir().rmdir(mount.path);
    return released;
}

}

QList<LeftoverMount> LeftoverMounts::find(const QString& procRoot, const QString& ownAppDir) {
    const QHash<QString, quint32> mounts = zalosMounts(procRoot, ownAppDir);
    if (mounts.isEmpty()) return {};
    QSet<QString> heldByRuntime;
    QSet<QString> inUse;
    for (const QString& pid : QDir(procRoot).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        bool numeric = false;
        pid.toUInt(&numeric);
        if (!numeric) continue;
        const QString process = procRoot + QLatin1Char('/') + pid;
        const QString workingDir = linkTarget(process + QStringLiteral("/cwd"));
        QStringList targets{linkTarget(process + QStringLiteral("/exe")), workingDir};
        bool servesMount = false;
        for (const QString& fd : QDir(process + QStringLiteral("/fd")).entryList(QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot)) {
            const QString target = linkTarget(process + QStringLiteral("/fd/") + fd);
            servesMount = servesMount || target == QLatin1String("/dev/fuse");
            targets << target;
        }
        const QByteArray maps = readAll(process + QStringLiteral("/maps"));
        for (auto it = mounts.cbegin(); it != mounts.cend(); ++it) {
            const QString& mount = it.key();
            const bool uses = workingDir == mount || maps.contains(QFile::encodeName(mount) + '/')
                              || std::any_of(targets.cbegin(), targets.cend(),
                                             [&mount](const QString& target) { return insideMount(target, mount); });
            if (uses) inUse.insert(mount);
            else if (servesMount && targets.contains(mount)) heldByRuntime.insert(mount);
        }
    }
    QList<LeftoverMount> leftovers;
    for (const QString& mount : std::as_const(heldByRuntime)) {
        if (!inUse.contains(mount)) leftovers.append({mount, mounts.value(mount)});
    }
    return leftovers;
}

int LeftoverMounts::release(const QString& ownAppDir) {
    int released = 0;
    for (const LeftoverMount& mount : find(QStringLiteral("/proc"), ownAppDir)) released += releaseMount(mount) ? 1 : 0;
    return released;
}
#else
QList<LeftoverMount> LeftoverMounts::find(const QString&, const QString&) { return {}; }

int LeftoverMounts::release(const QString&) { return 0; }
#endif

}
