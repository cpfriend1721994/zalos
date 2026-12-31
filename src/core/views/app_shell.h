#pragma once

#include <QList>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QString>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include "models/row_list_model.h"

#include <chrono>

Q_MOC_INCLUDE("platform/window_state_keeper.h")

namespace Zalos::Core::Network { class ZaloClient; }
namespace Zalos::Core::Platform { class WindowStateKeeper; }

namespace Zalos::Core::Views {

struct CommandSpec;

class AppCommands : public Models::RowListModel {
    Q_OBJECT
    QML_ANONYMOUS

public:
    explicit AppCommands(QObject* parent = nullptr);

    bool zoomBlocked() const { return m_zoomBlocked; }
    void setZoomBlocked(bool blocked);
    Q_INVOKABLE void run(int row);

signals:
    void cyclePaneRequested();
    void hideRequested();
    void quitRequested();
    void zoomRequested(int delta);

private:
    struct Row {
        QString id;
        QString command;
        bool live{false};
        bool operator==(const Row& other) const = default;
    };

    int rowTotal() const override { return int(m_rows.size()); }
    const void* rowAt(int row) const override { return &m_rows.at(row); }
    std::span<const Models::RowColumn> columns() const override;
    bool live(const CommandSpec& spec) const;
    void refresh();
    void runAction(const CommandSpec& spec);

    QPointer<Network::ZaloClient> m_client;
    QList<Row> m_rows;
    bool m_zoomBlocked{false};
};

class AppShell : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(AppShell)
    Q_PROPERTY(Zalos::Core::Platform::WindowStateKeeper* keeper MEMBER m_keeper NOTIFY keeperChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::AppCommands* commands READ commands CONSTANT FINAL)
    Q_PROPERTY(bool zoomBlocked READ zoomBlocked WRITE setZoomBlocked NOTIFY zoomBlockedChanged FINAL)
    Q_PROPERTY(bool inCall MEMBER m_inCall NOTIFY inCallChanged FINAL)
    Q_PROPERTY(bool forceQuit MEMBER m_forceQuit NOTIFY forceQuitChanged FINAL)
    Q_PROPERTY(QString noticeText READ noticeText NOTIFY noticeChanged FINAL)
    Q_PROPERTY(bool noticeShown READ noticeShown NOTIFY noticeChanged FINAL)

public:
    explicit AppShell(QObject* parent = nullptr);

    AppCommands* commands() { return &m_commands; }
    bool zoomBlocked() const { return m_commands.zoomBlocked(); }
    void setZoomBlocked(bool blocked);
    QString noticeText() const { return m_noticeText; }
    bool noticeShown() const { return m_noticeShown; }

    Q_INVOKABLE bool mayClose();
    Q_INVOKABLE bool holdsFocus(QQuickItem* pane) const;

signals:
    void keeperChanged();
    void zoomBlockedChanged();
    void inCallChanged();
    void forceQuitChanged();
    void noticeChanged();
    void callShrinkRequested();
    void cyclePaneRequested();

private:
    void applyZoom(int delta);
    void showNotice(const QString& text, std::chrono::milliseconds time);
    void hide();
    void hideForCall();
    void quit();

    QPointer<Network::ZaloClient> m_client;
    Platform::WindowStateKeeper* m_keeper{nullptr};
    AppCommands m_commands;
    QTimer m_noticeTimer;
    QString m_noticeText;
    bool m_noticeShown{false};
    bool m_inCall{false};
    bool m_forceQuit{false};
};

}
