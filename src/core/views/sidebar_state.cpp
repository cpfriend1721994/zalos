#include "views/sidebar_state.h"

#include "models/conversation_model.h"
#include "network/zalo_client.h"
#include "platform/language.h"
#include "views/label_views.h"

#include <QQuickWindow>

#include <algorithm>

namespace Zalos::Core::Views {

using Models::ConversationModel;
using Network::ZaloClient;
using Platform::L;

namespace {

constexpr int kContain = 4;

}

SidebarState::SidebarState(QObject* parent) : QObject(parent), m_client(ZaloClient::s_instance) {
    auto& language = Platform::Language::instance();
    connect(&language, &Platform::Language::changed, this, &SidebarState::bannerChanged);
    connect(&language, &Platform::Language::changed, this, &SidebarState::emptyChanged);
    connect(&language, &Platform::Language::changed, this, &SidebarState::filterChanged);
    if (!m_client) return;
    connect(m_client, &ZaloClient::connectionPausedChanged, this, &SidebarState::bannerChanged);
    connect(m_client, &ZaloClient::connectionStateChanged, this, &SidebarState::bannerChanged);
    connect(m_client, &ZaloClient::loginStateChanged, this, &SidebarState::bannerChanged);
    connect(m_client, &ZaloClient::offlineModeChanged, this, &SidebarState::bannerChanged);
    connect(m_client, &ZaloClient::syncStateChanged, this, &SidebarState::bannerChanged);
    connect(m_client, &ZaloClient::syncStateChanged, this, &SidebarState::emptyChanged);
    const ConversationModel* model = m_client->conversationModel();
    connect(model, &ConversationModel::filterChanged, this, &SidebarState::emptyChanged);
    connect(model, &ConversationModel::filterChanged, this, &SidebarState::filterChanged);
    connect(m_client->labelRows(), &LabelRowsView::changed, this, &SidebarState::filterChanged);
}

bool SidebarState::paused() const {
    return m_client && m_client->connectionPaused() && m_client->isLoggedIn() && !m_client->isOfflineMode();
}

bool SidebarState::live() const {
    return m_client && m_client->isConnected() && !paused();
}

bool SidebarState::bannerShown() const {
    if (!m_client) return false;
    return m_client->isOfflineMode() || (m_client->isLoggedIn() && (!live() || m_client->isSyncing()));
}

QString SidebarState::bannerText() const {
    if (!m_client) return {};
    if (m_client->isOfflineMode())
        return L("Ngoại tuyến · đang xem tin đã lưu trên máy", "Offline · showing messages saved on this computer");
    if (paused()) return L("Tạm dừng vì Zalo đang mở ở nơi khác", "Paused because Zalo is open elsewhere");
    return m_client->isConnected() ? L("Đang đồng bộ tin nhắn…", "Syncing messages…")
                                   : L("Đang kết nối máy chủ…", "Connecting to server…");
}

QString SidebarState::emptyIcon() const {
    return m_client && !m_client->conversationModel()->searchQuery().isEmpty() ? QStringLiteral("search") : QStringLiteral("chat");
}

QString SidebarState::emptyTitle() const {
    if (!m_client) return {};
    if (m_client->isSyncing()) return L("Đang tải danh sách trò chuyện…", "Loading conversations…");
    const ConversationModel* model = m_client->conversationModel();
    if (!model->searchQuery().isEmpty()) return L("Không tìm thấy kết quả phù hợp", "No matching results");
    if (model->viewMode() == QLatin1String("archived")) return L("Không có hội thoại trong mục khác", "No conversations in other");
    if (model->viewMode() == QLatin1String("direct")) return L("Không có tin nhắn trực tiếp", "No direct messages");
    if (model->activeCategory() == QLatin1String("unread")) return L("Không có tin nhắn chưa đọc", "No unread messages");
    return L("Chưa có cuộc trò chuyện nào", "No conversations yet");
}

QString SidebarState::emptyHint() const {
    if (!m_client || m_client->isSyncing()) return {};
    if (m_client->conversationModel()->searchQuery().isEmpty())
        return L("Bấm biểu tượng thêm bạn ở trên để bắt đầu trò chuyện", "Use the add-friend button above to start chatting");
    return m_lookupEligible ? QString()
                            : L("Nhập số điện thoại hoặc @username để tìm người mới trên Zalo.",
                                "Enter a phone number or @username to find new people on Zalo.");
}

bool SidebarState::typeFiltered() const {
    return m_client && m_client->conversationModel()->typeFilter() != QLatin1String("all");
}

QString SidebarState::typeTip() const {
    const QString type = m_client ? m_client->conversationModel()->typeFilter() : QString();
    if (type == QLatin1String("group")) return L("Phân loại hội thoại: Chỉ hội thoại nhóm", "Conversation filter: Groups only");
    if (type == QLatin1String("direct")) return L("Phân loại hội thoại: Chỉ hội thoại cá nhân", "Conversation filter: Direct chats only");
    if (type == QLatin1String("friend")) return L("Phân loại hội thoại: Chỉ hội thoại bạn bè", "Conversation filter: Friends only");
    if (type == QLatin1String("stranger")) return L("Phân loại hội thoại: Chỉ hội thoại người lạ", "Conversation filter: Strangers only");
    return L("Phân loại hội thoại", "Filter conversations");
}

const LabelView* SidebarState::label() const {
    return m_client ? m_client->labelRows()->labelById(m_client->conversationModel()->labelFilter()) : nullptr;
}

bool SidebarState::labelFiltered() const {
    const LabelView* view = label();
    return view && !view->text().isEmpty();
}

bool SidebarState::labelHasColor() const {
    const LabelView* view = label();
    return view && view->hasColor();
}

QColor SidebarState::labelColor() const {
    const LabelView* view = label();
    return view ? view->dotColor() : QColor(Qt::transparent);
}

QString SidebarState::labelTip() const {
    return labelFiltered() ? L("Thẻ: ", "Label: ") + label()->text() : L("Phân loại thẻ", "Filter by label");
}

ConversationListDriver::ConversationListDriver(QObject* parent) : QObject(parent), m_client(ZaloClient::s_instance) {}

void ConversationListDriver::setList(QQuickItem* list) {
    if (m_list == list) return;
    m_list = list;
    emit listChanged();
}

void ConversationListDriver::componentComplete() {
    if (!m_client) return;
    const ConversationModel* model = m_client->conversationModel();
    connect(model, &ConversationModel::rowsInserted, this, [this](const QModelIndex&, int first) { keepTop(first); });
    connect(model, &ConversationModel::rowsMoved, this,
            [this](const QModelIndex&, int, int, const QModelIndex&, int row) { keepTop(row); });
    connect(model, &ConversationModel::rowsRemoved, this, &ConversationListDriver::syncAnchor);
    connect(model, &ConversationModel::layoutChanged, this, &ConversationListDriver::syncAnchor);
    connect(model, &ConversationModel::modelReset, this, &ConversationListDriver::syncAnchor);
    connect(m_client, &ZaloClient::currentConversationChanged, this, [this]() {
        showRow(currentRow());
        syncAnchor();
    });
    syncAnchor();
}

int ConversationListDriver::listCount() const {
    return m_list ? m_list->property("count").toInt() : 0;
}

int ConversationListDriver::currentRow() const {
    return m_client->conversationModel()->rowOfConversation(m_client->currentConversationId());
}

void ConversationListDriver::syncAnchor() {
    if (m_list) m_list->setProperty("anchorRow", currentRow());
}

void ConversationListDriver::showRow(int row) {
    if (row < 0 || row >= listCount()) return;
    QMetaObject::invokeMethod(m_list, "positionViewAtIndex", Q_ARG(int, row), Q_ARG(int, kContain));
}

void ConversationListDriver::keepTop(int changedRow) {
    syncAnchor();
    if (changedRow != 0 || !m_pinnedToTop || m_topQueued) return;
    m_topQueued = true;
    QMetaObject::invokeMethod(this, [this]() {
        m_topQueued = false;
        if (m_list) QMetaObject::invokeMethod(m_list, "positionViewAtBeginning");
    }, Qt::QueuedConnection);
}

void ConversationListDriver::selectRow(int row) {
    const int rows = listCount();
    if (rows <= 0 || !m_client) return;
    const int shown = std::clamp(row, 0, rows - 1);
    showRow(shown);
    m_client->openConversationAtRow(shown);
}

void ConversationListDriver::scrollEnded() {
    if (m_list) m_pinnedToTop = m_list->property("atYBeginning").toBool();
}

void ConversationListDriver::claimIdleFocus() {
    if (!m_list || !m_list->isVisible() || !m_list->window()) return;
    const QQuickItem* current = m_list->window()->activeFocusItem();
    if (!current || current == m_list->window()->contentItem()) m_list->forceActiveFocus();
}

}
