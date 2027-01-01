#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Network { class ZaloClient; }

namespace Zalos::Core::Views {

class MediaPickerState : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(MediaPickerState)
    Q_PROPERTY(bool showingHello READ showingHello NOTIFY stickersChanged FINAL)
    Q_PROPERTY(QString stickerHeader READ stickerHeader NOTIFY stickersChanged FINAL)
    Q_PROPERTY(QString stickerEmpty READ stickerEmpty NOTIFY stickersChanged FINAL)
    Q_PROPERTY(QString packText READ packText NOTIFY stickersChanged FINAL)
    Q_PROPERTY(QString packTip READ packTip NOTIFY stickersChanged FINAL)
    Q_PROPERTY(QString gifEmpty READ gifEmpty NOTIFY gifsChanged FINAL)

public:
    explicit MediaPickerState(QObject* parent = nullptr);

    bool showingHello() const;
    QString stickerHeader() const;
    QString stickerEmpty() const;
    QString packText() const;
    QString packTip() const;
    QString gifEmpty() const;

    Q_INVOKABLE void loadHello() const;

signals:
    void stickersChanged();
    void gifsChanged();

private:
    bool nothingPicked() const;

    QPointer<Network::ZaloClient> m_client;
};

}
