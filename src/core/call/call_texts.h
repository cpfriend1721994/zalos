#pragma once

#include <QtQml/qqmlregistration.h>

#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>

Q_MOC_INCLUDE("call_bridge.h")

namespace Zalos::Core::Call {

class CallBridge;

struct CallNotice {
    QString code;
    QString inviter;
    double count{0};
    double duration{0};
    QStringList names;
};

QString callStatusText(const CallNotice& notice, bool english);
QString callPhaseText(const QString& phase, bool video, bool group, const CallNotice& status, bool english);
QString callNoticeText(const QString& phase, const CallNotice& notice, bool english);

class CallTexts : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(CallTexts)
    Q_PROPERTY(Zalos::Core::Call::CallBridge* calls READ calls WRITE setCalls NOTIFY callsChanged FINAL)
    Q_PROPERTY(bool english READ english WRITE setEnglish NOTIFY englishChanged FINAL)
    Q_PROPERTY(QString phaseText READ phaseText NOTIFY phaseTextChanged FINAL)
    Q_PROPERTY(QString noticeText READ noticeText NOTIFY noticeTextChanged FINAL)

public:
    explicit CallTexts(QObject* parent = nullptr);
    ~CallTexts() override;

    CallBridge* calls() const;
    void setCalls(CallBridge* calls);
    bool english() const { return m_english; }
    void setEnglish(bool english);
    QString phaseText() const { return m_phaseText; }
    QString noticeText() const { return m_noticeText; }

signals:
    void callsChanged();
    void englishChanged();
    void phaseTextChanged();
    void noticeTextChanged();

private:
    void refresh();

    QPointer<CallBridge> m_calls;
    bool m_english{true};
    QString m_phaseText;
    QString m_noticeText;
};

}
