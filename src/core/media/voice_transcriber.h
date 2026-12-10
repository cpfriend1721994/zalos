#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

namespace Zalos::Core::Media {

class VoiceTranscriber : public QObject {
    Q_OBJECT

public:
    explicit VoiceTranscriber(QObject* parent = nullptr);

    static QStringList commandFor(const QString& configured, const QString& audioPath);
    static QString transcriptFrom(const QByteArray& output);

    void transcribe(const QString& command, const QString& audioPath);

signals:
    void transcribed(const QString& text);
    void failed(const QString& reason);
};

}
