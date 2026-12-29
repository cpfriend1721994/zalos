#pragma once

#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QUrl>

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

class QNetworkAccessManager;
class QNetworkReply;

namespace Zalos::Core::Media {

class ZVideoSink;

class ZMediaPlayer : public QObject {
    Q_OBJECT
    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged FINAL)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged FINAL)
    Q_PROPERTY(qreal volume READ volume WRITE setVolume NOTIFY volumeChanged FINAL)
    Q_PROPERTY(qreal playbackRate READ playbackRate WRITE setPlaybackRate NOTIFY playbackRateChanged FINAL)
    Q_PROPERTY(int loops READ loops WRITE setLoops NOTIFY loopsChanged FINAL)
    Q_PROPERTY(qint64 position READ position WRITE setPosition NOTIFY positionChanged FINAL)
    Q_PROPERTY(qint64 duration READ duration NOTIFY durationChanged FINAL)
    Q_PROPERTY(bool seekable READ isSeekable NOTIFY seekableChanged FINAL)
    Q_PROPERTY(PlaybackState playbackState READ playbackState NOTIFY playbackStateChanged FINAL)
    Q_PROPERTY(MediaStatus mediaStatus READ mediaStatus NOTIFY mediaStatusChanged FINAL)
    Q_PROPERTY(Error error READ error NOTIFY errorChanged FINAL)
    Q_PROPERTY(bool hasError READ hasError NOTIFY errorChanged FINAL)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorChanged FINAL)
    Q_PROPERTY(QObject* videoOutput READ videoOutput WRITE setVideoOutput NOTIFY videoOutputChanged FINAL)

public:
    enum PlaybackState {
        StoppedState = 0,
        PlayingState = 1,
        PausedState = 2,
    };
    Q_ENUM(PlaybackState)

    enum MediaStatus {
        NoMedia = 0,
        LoadingMedia = 1,
        LoadedMedia = 2,
        StalledMedia = 3,
        BufferingMedia = 4,
        BufferedMedia = 5,
        EndOfMedia = 6,
        InvalidMedia = 7,
    };
    Q_ENUM(MediaStatus)

    enum Error {
        NoError = 0,
        ResourceError = 1,
        FormatError = 2,
    };
    Q_ENUM(Error)

    enum Loops {
        Infinite = -1,
        Once = 1,
    };
    Q_ENUM(Loops)

    explicit ZMediaPlayer(QObject* parent = nullptr);
    ~ZMediaPlayer() override;

    QUrl source() const { return m_source; }
    void setSource(const QUrl& source);

    bool muted() const { return m_muted.load(); }
    void setMuted(bool muted);

    qreal volume() const { return m_volume.load(); }
    void setVolume(qreal volume);

    qreal playbackRate() const { return m_playbackRate.load(); }
    void setPlaybackRate(qreal rate);

    int loops() const { return m_loops.load(); }
    void setLoops(int loops);

    qint64 position() const { return m_positionMs.load(); }
    Q_INVOKABLE void setPosition(qint64 positionMs);

    qint64 duration() const { return m_durationMs.load(); }
    bool isSeekable() const { return m_seekable.load(); }
    PlaybackState playbackState() const { return m_playbackState; }
    MediaStatus mediaStatus() const { return m_mediaStatus; }
    Error error() const { return m_error; }
    bool hasError() const { return m_error != NoError; }
    QString errorString() const { return m_errorString; }

    QObject* videoOutput() const { return m_videoOutput.data(); }
    void setVideoOutput(QObject* output);

    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stop();

signals:
    void sourceChanged();
    void mutedChanged();
    void volumeChanged();
    void playbackRateChanged();
    void loopsChanged();
    void positionChanged(qint64 position);
    void durationChanged(qint64 duration);
    void seekableChanged();
    void playbackStateChanged(Zalos::Core::Media::ZMediaPlayer::PlaybackState state);
    void mediaStatusChanged(Zalos::Core::Media::ZMediaPlayer::MediaStatus status);
    void errorChanged();
    void errorOccurred(Zalos::Core::Media::ZMediaPlayer::Error error, const QString& errorString);
    void videoOutputChanged();

private:
    void setState(PlaybackState state);
    void setStatus(MediaStatus status);
    void setError(Error err, const QString& text);
    void startWorker(const QString& localPath, QByteArray memoryData);
    void stopWorker();
    void wakeWorker();
    void fetchRemote(const QUrl& url);
    void cancelDownload();
    ZVideoSink* resolvedSink() const;
    void workerMain(QString localPath, QByteArray memoryData, quint64 gen);

    QUrl m_source;
    QPointer<QObject> m_videoOutput;
    mutable QMutex m_sinkMutex;
    QPointer<ZVideoSink> m_sink;
    QNetworkAccessManager* m_nam{nullptr};
    QPointer<QNetworkReply> m_reply;

    PlaybackState m_playbackState{StoppedState};
    MediaStatus m_mediaStatus{NoMedia};
    Error m_error{NoError};
    QString m_errorString;

    std::atomic<bool> m_muted{false};
    std::atomic<double> m_volume{1.0};
    std::atomic<double> m_playbackRate{1.0};
    std::atomic<int> m_loops{1};
    std::atomic<qint64> m_positionMs{0};
    std::atomic<qint64> m_durationMs{0};
    std::atomic<bool> m_seekable{false};

    std::atomic<bool> m_stopFlag{false};
    std::atomic<bool> m_paused{false};
    std::atomic<qint64> m_seekTargetMs{-1};
    std::atomic<quint64> m_generation{0};
    std::mutex m_wakeMutex;
    std::condition_variable m_wakeCv;
    std::thread m_worker;
    QByteArray m_cachedMemory;
    bool m_playPending{false};
};

}
