#pragma once

#include <QVariantList>

#include <functional>

#include "session_service.h"

class QTimer;

namespace Zalos::Core::Network {

class QrLogin : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS

    Q_PROPERTY(QString imageUrl READ imageUrl NOTIFY codeChanged FINAL)
    Q_PROPERTY(int secondsRemaining READ secondsRemaining NOTIFY timerTick FINAL)
    Q_PROPERTY(int size READ size NOTIFY matrixChanged FINAL)
    Q_PROPERTY(QString renderedUrl READ renderedUrl NOTIFY matrixChanged FINAL)
    Q_PROPERTY(int step READ step NOTIFY stepChanged FINAL)
    Q_PROPERTY(QString scannedUserName READ scannedUserName NOTIFY stepChanged FINAL)
    Q_PROPERTY(QString scannedUserAvatar READ scannedUserAvatar NOTIFY stepChanged FINAL)

public:
    struct Hooks : ServiceHooks {
        std::function<bool()> isLoggedIn;
        std::function<bool()> isLoggingIn;
        std::function<void()> requestCode;
    };

    explicit QrLogin(Hooks hooks, QObject* parent = nullptr);

    QString imageUrl() const { return m_imageUrl; }
    int secondsRemaining() const { return m_secondsRemaining; }
    int size() const { return m_size; }
    QVariantList matrix() const { return m_matrix; }
    QString renderedUrl() const { return m_renderedUrl; }
    int step() const { return m_step; }
    QString scannedUserName() const { return m_scannedUserName; }
    QString scannedUserAvatar() const { return m_scannedUserAvatar; }

    void startTimer();
    void showCode(const QString& imageUrl, const QString& token);
    void showScanned(const QString& name, const QString& avatar);
    void dropImage();
    void reset();

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void cancelScan();

signals:
    void codeChanged();
    void timerTick();
    void matrixChanged();
    void stepChanged();

private:
    void generateMatrix();
    void clearScan();

    Hooks m_hooks;
    QString m_imageUrl;
    QString m_codeData;
    int m_secondsRemaining;
    int m_size{0};
    QVariantList m_matrix;
    QString m_renderedUrl;
    int m_step{0};
    QString m_scannedUserName;
    QString m_scannedUserAvatar;
    QTimer* m_timer{nullptr};
};

}
