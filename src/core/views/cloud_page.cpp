#include "views/cloud_page.h"

#include "models/cloud_items_model.h"
#include "network/zalo_client.h"
#include "platform/language.h"

#include <utility>

namespace Zalos::Core::Views {

using Models::CloudItemsModel;
using Network::ZaloClient;
using Platform::L;
using Platform::PhrasePair;

namespace {

constexpr PhrasePair kTabs[] = {
    {"Tất cả", "All"},
    {"Ảnh", "Photos"},
    {"Video", "Videos"},
    {"File", "Files"},
    {"Link", "Links"},
    {"Tin nhắn thoại", "Voice messages"},
    {"Bản đồ", "Map"},
    {"Ngân hàng", "Bank"},
};

constexpr PhrasePair kSorts[] = {
    {"Mới nhất", "Newest"},
    {"Cũ nhất", "Oldest"},
    {"Tên (A–Z)", "Name (A–Z)"},
    {"Dung lượng (lớn nhất)", "Size (largest)"},
    {"Dung lượng (nhỏ nhất)", "Size (smallest)"},
};

}

CloudPage::CloudPage(QObject* parent) : RowListModel(parent), m_client(ZaloClient::s_instance) {
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, [this] {
        refreshTabs();
        emit languageChanged();
        emit changed();
    });
    if (m_client) {
        connect(m_client->cloudItems(), &CloudItemsModel::countsChanged, this, &CloudPage::refreshTabs);
        connect(m_client->cloudItems(), &CloudItemsModel::viewChanged, this, &CloudPage::changed);
        connect(m_client, &ZaloClient::syncStateChanged, this, &CloudPage::changed);
        connect(m_client, &ZaloClient::historyLoadingChanged, this, &CloudPage::changed);
    }
    refreshTabs();
}

std::span<const Models::RowColumn> CloudPage::columns() const {
    static constexpr Models::RowColumn kColumns[] = {Models::column<&Row::label>("label")};
    return kColumns;
}

void CloudPage::refreshTabs() {
    const QList<int> counts = m_client ? m_client->cloudItems()->tabCounts() : QList<int>();
    QList<Row> rows;
    rows.reserve(qsizetype(std::size(kTabs)));
    for (const PhrasePair& tab : kTabs) {
        const qsizetype at = rows.size();
        rows.append({QString::number(at), QStringLiteral("%1 (%2)").arg(tab.now()).arg(counts.value(at))});
    }
    applyRows(m_rows, std::move(rows));
}

QStringList CloudPage::sorts() const {
    QStringList out;
    for (const PhrasePair& sort : kSorts) out.append(sort.now());
    return out;
}

bool CloudPage::loading() const {
    return m_client && (m_client->isSyncing() || m_client->isLoadingHistory());
}

bool CloudPage::filtered() const {
    return m_client && m_client->cloudItems()->sourceCount() > 0;
}

QString CloudPage::emptyTitle() const {
    if (loading()) return L("Đang tải Tài liệu của tôi…", "Loading My Documents…");
    return filtered() ? L("Không có mục phù hợp", "No matching items")
                      : L("Chưa có dữ liệu trong Tài liệu của tôi", "My Documents is empty");
}

QString CloudPage::emptyHint() const {
    if (loading()) return {};
    return filtered() ? L("Thử từ khóa khác hoặc chọn loại khác.", "Try another search or filter.")
                      : L("Gửi hình ảnh, tài liệu hoặc liên kết vào Tài liệu của tôi để lưu trữ và truy cập mọi lúc.",
                          "Send photos, files, or links to My Documents to access them anytime.");
}

QString CloudPage::emptyAction() const {
    return loading() || filtered() ? QString() : L("Mở hội thoại Tài liệu của tôi", "Open My Documents chat");
}

}
