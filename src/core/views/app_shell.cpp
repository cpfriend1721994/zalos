#include "views/app_shell.h"

#include "network/app_preferences.h"
#include "network/voice_dictation.h"
#include "network/zalo_client.h"
#include "platform/app_lock.h"
#include "platform/language.h"
#include "platform/screenshot_service.h"
#include "platform/ui_state.h"
#include "platform/window_state_keeper.h"

#include <QGuiApplication>
#include <QQuickWindow>

#include <chrono>
#include <iterator>

namespace Zalos::Core::Views {

using namespace std::chrono_literals;
using Network::ZaloClient;

struct CommandSpec {
    enum class Live { Always, InShell, InChat, Zoom, CanLock, Help };
    enum class Run { AntiPeeking, StepChat, CyclePane, OpenPinned, Dictate, Lock, Hide, Screenshot, ScreenshotWindow, Help, Quit, Zoom };

    const char* command;
    Run run;
    Live live{Live::InShell};
    int value{0};
};

namespace {

using Live = CommandSpec::Live;
using Run = CommandSpec::Run;

constexpr CommandSpec kCommands[] = {
    {"privacy.antiPeeking", Run::AntiPeeking},
    {"chat.next", Run::StepChat, Live::InShell, 1},
    {"chat.previous", Run::StepChat, Live::InShell, -1},
    {"chat.nextPane", Run::CyclePane, Live::InChat},
    {"chat.previousPane", Run::CyclePane, Live::InChat},
    {"chat.pinned1", Run::OpenPinned, Live::InShell, 1},
    {"chat.pinned2", Run::OpenPinned, Live::InShell, 2},
    {"chat.pinned3", Run::OpenPinned, Live::InShell, 3},
    {"chat.pinned4", Run::OpenPinned, Live::InShell, 4},
    {"chat.pinned5", Run::OpenPinned, Live::InShell, 5},
    {"composer.voice", Run::Dictate, Live::InChat},
    {"app.lock", Run::Lock, Live::CanLock},
    {"app.hide", Run::Hide, Live::Always},
    {"app.screenshot", Run::Screenshot},
    {"app.screenshotWindow", Run::ScreenshotWindow},
    {"app.shortcuts", Run::Help, Live::Help},
    {"app.quit", Run::Quit, Live::Always},
    {"app.zoomIn", Run::Zoom, Live::Zoom, 1},
    {"app.zoomOut", Run::Zoom, Live::Zoom, -1},
    {"app.zoomReset", Run::Zoom, Live::Zoom, 0},
};

}

AppCommands::AppCommands(QObject* parent) : RowListModel(parent), m_client(ZaloClient::s_instance) {
    refresh();
    if (!m_client) return;
    connect(m_client, &ZaloClient::loginStateChanged, this, &AppCommands::refresh);
    connect(m_client, &ZaloClient::offlineModeChanged, this, &AppCommands::refresh);
    connect(m_client, &ZaloClient::currentConversationChanged, this, &AppCommands::refresh);
    connect(m_client->appLock(), &Platform::AppLock::lockedChanged, this, &AppCommands::refresh);
    connect(m_client->appLock(), &Platform::AppLock::passcodeChanged, this, &AppCommands::refresh);
    connect(m_client->ui(), &Platform::UiState::modalStateChanged, this, &AppCommands::refresh);
    connect(m_client->ui(), &Platform::UiState::shortcutsHelpChanged, this, &AppCommands::refresh);
}

std::span<const Models::RowColumn> AppCommands::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Row::command>("command"),
        Models::column<&Row::live>("live"),
    };
    return kColumns;
}

void AppCommands::setZoomBlocked(bool blocked) {
    if (m_zoomBlocked == blocked) return;
    m_zoomBlocked = blocked;
    refresh();
}

bool AppCommands::live(const CommandSpec& spec) const {
    if (spec.live == Live::Always) return true;
    if (spec.live == Live::Zoom) return !m_zoomBlocked;
    if (!m_client || m_client->appLock()->locked()) return false;
    if (spec.live == Live::CanLock) return m_client->appLock()->hasPasscode();
    const bool inShell = (m_client->isLoggedIn() || m_client->isOfflineMode()) && !m_client->ui()->anyModalOpen();
    if (spec.live == Live::Help) return inShell || m_client->ui()->showShortcutsHelp();
    return inShell && (spec.live != Live::InChat || !m_client->currentConversationId().isEmpty());
}

void AppCommands::refresh() {
    QList<Row> rows;
    rows.reserve(std::size(kCommands));
    for (const CommandSpec& spec : kCommands) {
        const QString command = QString::fromLatin1(spec.command);
        rows.append({command, command, live(spec)});
    }
    applyRows(m_rows, std::move(rows));
}

void AppCommands::run(int row) {
    if (row >= 0 && row < int(std::size(kCommands)) && live(kCommands[row])) runAction(kCommands[row]);
}

void AppCommands::runAction(const CommandSpec& spec) {
    if (spec.run == Run::Hide) return emit hideRequested();
    if (spec.run == Run::Quit) return emit quitRequested();
    if (spec.run == Run::Zoom) return emit zoomRequested(spec.value);
    if (!m_client) return;
    auto* const settings = m_client->settings();
    auto* const ui = m_client->ui();
    switch (spec.run) {
    case Run::AntiPeeking: settings->setAntiPeeking(!settings->antiPeeking()); break;
    case Run::StepChat: m_client->selectAdjacentConversation(spec.value); break;
    case Run::CyclePane: emit cyclePaneRequested(); break;
    case Run::OpenPinned: m_client->openPinnedConversation(spec.value); break;
    case Run::Dictate:
        if (!m_client->dictation()->finish()) m_client->dictation()->start();
        break;
    case Run::Lock: m_client->appLock()->lock(); break;
    case Run::Screenshot: m_client->requestScreenshot(false); break;
    case Run::ScreenshotWindow: m_client->screenshot()->captureZalosWindow(); break;
    case Run::Help: ui->setShowShortcutsHelp(!ui->showShortcutsHelp()); break;
    case Run::Hide:
    case Run::Quit:
    case Run::Zoom: break;
    }
}

AppShell::AppShell(QObject* parent) : QObject(parent), m_client(ZaloClient::s_instance) {
    m_noticeTimer.setSingleShot(true);
    connect(&m_noticeTimer, &QTimer::timeout, this, [this]() {
        m_noticeShown = false;
        emit noticeChanged();
    });
    connect(&m_commands, &AppCommands::zoomRequested, this, &AppShell::applyZoom);
    connect(&m_commands, &AppCommands::hideRequested, this, &AppShell::hide);
    connect(&m_commands, &AppCommands::quitRequested, this, &AppShell::quit);
    connect(&m_commands, &AppCommands::cyclePaneRequested, this, &AppShell::cyclePaneRequested);
    if (!m_client) return;
    connect(m_client, &ZaloClient::notice, this, [this](const QString& text) { showNotice(text, 4s); });
    connect(m_client, &ZaloClient::interfaceZoomRequested, this, &AppShell::applyZoom);
    connect(m_client, &ZaloClient::hideWindowRequested, this, &AppShell::hideForCall);
    connect(m_client, &ZaloClient::requestHideForScreenshot, this, [this]() {
        if (m_keeper) m_keeper->hideForScreenshot();
    });
    connect(m_client, &ZaloClient::requestRestoreAfterScreenshot, this, [this]() {
        if (m_keeper) m_keeper->restoreAfterScreenshot();
    });
}

void AppShell::setZoomBlocked(bool blocked) {
    if (zoomBlocked() == blocked) return;
    m_commands.setZoomBlocked(blocked);
    emit zoomBlockedChanged();
}

void AppShell::showNotice(const QString& text, std::chrono::milliseconds time) {
    m_noticeText = text;
    m_noticeShown = true;
    emit noticeChanged();
    m_noticeTimer.start(time);
}

void AppShell::applyZoom(int delta) {
    if (zoomBlocked() || !m_client) return;
    auto* const settings = m_client->settings();
    const int percent = delta == 0 ? settings->resetInterfaceScale() : settings->stepInterfaceScale(delta);
    showNotice(Platform::L("Tỉ lệ giao diện: %1%", "Interface scale: %1%").arg(percent), 1400ms);
}

void AppShell::hide() {
    if (!m_keeper) return;
    if (m_client && m_client->trayAvailable()) m_keeper->hideToTray();
    else if (m_keeper->window()) m_keeper->window()->showMinimized();
}

void AppShell::hideForCall() {
    if (!m_keeper) return;
    if (!m_client->trayAvailable()) {
        m_keeper->record();
        emit callShrinkRequested();
    }
    hide();
}

void AppShell::quit() {
    m_forceQuit = true;
    emit forceQuitChanged();
    QCoreApplication::quit();
}

bool AppShell::mayClose() {
    if (m_forceQuit || !m_keeper || !m_client) return true;
    m_keeper->record();
    if (m_inCall) {
        hideForCall();
        return false;
    }
    if (!m_client->settings()->closeToTray() || !m_client->trayAvailable()) return true;
    m_keeper->hideToTray();
    return false;
}

bool AppShell::holdsFocus(QQuickItem* pane) const {
    const QQuickItem* item = pane && pane->window() ? pane->window()->activeFocusItem() : nullptr;
    return item && (item == pane || pane->isAncestorOf(item));
}

}
