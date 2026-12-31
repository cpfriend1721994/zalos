#include "network/backup_plan.h"

#include "network/file_transfers.h"
#include "network/zalo_client.h"
#include "offline/data_transfer.h"
#include "platform/language.h"
#include "platform/storage_manager.h"

#include <QDateTime>

namespace Zalos::Core::Network {

using Platform::L;

namespace {

struct KindSpec {
    const char* id;
    const char* glyph;
    const char* vi;
    const char* en;
};

constexpr KindSpec kKinds[] = {
    {"expMessagesTile", "chat", "Tin nhắn", "Messages"}, {"expPhotosTile", "image", "Ảnh", "Photos"},
    {"expVideosTile", "video", "Video", "Videos"},       {"expFilesTile", "file", "Tệp", "Files"},
    {"expVoiceTile", "mic", "Tin thoại", "Voice"},
};
constexpr unsigned kEverything = (1U << std::size(kKinds)) - 1U;
constexpr int kLastStep = 3;

}

BackupPlan::BackupPlan(QObject* parent) : RowListModel(parent), m_client(ZaloClient::s_instance), m_picked(kEverything) {
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &BackupPlan::refresh);
    if (m_client) {
        const Offline::DataTransfer* transfer = m_client->dataTransfer();
        connect(transfer, &Offline::DataTransfer::estimateChanged, this, &BackupPlan::refresh);
        connect(transfer, &Offline::DataTransfer::stateChanged, this, &BackupPlan::changed);
        connect(transfer, &Offline::DataTransfer::exportFinished, this,
                [this](bool ok, const QString&, const QString& message) { finish(ok, message); });
    }
    refresh();
}

std::span<const Models::RowColumn> BackupPlan::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Row::id>("name"),       Models::column<&Row::glyph>("glyph"),   Models::column<&Row::label>("label"),
        Models::column<&Row::caption>("caption"), Models::column<&Row::picked>("picked"),
    };
    return kColumns;
}

QString BackupPlan::sizeText(unsigned kinds) const {
    if (!m_client) return {};
    const auto has = [kinds](int row) { return ((kinds >> row) & 1U) != 0; };
    return m_client->storage()->formatBytes(m_client->dataTransfer()->estimatedBytes(has(0), has(1), has(2), has(3), has(4)));
}

void BackupPlan::refresh() {
    QList<Row> rows;
    for (int i = 0; i < int(std::size(kKinds)); ++i) {
        const KindSpec& kind = kKinds[i];
        rows.append({QString::fromLatin1(kind.id), QString::fromLatin1(kind.glyph), L(kind.vi, kind.en), sizeText(1U << i), isPicked(i)});
    }
    applyRows(m_rows, std::move(rows));
    emit changed();
}

void BackupPlan::pick(int row, bool picked) {
    if (row < 0 || row >= m_rows.size() || isPicked(row) == picked) return;
    m_picked ^= 1U << row;
    refresh();
}

void BackupPlan::setToPc(bool toPc) {
    if (m_wantsPc == toPc) return;
    m_wantsPc = toPc;
    emit changed();
}

bool BackupPlan::canContinue() const {
    return anyPicked() && (m_step < kLastStep || running() || done() || (m_client && !m_client->dataTransfer()->busy()));
}

QString BackupPlan::stepText() const {
    switch (m_step) {
    case 1: return L("Bước 1/3: Chọn nội dung", "Step 1 of 3: Choose what to back up");
    case 2: return L("Bước 2/3: Chọn ứng dụng sẽ mở tệp", "Step 2 of 3: Choose the app that will open it");
    default: return L("Bước 3/3: Lưu tệp", "Step 3 of 3: Save the file");
    }
}

QString BackupPlan::continueText() const {
    if (m_step < kLastStep) return L("Tiếp tục", "Continue");
    if (done()) return L("Xong", "Done");
    return running() ? L("Đóng", "Close") : L("Chọn chỗ lưu…", "Choose where to save…");
}

QString BackupPlan::pickedNames() const {
    QStringList names;
    for (const Row& row : m_rows) {
        if (row.picked) names << row.label;
    }
    return names.join(QStringLiteral(", "));
}

void BackupPlan::goTo(int step) {
    m_phase = Phase::Idle;
    m_resultText.clear();
    m_step = step;
    emit changed();
}

void BackupPlan::restart() {
    goTo(1);
    if (m_client) m_client->dataTransfer()->refreshEstimateAsync();
}

bool BackupPlan::advance() {
    if (m_step >= kLastStep) return false;
    goTo(m_step + 1);
    return true;
}

void BackupPlan::goBack() {
    if (m_step > 1) goTo(m_step - 1);
}

void BackupPlan::begin() {
    m_resultText.clear();
    m_phase = Phase::Running;
    emit changed();
}

void BackupPlan::exportTo(const QString& path) {
    if (!m_client) return;
    begin();
    const auto start = toPc() ? &Offline::DataTransfer::startPcBackupExport : &Offline::DataTransfer::startExport;
    (m_client->dataTransfer()->*start)(path, isPicked(0), isPicked(1), isPicked(2), isPicked(3), isPicked(4));
}

QString BackupPlan::suggestedFile() const {
    if (!m_client) return {};
    const QString name = toPc() ? QStringLiteral("backup_zalo_%1.zl.zip").arg(QDateTime::currentDateTime().toString(QStringLiteral("dd_MM_yyyy")))
                                : QStringLiteral("zalos-backup.zbak");
    return m_client->files()->fileUrl(name);
}

void BackupPlan::finish(bool ok, const QString& message) {
    if (!running()) return;
    m_phase = ok ? Phase::Done : Phase::Failed;
    m_resultText = message;
    emit changed();
}

}
