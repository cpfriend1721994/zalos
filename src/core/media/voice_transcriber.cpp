#include "voice_transcriber.h"

#include "fs/file_utils.h"

#include <QFile>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTimer>

namespace Zalos::Core::Media {

namespace {
constexpr int kTranscribeTimeoutMs = 120000;
constexpr qsizetype kMaxTranscriptChars = 4000;
}

VoiceTranscriber::VoiceTranscriber(QObject* parent) : QObject(parent) {}

QStringList VoiceTranscriber::commandFor(const QString& configured, const QString& audioPath) {
    QStringList argv = QProcess::splitCommand(configured.trimmed());
    if (argv.isEmpty()) return {};
    bool replaced = false;
    for (QString& arg : argv) {
        if (arg.contains(QStringLiteral("{file}"))) {
            arg.replace(QStringLiteral("{file}"), audioPath);
            replaced = true;
        }
    }
    if (!replaced) argv.append(audioPath);
    return argv;
}

QString VoiceTranscriber::transcriptFrom(const QByteArray& output) {
    QString text = QString::fromUtf8(output).simplified();
    if (text.size() > kMaxTranscriptChars) text.truncate(kMaxTranscriptChars);
    return text;
}

void VoiceTranscriber::transcribe(const QString& command, const QString& audioPath) {
    const QStringList argv = commandFor(command, audioPath);
    if (argv.isEmpty()) {
        QFile::remove(audioPath);
        emit failed(QStringLiteral("unavailable"));
        return;
    }
    auto* process = new QProcess(this);
    process->setProcessEnvironment(Fs::FileUtils::launchEnvironment(QProcessEnvironment::systemEnvironment()));
    connect(process, &QProcess::errorOccurred, this, [this, process, audioPath](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        QFile::remove(audioPath);
        process->deleteLater();
        emit failed(QStringLiteral("start_failed"));
    });
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, process, audioPath](int exitCode, QProcess::ExitStatus status) {
        const QString text = transcriptFrom(process->readAllStandardOutput());
        process->deleteLater();
        QFile::remove(audioPath);
        if (status != QProcess::NormalExit || exitCode != 0) {
            emit failed(QStringLiteral("exit"));
            return;
        }
        if (text.isEmpty()) {
            emit failed(QStringLiteral("empty"));
            return;
        }
        emit transcribed(text);
    });
    QTimer::singleShot(kTranscribeTimeoutMs, process, [process]() {
        if (process->state() != QProcess::NotRunning) process->kill();
    });
    process->start(argv.constFirst(), argv.mid(1));
}

}
