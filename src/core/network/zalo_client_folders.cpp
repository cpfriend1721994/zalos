#include "zalo_client.h"

#include "base/background_job.h"
#include "base/folder_message.h"
#include "base/memory_tuning.h"
#include "file_transfers.h"
#include "fs/folder_zip.h"
#include "models/conversation_model.h"
#include "models/message_model.h"
#include "network/conversation_actions.h"
#include "network/zalo_api_client.h"
#include "platform/storage_manager.h"
#include "zalo_session.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QPointer>
#include <QTemporaryDir>

#include <atomic>
#include <memory>

namespace Zalos::Core::Network {

namespace {

constexpr double kFolderPackShare = 0.2;

}

class FolderSendJob final : public QObject {
public:
    explicit FolderSendJob(QObject* parent) : QObject(parent) {
        if (auto* app = QCoreApplication::instance()) connect(app, &QCoreApplication::aboutToQuit, this, [this]() { release(); });
    }
    ~FolderSendJob() override { release(); }

    void finish() {
        release();
        deleteLater();
    }

    std::shared_ptr<std::atomic_bool> stop{std::make_shared<std::atomic_bool>(false)};
    std::shared_ptr<QTemporaryDir> temp;
    bool packing{false};

private:
    void release() {
        *stop = true;
        temp.reset();
    }
};

QString ZaloClient::folderProblemText(Fs::FolderError error, const QString& culprit) const {
    switch (error) {
    case Fs::FolderError::Empty: return L("Không thể gửi thư mục trống.", "An empty folder can't be sent.");
    case Fs::FolderError::TooLarge:
        return L("Thư mục vượt quá dung lượng cho phép (%1 MB).", "The folder is over the allowed size (%1 MB).")
            .arg(Fs::kMaxFolderBytes / (1024 * 1024));
    case Fs::FolderError::TooMany:
        return L("Thư mục có quá nhiều tệp nên không gửi được.", "The folder has too many files to send.");
    case Fs::FolderError::NoSpace:
        return L("Không đủ dung lượng trống trên máy để gửi thư mục.", "Not enough free space on this computer to send the folder.");
    case Fs::FolderError::Unreadable:
        return culprit.isEmpty()
            ? L("Không đọc được thư mục đã chọn.", "Couldn't read the selected folder.")
            : L("Không đọc được \"%1\" nên chưa gửi thư mục.", "Couldn't read \"%1\", so the folder wasn't sent.").arg(culprit);
    default: return L("Không chuẩn bị được thư mục để gửi.", "Couldn't prepare the folder for sending.");
    }
}

void ZaloClient::sendFolderTo(const QString& convId, bool isGroup, const QString& path) {
    const QString folder = QDir::cleanPath(path);
    const QPointer<FolderSendJob> job(new FolderSendJob(this));
    const auto stop = job->stop;
    runInBackground<Fs::FolderListing>(this,
        [folder, stop]() {
            const ThreadHeapRelease heapRelease;
            return Fs::listFolder(folder, *stop);
        },
        [this, job, convId, isGroup, folder, gen = m_logoutGen](const Fs::FolderListing& listing) {
            if (!job) return;
            if (*job->stop || gen != m_logoutGen || !m_isLoggedIn) {
                job->finish();
                return;
            }
            if (listing.error != Fs::FolderError::None) {
                job->finish();
                emit notice(folderProblemText(listing.error, listing.culprit));
                return;
            }
            if (listing.skippedLinks > 0) {
                emit notice(L("Không gửi %1 lối tắt có trong thư mục.", "%1 shortcuts in the folder weren't sent.")
                                .arg(listing.skippedLinks));
            }
            packFolderAndSend(job.data(), convId, isGroup, QFileInfo(folder).fileName(), listing);
        });
}

void ZaloClient::packFolderAndSend(FolderSendJob* owner, const QString& convId, bool isGroup, const QString& title,
                                   const Fs::FolderListing& listing) {
    const QPointer<FolderSendJob> job(owner);
    const QString archive = FolderMessage::archiveName(title);
    const QString data = FolderMessage::dataOf(listing.files, listing.photos);
    const QJsonObject wire = FolderMessage::wireOf(listing.files, data);

    Models::MessageItem local = newLocalOutgoingItem(convId, QDateTime::currentMSecsSinceEpoch());
    local.setMessageType(Models::MessageType::File);
    local.text = archive;
    local.setFileSize(listing.bytes);
    local.insertExtra(FolderMessage::kFilesKey, listing.files);
    local.insertExtra(FolderMessage::kDataKey, data);
    m_messageModel->mergeMessages(convId, {local});
    const Models::ConversationItem before = m_conversationModel->conversation(convId);
    m_conversationModel->recordMessage(convId, L("[Thư mục] ", "[Folder] ") + FolderMessage::titleOf(archive),
                                       L("Bạn: ", "You: "), local.ts, false);

    const QString localId = local.id;
    const QString cliMsgId = local.cliMsgId;
    const qint64 ts = local.ts;
    m_files->beginUpload(localId, [this, job, cliMsgId]() {
        if (job && job->packing) *job->stop = true;
        else m_apiClient->session()->cancelUpload(cliMsgId);
    });
    job->temp = std::make_shared<QTemporaryDir>(Platform::StorageManager::privateTempDir() + QStringLiteral("/zalos_dir_XXXXXX"));
    job->packing = true;
    const QString zipPath = job->temp->filePath(archive);
    const quint64 gen = m_logoutGen;
    const QPointer<ZaloClient> self(this);
    const auto report = [self, localId, gen, stop = job->stop](double share) {
        QObject* app = QCoreApplication::instance();
        if (!app) return;
        QMetaObject::invokeMethod(app, [self, localId, gen, stop, share]() {
            if (!self) return;
            if (gen != self->m_logoutGen) *stop = true;
            else self->m_files->setUploadProgress(localId, share * kFolderPackShare);
        }, Qt::QueuedConnection);
    };
    runInBackground<Fs::FolderPack>(this,
        [listing, zipPath, report, stop = job->stop, temp = job->temp]() {
            const ThreadHeapRelease heapRelease;
            if (temp->isValid()) return Fs::packFolder(listing, zipPath, *stop, report);
            Fs::FolderPack failed;
            failed.error = Fs::FolderError::WriteFailed;
            return failed;
        },
        [this, job, convId, isGroup, localId, cliMsgId, before, ts, zipPath, wire, gen](const Fs::FolderPack& pack) {
            if (!job) return;
            if (gen != m_logoutGen) {
                job->finish();
                return;
            }
            job->packing = false;
            if (*job->stop || pack.error == Fs::FolderError::Cancelled) {
                job->finish();
                settleAttachment(convId, localId, before, ts, false, {}, ZaloSession::kUploadCancelled, 0);
                return;
            }
            if (pack.error != Fs::FolderError::None) {
                job->finish();
                m_files->endUpload(localId);
                m_messageModel->setStatus(convId, localId, QStringLiteral("failed"));
                emit notice(folderProblemText(pack.error, pack.culprit));
                return;
            }
            const qint64 ttl = m_conversationActions->conversationAutoDelete(convId);
            m_apiClient->session()->sendAttachment(convId, isGroup, zipPath, QString(),
                [this, job, convId, localId, before, ts](bool ok, const QJsonValue& reply, const QString& error, int code) {
                    if (job) job->finish();
                    settleAttachment(convId, localId, before, ts, ok, reply, error, code);
                }, cliMsgId, ttl, wire, [this, localId](double ratio) {
                    m_files->setUploadProgress(localId, ratio >= 1.0 ? 1.0 : kFolderPackShare + ratio * (1.0 - kFolderPackShare));
                });
        });
}

}
