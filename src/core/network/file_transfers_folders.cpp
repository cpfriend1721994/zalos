#include "file_transfers.h"

#include "base/background_job.h"
#include "base/folder_message.h"
#include "base/memory_tuning.h"
#include "fs/folder_zip.h"
#include "offline/media_archive.h"
#include "platform/storage_manager.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QMetaObject>
#include <QPointer>
#include <QTemporaryDir>

#include <atomic>
#include <utility>

namespace Zalos::Core::Network {

namespace {

constexpr double kFolderDownloadShare = 0.9;

}

struct FileTransfers::FolderJob {
    QString url;
    QString key;
    QString title;
    bool openAfter{false};
    double base{0.0};
    std::shared_ptr<std::atomic_bool> stop{std::make_shared<std::atomic_bool>(false)};
    std::shared_ptr<QTemporaryDir> temp;
    Canceller cancelDownload;

    void cancel() {
        *stop = true;
        const Canceller abort = std::exchange(cancelDownload, Canceller());
        if (abort) abort();
    }
};

FileTransfers::~FileTransfers() { stopFolderJobs(); }

QString FileTransfers::folderProblem(Fs::FolderError error) const {
    switch (error) {
    case Fs::FolderError::Unsafe:
        return t("Thư mục này có nội dung không an toàn nên Zalos không giải nén.",
                 "This folder has unsafe contents, so Zalos didn't unpack it.");
    case Fs::FolderError::TooLarge:
    case Fs::FolderError::TooMany:
        return t("Thư mục này quá lớn nên Zalos không giải nén.", "This folder is too large for Zalos to unpack.");
    case Fs::FolderError::NoSpace:
        return t("Không đủ dung lượng trống trên máy để lưu thư mục.", "Not enough free space on this computer to save the folder.");
    case Fs::FolderError::WriteFailed:
        return t("Không lưu được thư mục vào nơi tải về.", "Couldn't save the folder to the download location.");
    default: return t("Thư mục nhận được bị hỏng nên không mở được.", "The received folder is damaged and can't be opened.");
    }
}

void FileTransfers::closeFolderJob(const std::shared_ptr<FolderJob>& job) {
    job->cancelDownload = {};
    job->temp.reset();
    m_folderJobs.remove(job->key);
    m_inFlight.remove(job->key);
    m_progress.remove(job->url);
    m_cancels.remove(job->url);
    refreshState(job->url, true);
}

void FileTransfers::stopFolderJobs() {
    const auto jobs = std::exchange(m_folderJobs, {});
    for (const std::shared_ptr<FolderJob>& job : jobs) {
        job->cancel();
        job->temp.reset();
    }
}

void FileTransfers::showFolderProgress(const std::shared_ptr<FolderJob>& job, double ratio) {
    if (m_folderJobs.value(job->key) != job) return;
    const double shown = qBound(0.0, ratio, 1.0);
    if (int(shown * 20) == int(m_progress.value(job->url, -1.0) * 20)) return;
    m_progress.insert(job->url, shown);
    refreshState(job->url, false);
}

void FileTransfers::openFolder(const QString& url, const QString& fileName, const QString& key, bool openAfter) {
    if (url.isEmpty()) {
        notice(t("Thư mục này không còn đường dẫn tải.", "This folder has no download link."));
        return;
    }
    const QString known = knownDownloadPath(key);
    const QFileInfo saved(known);
    if (!known.isEmpty() && saved.isDir()) {
        if (openAfter) m_hooks.openLocal(known);
        else notice(t("Thư mục đã có tại ", "Folder is already saved at ") + known);
        return;
    }
    if (m_inFlight.contains(key)) {
        notice(t("Thư mục đang được tải, vui lòng chờ...", "The folder is still downloading..."));
        return;
    }
    const auto job = std::make_shared<FolderJob>();
    job->url = url;
    job->key = key;
    job->title = FolderMessage::titleOf(fileName);
    job->openAfter = openAfter;
    m_folderJobs.insert(key, job);
    m_inFlight.insert(key);
    m_progress.insert(url, 0.0);
    m_cancels.insert(url, [job]() { job->cancel(); });
    refreshState(url, false);

    const QString zip = !known.isEmpty() && saved.isFile() ? known : m_archive->localPathForUrl(url);
    if (!zip.isEmpty() && QFileInfo(zip).isFile()) {
        unpackFolder(job, zip);
        return;
    }
    job->base = kFolderDownloadShare;
    job->temp = std::make_shared<QTemporaryDir>(Platform::StorageManager::privateTempDir() + QStringLiteral("/zalos_dir_XXXXXX"));
    if (!job->temp->isValid()) {
        closeFolderJob(job);
        notice(folderProblem(Fs::FolderError::WriteFailed));
        return;
    }
    notice(t("Đang tải ", "Downloading ") + job->title + QStringLiteral("..."));
    const QString path = job->temp->filePath(QStringLiteral("folder.zip"));
    const QPointer<FileTransfers> self(this);
    const Canceller canceller = download(url, path, Origin::Message, [self, job, path](const QString& error) {
        if (!self || self->m_folderJobs.value(job->key) != job) return;
        if (error.isEmpty() && !*job->stop) {
            job->cancelDownload = {};
            self->unpackFolder(job, path);
            return;
        }
        const bool cancelled = *job->stop;
        self->closeFolderJob(job);
        if (cancelled) {
            self->notice(self->t("Đã hủy tải thư mục", "Download cancelled"));
        } else if (isGoneError(error)) {
            self->notice(self->t("Thư mục không còn tồn tại trên hệ thống", "The folder no longer exists on the server"));
        } else {
            self->notice(self->t("Tải thư mục thất bại: ", "Couldn't download the folder: ") + self->err(error, 0));
        }
    }, [this, job](qint64 received, qint64 total) {
        if (total > 0) showFolderProgress(job, kFolderDownloadShare * double(received) / double(total));
    });
    if (m_folderJobs.value(key) == job && !*job->stop) job->cancelDownload = canceller;
}

void FileTransfers::unpackFolder(const std::shared_ptr<FolderJob>& job, const QString& zipPath) {
    const QPointer<FileTransfers> self(this);
    const auto report = [self, job](double share) {
        QObject* app = QCoreApplication::instance();
        if (!app) return;
        QMetaObject::invokeMethod(app, [self, job, share]() {
            if (self) self->showFolderProgress(job, job->base + share * (1.0 - job->base));
        }, Qt::QueuedConnection);
    };
    runInBackground<Fs::UnpackedFolder>(this,
        [zipPath, parent = directory(), title = job->title, stop = job->stop, temp = job->temp, report]() {
            const ThreadHeapRelease heapRelease;
            return Fs::unpackFolder(zipPath, parent, title, *stop, report);
        },
        [this, job](const Fs::UnpackedFolder& folder) {
            if (m_folderJobs.value(job->key) != job) return;
            const bool openAfter = job->openAfter;
            if (folder.error == Fs::FolderError::None) rememberDownload(job->key, folder.path);
            closeFolderJob(job);
            if (folder.error == Fs::FolderError::Cancelled) {
                notice(t("Đã hủy tải thư mục", "Download cancelled"));
                return;
            }
            if (folder.error != Fs::FolderError::None) {
                notice(folderProblem(folder.error));
                return;
            }
            notice(t("Đã tải về ", "Downloaded to ") + folder.path);
            if (openAfter) m_hooks.openLocal(folder.path);
        });
}

}
