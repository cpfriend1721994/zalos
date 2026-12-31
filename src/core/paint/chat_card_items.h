#pragma once

#include "pressable_item.h"
#include "text_block.h"

#include <QImage>
#include <QString>

#include <array>

namespace Zalos::Core::Paint {

class AvatarItem;
class ButtonItem;
class IconButtonItem;
class SeekBarItem;

class CallCardItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(CallCardItem)
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged FINAL)
    Q_PROPERTY(QString time READ time WRITE setTime NOTIFY timeChanged FINAL)
    Q_PROPERTY(QString duration READ duration WRITE setDuration NOTIFY durationChanged FINAL)
    Q_PROPERTY(bool video READ video WRITE setVideo NOTIFY videoChanged FINAL)
    Q_PROPERTY(bool missed READ missed WRITE setMissed NOTIFY missedChanged FINAL)
    Q_PROPERTY(bool joinable READ joinable WRITE setJoinable NOTIFY joinableChanged FINAL)

public:
    explicit CallCardItem(QQuickItem* parent = nullptr);
    ~CallCardItem() override = default;

    QString text() const { return m_text; }
    void setText(const QString& text) { assign(m_text, text, &CallCardItem::textChanged); }
    QString time() const { return m_time; }
    void setTime(const QString& time) { assign(m_time, time, &CallCardItem::timeChanged); }
    QString duration() const { return m_duration; }
    void setDuration(const QString& duration) { assign(m_duration, duration, &CallCardItem::durationChanged); }
    bool video() const { return m_video; }
    void setVideo(bool video) { assign(m_video, video, &CallCardItem::videoChanged); }
    bool missed() const { return m_missed; }
    void setMissed(bool missed) { assign(m_missed, missed, &CallCardItem::missedChanged); }
    bool joinable() const { return m_joinable; }
    void setJoinable(bool joinable) { assign(m_joinable, joinable, &CallCardItem::joinableChanged); }

signals:
    void textChanged();
    void timeChanged();
    void durationChanged();
    void videoChanged();
    void missedChanged();
    void joinableChanged();
    void callBackRequested();
    void joinRequested();

protected:
    void measure() override;
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;

private:
    QString detail() const;

    ButtonItem* m_callBack{nullptr};
    ButtonItem* m_join{nullptr};
    QString m_text;
    QString m_time;
    QString m_duration;
    qreal m_textRight{0.0};
    bool m_video{false};
    bool m_missed{false};
    bool m_joinable{false};
};

class FileCardItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(FileCardItem)
    Q_PROPERTY(QString fileName READ fileName WRITE setFileName NOTIFY fileNameChanged FINAL)
    Q_PROPERTY(qreal fileSize READ fileSize WRITE setFileSize NOTIFY fileSizeChanged FINAL)
    Q_PROPERTY(qreal innerMax READ innerMax WRITE setInnerMax NOTIFY innerMaxChanged FINAL)
    Q_PROPERTY(qreal progress READ progress WRITE setProgress NOTIFY progressChanged FINAL)
    Q_PROPERTY(bool uploading READ uploading WRITE setUploading NOTIFY uploadingChanged FINAL)
    Q_PROPERTY(bool downloading READ downloading WRITE setDownloading NOTIFY downloadingChanged FINAL)
    Q_PROPERTY(bool saved READ saved WRITE setSaved NOTIFY savedChanged FINAL)
    Q_PROPERTY(bool isVideo READ isVideo NOTIFY fileNameChanged FINAL)
    Q_PROPERTY(int folderFiles READ folderFiles WRITE setFolderFiles NOTIFY folderFilesChanged FINAL)

public:
    explicit FileCardItem(QQuickItem* parent = nullptr);
    ~FileCardItem() override;

    QString fileName() const { return m_fileName; }
    void setFileName(const QString& name);
    qreal fileSize() const { return m_fileSize; }
    void setFileSize(qreal size) { assign(m_fileSize, size, &FileCardItem::fileSizeChanged); }
    qreal innerMax() const { return m_innerMax; }
    void setInnerMax(qreal width) { assign(m_innerMax, width, &FileCardItem::innerMaxChanged); }
    qreal progress() const { return m_progress; }
    void setProgress(qreal progress) { assign(m_progress, progress, &FileCardItem::progressChanged); }
    bool uploading() const { return m_uploading; }
    void setUploading(bool uploading) { assign(m_uploading, uploading, &FileCardItem::uploadingChanged); }
    bool downloading() const { return m_downloading; }
    void setDownloading(bool downloading) { assign(m_downloading, downloading, &FileCardItem::downloadingChanged); }
    bool saved() const { return m_saved; }
    void setSaved(bool saved) { assign(m_saved, saved, &FileCardItem::savedChanged); }
    bool isVideo() const { return m_isVideo; }
    int folderFiles() const { return m_folderFiles; }
    void setFolderFiles(int files) { assign(m_folderFiles, files, &FileCardItem::folderFilesChanged); }

signals:
    void fileNameChanged();
    void fileSizeChanged();
    void innerMaxChanged();
    void progressChanged();
    void uploadingChanged();
    void downloadingChanged();
    void savedChanged();
    void folderFilesChanged();
    void openRequested();
    void revealRequested();
    void playRequested();
    void transferRequested();

protected:
    void activate() override;
    void measure() override;
    void stateChanged() override { syncTip(); }
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;

private:
    enum Action : quint8 { OpenAction, RevealAction, PlayAction, TransferAction, ActionCount };

    bool transferring() const { return m_uploading || m_downloading; }
    bool isFolder() const { return m_folderFiles >= 0; }
    QString title() const;
    bool actionShown(Action action) const;
    int placeActions();
    IconButtonItem* button(Action action);
    void dressTransfer(IconButtonItem* item) const;
    QString statusText() const;
    void syncTip();

    std::array<IconButtonItem*, ActionCount> m_actions{};
    QQuickItem* m_bar{nullptr};
    TextBlock m_name;
    QString m_fileName;
    QString m_extension;
    QColor m_typeColor;
    qreal m_fileSize{0.0};
    qreal m_innerMax{0.0};
    qreal m_progress{0.0};
    qreal m_textTop{0.0};
    qreal m_textWidth{0.0};
    bool m_uploading{false};
    bool m_downloading{false};
    bool m_saved{false};
    bool m_isVideo{false};
    int m_folderFiles{-1};
};

class VoiceCardItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(VoiceCardItem)
    Q_PROPERTY(bool playing READ playing WRITE setPlaying NOTIFY playingChanged FINAL)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged FINAL)
    Q_PROPERTY(qreal progress READ progress WRITE setProgress NOTIFY progressChanged FINAL)
    Q_PROPERTY(qreal playedMs READ playedMs WRITE setPlayedMs NOTIFY playedMsChanged FINAL)
    Q_PROPERTY(qreal lengthMs READ lengthMs WRITE setLengthMs NOTIFY lengthMsChanged FINAL)
    Q_PROPERTY(qreal rate READ rate WRITE setRate NOTIFY rateChanged FINAL)
    Q_PROPERTY(qreal maxWidth READ maxWidth WRITE setMaxWidth NOTIFY maxWidthChanged FINAL)
    Q_PROPERTY(bool transcribable READ transcribable WRITE setTranscribable NOTIFY transcribableChanged FINAL)
    Q_PROPERTY(bool transcribed READ transcribed WRITE setTranscribed NOTIFY transcribedChanged FINAL)

public:
    explicit VoiceCardItem(QQuickItem* parent = nullptr);
    ~VoiceCardItem() override = default;

    bool playing() const { return m_playing; }
    void setPlaying(bool playing) { assign(m_playing, playing, &VoiceCardItem::playingChanged); }
    bool paused() const { return m_paused; }
    void setPaused(bool paused) { assign(m_paused, paused, &VoiceCardItem::pausedChanged); }
    qreal progress() const { return m_progress; }
    void setProgress(qreal progress) { assign(m_progress, progress, &VoiceCardItem::progressChanged); }
    qreal playedMs() const { return m_playedMs; }
    void setPlayedMs(qreal ms) { assign(m_playedMs, ms, &VoiceCardItem::playedMsChanged); }
    qreal lengthMs() const { return m_lengthMs; }
    void setLengthMs(qreal ms) { assign(m_lengthMs, ms, &VoiceCardItem::lengthMsChanged); }
    qreal rate() const { return m_rate; }
    void setRate(qreal rate) { assign(m_rate, rate, &VoiceCardItem::rateChanged); }
    qreal maxWidth() const { return m_maxWidth; }
    void setMaxWidth(qreal width) { assign(m_maxWidth, width, &VoiceCardItem::maxWidthChanged); }
    bool transcribable() const { return m_transcribable; }
    void setTranscribable(bool transcribable) { assign(m_transcribable, transcribable, &VoiceCardItem::transcribableChanged); }
    bool transcribed() const { return m_transcribed; }
    void setTranscribed(bool transcribed) { assign(m_transcribed, transcribed, &VoiceCardItem::transcribedChanged); }

signals:
    void playingChanged();
    void pausedChanged();
    void progressChanged();
    void playedMsChanged();
    void lengthMsChanged();
    void rateChanged();
    void maxWidthChanged();
    void transcribableChanged();
    void transcribedChanged();
    void toggleRequested();
    void seekRequested(qreal position);
    void rateRequested(qreal rate);
    void transcribeRequested();

protected:
    void measure() override;
    void paintFront(QSGNode* parent, qreal dpr) const override;

private:
    int shownSeconds() const;
    QString clock() const;
    qreal nextRate() const { return m_rate < 1.25 ? 1.5 : (m_rate < 1.75 ? 2.0 : 1.0); }
    void dressPlay();
    void dressSpeed();
    void dressTranscribe();
    bool transcribeShown() const;

    IconButtonItem* m_play{nullptr};
    SeekBarItem* m_seek{nullptr};
    PressableItem* m_speed{nullptr};
    IconButtonItem* m_transcribe{nullptr};
    qreal m_progress{0.0};
    qreal m_playedMs{0.0};
    qreal m_lengthMs{0.0};
    qreal m_rate{1.0};
    qreal m_maxWidth{0.0};
    qreal m_clockLeft{0.0};
    bool m_playing{false};
    bool m_paused{false};
    bool m_transcribable{false};
    bool m_transcribed{false};
};

class ContactCardItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(ContactCardItem)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged FINAL)
    Q_PROPERTY(QString avatarUrl READ avatarUrl WRITE setAvatarUrl NOTIFY avatarUrlChanged FINAL)
    Q_PROPERTY(QString phone READ phone WRITE setPhone NOTIFY phoneChanged FINAL)
    Q_PROPERTY(bool official READ official WRITE setOfficial NOTIFY officialChanged FINAL)
    Q_PROPERTY(bool covered READ covered WRITE setCovered NOTIFY coveredChanged FINAL)
    Q_PROPERTY(bool canOpen READ canOpen WRITE setCanOpen NOTIFY canOpenChanged FINAL)
    Q_PROPERTY(bool canMessage READ canMessage WRITE setCanMessage NOTIFY canMessageChanged FINAL)

public:
    explicit ContactCardItem(QQuickItem* parent = nullptr);
    ~ContactCardItem() override = default;

    QString name() const { return m_name; }
    void setName(const QString& name) { assign(m_name, name, &ContactCardItem::nameChanged); }
    QString avatarUrl() const { return m_avatarUrl; }
    void setAvatarUrl(const QString& url) { assign(m_avatarUrl, url, &ContactCardItem::avatarUrlChanged); }
    QString phone() const { return m_phone; }
    void setPhone(const QString& phone) { assign(m_phone, phone, &ContactCardItem::phoneChanged); }
    bool official() const { return m_official; }
    void setOfficial(bool official) { assign(m_official, official, &ContactCardItem::officialChanged); }
    bool covered() const { return m_covered; }
    void setCovered(bool covered) { assign(m_covered, covered, &ContactCardItem::coveredChanged); }
    bool canOpen() const { return m_canOpen; }
    void setCanOpen(bool open) { assign(m_canOpen, open, &ContactCardItem::canOpenChanged); }
    bool canMessage() const { return m_canMessage; }
    void setCanMessage(bool message) { assign(m_canMessage, message, &ContactCardItem::canMessageChanged); }

signals:
    void nameChanged();
    void avatarUrlChanged();
    void phoneChanged();
    void officialChanged();
    void coveredChanged();
    void canOpenChanged();
    void canMessageChanged();
    void profileRequested();
    void messageRequested();
    void copyRequested();

protected:
    void activate() override;
    void measure() override;
    void stateChanged() override {}
    void hoverMoveEvent(QHoverEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;

private:
    enum class Zone : quint8 { None, Header, Copy };

    Zone zoneAt(const QPointF& position) const;
    QRectF copyIcon() const;

    AvatarItem* m_avatar{nullptr};
    ButtonItem* m_message{nullptr};
    ButtonItem* m_profile{nullptr};
    QString m_name;
    QString m_avatarUrl;
    QString m_phone;
    Zone m_pressedZone{Zone::None};
    bool m_official{false};
    bool m_covered{false};
    bool m_canOpen{false};
    bool m_canMessage{false};
};

}
