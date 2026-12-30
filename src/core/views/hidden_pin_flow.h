#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Network { class ZaloClient; }

namespace Zalos::Core::Views {

class HiddenPinFlow : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(HiddenPinFlow)
    Q_PROPERTY(bool english READ english WRITE setEnglish NOTIFY englishChanged FINAL)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)
    Q_PROPERTY(Step step READ step NOTIFY stepChanged FINAL)
    Q_PROPERTY(bool pinStep READ pinStep NOTIFY stepChanged FINAL)
    Q_PROPERTY(QString title READ title NOTIFY textChanged FINAL)
    Q_PROPERTY(QString body READ body NOTIFY textChanged FINAL)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged FINAL)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged FINAL)

public:
    enum Step {
        NoStep = 0,
        IntroStep,
        SetPinStep,
        ConfirmPinStep,
        HideStep,
        OpenStep,
        UnhideStep,
        ConfirmUnhideStep,
        HiddenStep,
        OldPinStep,
        NewPinStep,
        ConfirmNewPinStep,
        ResetStep,
    };
    Q_ENUM(Step)

    explicit HiddenPinFlow(QObject* parent = nullptr);

    bool english() const { return m_english; }
    void setEnglish(bool english);
    bool active() const { return m_active; }
    void setActive(bool active);
    Step step() const { return m_step; }
    bool pinStep() const;
    QString title() const;
    QString body() const;
    QString error() const { return m_error; }
    bool busy() const { return m_busy; }

    Q_INVOKABLE bool start(const QString& flow, const QString& convId, const QString& convName, bool bypass);
    Q_INVOKABLE void submit(const QString& pin);
    Q_INVOKABLE void choosePin();
    Q_INVOKABLE void confirmUnhide();
    Q_INVOKABLE void resetPin();

signals:
    void englishChanged();
    void activeChanged();
    void stepChanged();
    void textChanged();
    void errorChanged();
    void busyChanged();
    void stepEntered();
    void rejected();
    void closeRequested();

private:
    QString text(const char* vi, const char* en) const { return QString::fromUtf8(m_english ? en : vi); }
    Step firstStep(bool bypass) const;
    void enterStep(Step step);
    void confirmPin(const QString& pin);
    void runVerified();
    void beginOp(const QString& op);
    void finishOp(const QString& op, bool ok);
    void finishHide(bool ok);
    void finishPin(bool ok);
    void finishWithNotice(const QString& notice);
    void reject(const QString& message);
    void rejectPin();
    void setError(const QString& error);
    void setBusy(bool busy);

    QPointer<Network::ZaloClient> m_client;
    QString m_flow;
    QString m_convId;
    QString m_convName;
    QString m_firstPin;
    QString m_pendingOp;
    QString m_error;
    Step m_step{NoStep};
    bool m_english{false};
    bool m_active{false};
    bool m_busy{false};
};

}
