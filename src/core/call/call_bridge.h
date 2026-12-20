#pragma once

#include <QtQml/qqmlregistration.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QObject>
#include <QPointer>
#include <QProcessEnvironment>
#include <QRect>
#include <QSet>
#include <QString>
#include <QTemporaryFile>
#include <QVariantMap>
#include <QVector>
#include <QVideoSink>
#include <QPointer>
#include <QStringList>
#include "camera_sender.h"
#include "call_views.h"

#include <atomic>
#include <functional>
#include <memory>

class QMediaDevices;
class QProcess;
class QTcpServer;
class QTcpSocket;
class QThread;
class QTimer;
class QVideoFrame;

namespace Zalos::Core::Network {
class ZaloSession;
}

namespace Zalos::Core::Call {

struct FrameChunks {
    struct Pending {
        QList<QByteArray> parts;
        QList<bool> have;
        int received{0};
    };
    QHash<QByteArray, Pending> pending;
    QList<QByteArray> order;
    void clear() {
        pending.clear();
        order.clear();
    }
};

class PeerVideoDecoder;

struct GroupCallTileItem {
    QString id;
    int sid{0};
    QString name;
    QString avatar;
    bool hasVideo{false};
    bool camOff{false};
    bool shared{false};
    QString memberState;
    bool muted{false};
    int stripIndex{0};
    bool speaking{false};
};

class GroupCallTileModel : public QAbstractListModel {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    Q_PROPERTY(int featuredIndex READ featuredIndex NOTIFY featuredChanged FINAL)
    Q_PROPERTY(int featuredSid READ featuredSid NOTIFY featuredChanged FINAL)
    Q_PROPERTY(bool featuredHasVideo READ featuredHasVideo NOTIFY featuredChanged FINAL)
    Q_PROPERTY(QString viewMode READ viewMode NOTIFY layoutChanged FINAL)
    Q_PROPERTY(int pinnedSid READ pinnedSid NOTIFY layoutChanged FINAL)
    Q_PROPERTY(int presenterSid READ presenterSid NOTIFY layoutChanged FINAL)
    Q_PROPERTY(int focusSid READ focusSid NOTIFY layoutChanged FINAL)
    Q_PROPERTY(bool spotlight READ spotlight NOTIFY layoutChanged FINAL)

public:
    enum Roles {
        SidRole = Qt::UserRole + 1,
        NameRole,
        AvatarRole,
        HasVideoRole,
        CamOffRole,
        SharedRole,
        MemberStateRole,
        MutedRole,
        StripIndexRole,
        SpeakingRole
    };

    explicit GroupCallTileModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return static_cast<int>(m_items.size()); }
    int featuredIndex() const { return m_featuredIndex; }
    int featuredSid() const { return m_featuredSid; }
    bool featuredHasVideo() const { return m_featuredHasVideo; }
    QString viewMode() const { return m_viewMode; }
    int pinnedSid() const { return m_pinnedSid; }
    int presenterSid() const { return m_presenterSid; }
    int focusSid() const;
    bool spotlight() const { return focusSid() != 0; }

    Q_INVOKABLE void pinTile(int sid);
    Q_INVOKABLE void showAll();
    Q_INVOKABLE void setLayoutMode(const QString& mode);

    void setTiles(QVector<GroupCallTileItem> next);
    void noteSpeaking(int sid, bool on);

signals:
    void countChanged();
    void featuredChanged();
    void layoutChanged();

private:
    void updateFeatured();
    void applyStripAndLayout();
    void maybeSwitchSpeaker();
    void setSpeakingFlag(int sid, bool on);
    bool hasTile(int sid) const;
    qint64 nowMs() const { return m_clock.elapsed(); }

    QVector<GroupCallTileItem> m_items;
    QString m_viewMode{QStringLiteral("auto")};
    int m_pinnedSid{0};
    int m_presenterSid{0};
    int m_featuredIndex{0};
    int m_featuredSid{0};
    bool m_featuredHasVideo{false};
    QSet<int> m_speakingSids;
    int m_latestSpeakerSid{0};
    qint64 m_latestSpeakStartMs{0};
    int m_speakerFocusSid{0};
    qint64 m_speakerChangeMs{0};
    QElapsedTimer m_clock;
    QTimer* m_speakerTimer{nullptr};
};

class CallBridge : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool available READ isAvailable NOTIFY availabilityChanged FINAL)
    Q_PROPERTY(QString unavailableReason READ unavailableReason NOTIFY availabilityChanged FINAL)
    Q_PROPERTY(QString phase READ phase NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString peerName READ peerName NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString peerAvatar READ peerAvatar NOTIFY stateChanged FINAL)
    Q_PROPERTY(QVariantList peerMemberAvatars READ peerMemberAvatars NOTIFY stateChanged FINAL)
    Q_PROPERTY(int peerMemberCount READ peerMemberCount NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString statusText READ statusText NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString statusCode READ statusCode NOTIFY stateChanged FINAL)
    Q_PROPERTY(QVariantMap statusParams READ statusParams NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString noticeCode READ noticeCode NOTIFY stateChanged FINAL)
    Q_PROPERTY(QVariantMap noticeParams READ noticeParams NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString statusInviter READ statusInviter NOTIFY stateChanged FINAL)
    Q_PROPERTY(double statusCount READ statusCount NOTIFY stateChanged FINAL)
    Q_PROPERTY(double statusDuration READ statusDuration NOTIFY stateChanged FINAL)
    Q_PROPERTY(int statusNameCount READ statusNameCount NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString noticeInviter READ noticeInviter NOTIFY stateChanged FINAL)
    Q_PROPERTY(double noticeCount READ noticeCount NOTIFY stateChanged FINAL)
    Q_PROPERTY(double noticeDuration READ noticeDuration NOTIFY stateChanged FINAL)
    Q_PROPERTY(int noticeNameCount READ noticeNameCount NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool plainMedia READ plainMedia NOTIFY stateChanged FINAL)
    Q_PROPERTY(qint64 since READ since NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool muted READ muted NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool speakerOff READ speakerOff NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool peerMuted READ peerMuted NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool canAnswer READ canAnswer NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool isVideo READ isVideo NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool isGroup READ isGroup NOTIFY stateChanged FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Call::CallMemberView> groupMembers READ groupMembers NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool cameraOn READ cameraOn NOTIFY cameraStateChanged FINAL)
    Q_PROPERTY(bool cameraAvailable READ cameraAvailable NOTIFY cameraStateChanged FINAL)
    Q_PROPERTY(bool screenShareOn READ screenShareOn NOTIFY cameraStateChanged FINAL)
    Q_PROPERTY(bool screenSharePending READ screenSharePending NOTIFY cameraStateChanged FINAL)
    Q_PROPERTY(bool screenShareAvailable READ screenShareAvailable NOTIFY cameraStateChanged FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Call::CallScreenSourceView> screenSources READ screenSources NOTIFY screenSourcesChanged FINAL)
    Q_PROPERTY(bool screenPickerOpen READ screenPickerOpen NOTIFY screenPickerChanged FINAL)
    Q_PROPERTY(QString cameraError READ cameraError NOTIFY cameraStateChanged FINAL)
    Q_PROPERTY(bool peerCamOff READ peerCamOff NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool peerSharing READ peerSharing NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool weakNetwork READ weakNetwork NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool held READ held NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool peerHeld READ peerHeld NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool upgradeRequest READ upgradeRequest NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool videoSupported READ videoSupported CONSTANT FINAL)
    Q_PROPERTY(bool peerVideoActive READ peerVideoActive NOTIFY peerVideoChanged FINAL)
    Q_PROPERTY(bool recording READ recording NOTIFY stateChanged FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Call::CallVideoSourceView> groupVideoSources READ groupVideoSources NOTIFY groupVideoChanged FINAL)
    Q_PROPERTY(Zalos::Core::Call::GroupCallTileModel* groupTiles READ groupTiles CONSTANT FINAL)
    Q_PROPERTY(int micVolume READ micVolume NOTIFY micStateChanged FINAL)
    Q_PROPERTY(bool micAutoGain READ micAutoGain NOTIFY micStateChanged FINAL)
    Q_PROPERTY(int micLevel READ micLevel NOTIFY micStateChanged FINAL)
    Q_PROPERTY(QString selectedMicId READ selectedMicId NOTIFY devicesChanged FINAL)
    Q_PROPERTY(QString selectedSpeakerId READ selectedSpeakerId NOTIFY devicesChanged FINAL)
    Q_PROPERTY(QString selectedCameraId READ selectedCameraId NOTIFY devicesChanged FINAL)
    Q_PROPERTY(int deviceRevision READ deviceRevision NOTIFY devicesChanged FINAL)

public:
    explicit CallBridge(Network::ZaloSession* session, QObject* parent = nullptr);
    ~CallBridge() override;

    bool isAvailable() const { return m_unavailableReason.isEmpty(); }
    QString unavailableReason() const { return m_unavailableReason; }
    QString phase() const { return m_ui.value("phase").toString(); }
    QString peerName() const {
        return m_groupName.isEmpty() ? m_ui.value("name").toString() : m_groupName;
    }
    QString peerAvatar() const {
        if (isGroup()) return QString();
        const QString avatar = m_ui.value("avatar").toString();
        if (!avatar.isEmpty() || !m_resolver) return avatar;
        const QString peer = !m_activePeer.isEmpty() ? m_activePeer : m_lastCallPeer;
        return peer.isEmpty() ? avatar : m_resolver(peer).second;
    }
    QString peerUid() const { return !m_activePeer.isEmpty() ? m_activePeer : m_lastCallPeer; }
    QVariantList peerMemberAvatars() const;
    int peerMemberCount() const;
    QString statusText() const { return m_ui.value("text").toString(); }
    QString statusCode() const { return m_ui.value("statusCode").toString(); }
    QVariantMap statusParams() const { return m_ui.value("statusParams").toObject().toVariantMap(); }
    QString noticeCode() const { return m_ui.value("noticeCode").toString(); }
    QVariantMap noticeParams() const { return m_ui.value("noticeParams").toObject().toVariantMap(); }
    QString statusInviter() const { return paramValue("statusParams", "inviter").toString(); }
    double statusCount() const { return paramValue("statusParams", "count").toDouble(); }
    double statusDuration() const { return paramValue("statusParams", "duration").toDouble(); }
    int statusNameCount() const { return static_cast<int>(paramValue("statusParams", "names").toArray().size()); }
    Q_INVOKABLE QString statusNameAt(int index) const { return nameAt("statusParams", index); }
    QString noticeInviter() const { return paramValue("noticeParams", "inviter").toString(); }
    double noticeCount() const { return paramValue("noticeParams", "count").toDouble(); }
    double noticeDuration() const { return paramValue("noticeParams", "duration").toDouble(); }
    int noticeNameCount() const { return static_cast<int>(paramValue("noticeParams", "names").toArray().size()); }
    Q_INVOKABLE QString noticeNameAt(int index) const { return nameAt("noticeParams", index); }
    Q_INVOKABLE QString joinNames(int count, bool notice, bool english) const {
        return joinedNames(notice ? "noticeParams" : "statusParams", count, english);
    }
    bool plainMedia() const { return m_ui.value("plainMedia").toBool(); }
    qint64 since() const { return m_ui.value("since").toVariant().toLongLong(); }
    bool muted() const { return m_ui.value("muted").toBool(); }
    bool speakerOff() const { return m_ui.value("speakerOff").toBool(); }
    bool peerMuted() const { return m_ui.value("peerMuted").toBool(); }
    bool canAnswer() const { return phase() == "incoming" && !m_ui.value("noAnswer").toBool(); }
    bool isVideo() const { return m_ui.value("video").toBool() || m_isVideoMode; }
    bool isGroup() const { return m_ui.value("group").toBool() || m_isGroupMode || !m_groupName.isEmpty(); }
    QQmlListProperty<CallMemberView> groupMembers() { return viewList(this, &m_memberViews); }
    bool cameraOn() const { return m_cameraOn; }
    bool cameraAvailable() const;
    bool screenShareOn() const { return m_screenShareOn; }
    bool screenSharePending() const { return m_screenSharePending; }
    bool screenShareAvailable() const;
    QQmlListProperty<CallScreenSourceView> screenSources() { return viewList(this, &m_screenViews); }
    bool screenPickerOpen() const { return m_screenPickerOpen; }
    QString cameraError() const { return m_cameraError; }
    Q_INVOKABLE void setLocalVideoSink(QVideoSink* sink);
    bool peerCamOff() const { return m_ui.value("peerCamOff").toBool(); }
    bool peerSharing() const { return m_ui.value("peerSharing").toBool(); }
    bool weakNetwork() const { return m_ui.value("network").toObject().value("weak").toBool(); }
    bool held() const { return m_ui.value("held").toBool(); }
    bool peerHeld() const { return m_ui.value("peerHeld").toBool(); }
    bool upgradeRequest() const { return m_ui.value("upgradeRequest").toBool(); }
    static bool videoSupported();
    bool peerVideoActive() const { return m_peerVideoActive; }
    int micVolume() const { return m_micVolume; }
    bool micAutoGain() const { return m_micAutoGain; }
    int micLevel() const { return m_micLevel; }
    QString selectedMicId() const { return m_selectedMicId; }
    QString selectedSpeakerId() const { return m_selectedSpeakerId; }
    QString selectedCameraId() const { return m_selectedCameraId; }
    int deviceRevision() const { return m_deviceRevision; }

    Q_INVOKABLE QStringList deviceLabels(const QString& kind, const QString& defaultLabel);
    Q_INVOKABLE int deviceIndexOf(const QString& kind, const QString& selectedId);
    Q_INVOKABLE QString deviceIdAt(const QString& kind, int index);
    void setDevicesForTesting(const QVariantList& mics, const QVariantList& speakers, const QVariantList& cameras);
    Q_INVOKABLE void refreshDevicesAsync();
    Q_INVOKABLE void selectAudioDevice(const QString& kind, const QString& id);
    Q_INVOKABLE void selectCameraDevice(const QString& id);
    Q_INVOKABLE void setMicVolume(int pct);
    Q_INVOKABLE void setMicAutoGain(bool on);

    Q_INVOKABLE void setPeerVideoSink(QVideoSink* sink);
    Q_INVOKABLE void setMemberVideoSink(int src, QVideoSink* sink);
    Q_INVOKABLE void reportTileWidth(int src, int width);
    QQmlListProperty<CallVideoSourceView> groupVideoSources() { return viewList(this, &m_groupVideoViews); }
    GroupCallTileModel* groupTiles() const { return m_groupTileModel; }

    void setLocalUser(const QString& uid, const QString& name, const QString& avatar);
    void setProfileResolver(std::function<QPair<QString, QString>(const QString& uid)> resolver);
    void setGroupInfoResolver(std::function<QVariantMap(const QString& convId)> resolver);
    void setQuickReplyPort(std::function<QVariantList()> quickMessages,
                           std::function<bool(const QString& convId, const QString& text)> sendText);

    Q_INVOKABLE void startVoiceCall(const QString& peerId, const QString& peerName, const QString& peerAvatar);
    Q_INVOKABLE void startVideoCall(const QString& peerId, const QString& peerName, const QString& peerAvatar);
    Q_INVOKABLE void startGroupCall(const QString& groupId, const QString& groupName, const QString& groupAvatar,
                                   const QVariantList& members, bool isVideo = false,
                                   const QVariantList& groupMemberAvatars = {}, int groupMemberCount = 0);
    Q_INVOKABLE void joinGroupCall(const QString& callId, const QString& groupId, const QString& hostId,
                                   const QString& name, const QString& avatar, bool isVideo = false);
    Q_INVOKABLE void setHold(bool on);
    Q_INVOKABLE void requestVideoUpgrade();
    Q_INVOKABLE void respondVideoUpgrade(bool accept);
    Q_INVOKABLE void setCamera(bool on);
    Q_INVOKABLE void setScreenShare(bool on);
    Q_INVOKABLE void requestScreenShare();
    Q_INVOKABLE void startScreenShareTarget(const QString& targetId);
    Q_INVOKABLE void closeScreenPicker();

    struct ScreenSourceDesc {
        QString name;
        QRect geometry;
        bool isPrimary{false};
        QString preview;
    };
    static QVariantList buildScreenSourcesFromDescriptors(const QList<ScreenSourceDesc>& screens, const QString& allPreview);
    Q_INVOKABLE void accept(bool camStartOff = false);
    Q_INVOKABLE void reject();
    Q_INVOKABLE QVariantList quickReplyChoices() const;
    Q_INVOKABLE void rejectWithQuickReply(qint64 quickMessageId);
    Q_INVOKABLE void hangup();
    Q_INVOKABLE void setMuted(bool muted);
    bool recording() const { return m_ui.value(QStringLiteral("recording")).toBool(); }
    Q_INVOKABLE void setRecording(bool on);
    static QString recordingFolder();
    Q_INVOKABLE bool openRecordingsFolder() const;
    Q_INVOKABLE void setSpeakerOff(bool off);

    void injectUiLineForTesting(const QByteArray& line) { onUiLine(line); }
    void injectEngineFrameForTesting(const QJsonObject& frame) { onEngineFrame(frame); }
    void injectUiBytesForTesting(const QByteArray& bytes) { m_uiBuffer += bytes; drainUiBuffer(); }
    void callSendSignalForTesting(int command, const QJsonObject& data) { onSendSignal(command, data); }
    int pendingEngineFrameCountForTesting() const { return m_pending.size(); }
    void recordUiActionsForTesting() { m_recordUiActions = true; }
    QList<QJsonObject> sentUiActionsForTesting() const { return m_sentUiActions; }
    void openScreenPickerForTesting(const QVariantList& sources);

    void handleVoipControl(const QJsonObject& content);
    void shutdown();
    void sendGroupEndFallback(const QJsonObject& params);
    int connectedSeconds() const;
    void rememberPendingGroupEnd();
    void clearPendingGroupEnd();
    void recoverPendingGroupEnd();
    void refreshAvailability();

    static QString findEngine();
    static QString audioEngineFor(const QString& callEnginePath);
    static bool writeKeyFile(QTemporaryFile* file, const QByteArray& key);
    static bool tokenMatches(const QByteArray& got, const QByteArray& expected);
    static QStringList engineArguments(quint16 recvPort, quint16 sendPort, quint16 uiPort, const QString& keyFile);
    static QProcessEnvironment engineEnvironment(QProcessEnvironment base, const QString& token, const QString& uiToken);

    static bool peerSignalRequest(int command, const QJsonObject& d, const QString& imei, QString& path, QJsonObject& params);
    static QByteArray encodeFrame(const QJsonObject& frame, const QByteArray& key);
    static QList<QJsonObject> decodeFrames(QByteArray& buffer, const QByteArray& key, FrameChunks* chunks);

signals:
    void availabilityChanged();
    void stateChanged();
    void cameraStateChanged();
    void micStateChanged();
    void devicesChanged();
    void incomingCall(const QString& peerName);
    void groupCallStarted(const QString& groupId, bool isVideo);
    void groupCallIncoming(const QString& conversationId, const QString& callId, const QString& callerId);
    void callFinished(const QString& peerId, bool outgoing, int durationSec, bool isVideo, bool isGroup);
    void videoFrameReceived(bool isKey, const QString& codec, const QByteArray& data, int src);
    void peerVideoChanged();
    void groupVideoChanged();
    void peerVideoResetRequested();
    void screenSourcesChanged();
    void screenPickerChanged();
    void quickReplyFailed();

private:
    bool ensureEngine();
    void sendToEngine(const QJsonObject& frame);
    void flushPending();
    void onEngineFrame(const QJsonObject& frame);
    void onSendSignal(int command, const QJsonObject& data);
    void sendSignalRequest(int command, const QString& path, const QJsonObject& params, const QJsonValue& callId,
                           quint64 gen, bool mayEnableGroup);
    void sendUi(const QJsonObject& action);
    void onUiLine(const QByteArray& line);
    void onUiMessage(const QJsonObject& msg);
    void drainUiBuffer();
    void resetUi();
    void startVideoPipeline();
    void onPeerFrame(const QVideoFrame& frame, int src);
    void requestKeyFrame(const QString& why, int src);

    Network::ZaloSession* m_session{nullptr};
    std::function<QPair<QString, QString>(const QString&)> m_resolver;
    std::function<QVariantMap(const QString&)> m_groupInfoResolver;
    std::function<QVariantList()> m_quickMessagesSource;
    std::function<bool(const QString&, const QString&)> m_quickReplySender;
    QString m_unavailableReason;
    QString m_enginePath;
    QString m_keyFilePath;
    QByteArray m_key;
    std::unique_ptr<QTemporaryFile> m_keyFile;
    QString m_token;
    QString m_uiToken;
    QJsonObject m_local;

    QProcess* m_process{nullptr};
    QTcpServer* m_recvServer{nullptr};
    QTcpServer* m_sendServer{nullptr};
    QTcpServer* m_uiServer{nullptr};
    QPointer<QTcpSocket> m_recvSocket;
    QPointer<QTcpSocket> m_sendSocket;
    QPointer<QTcpSocket> m_uiSocket;
    QByteArray m_recvBuffer;
    QByteArray m_uiBuffer;
    qint64 m_uiSkipBytes{0};
    qint64 m_uiDiscardBytes{0};
    bool m_lastVideoKey{false};
    QString m_lastVideoCodec;
    int m_lastVideoSrc{0};
    QHash<int, QPointer<QVideoSink>> m_memberSinks;
    QHash<int, int> m_tileWidths;
    bool m_recordUiActions{false};
    QList<QJsonObject> m_sentUiActions;
    void sendTileWidths();
    QMap<int, qint64> m_groupVideoSeen;
    QTimer* m_groupVideoPrune{nullptr};
    static constexpr qint64 kGroupVideoStaleMs = 3000;
    void noteGroupVideo(int src);
    void clearGroupVideo();
    bool m_isVideoMode{false};
    bool m_isGroupMode{false};
    QString m_groupName;
    QString m_groupConvId;
    QString m_groupAvatar;
    QString m_lastCallPeer;
    bool m_lastCallVideo{false};
    QVariantList m_groupMemberAvatars;
    int m_groupMemberCount{0};
    bool m_cameraOn{false};
    bool m_prevCameraOn{false};
    bool m_screenShareOn{false};
    bool m_screenSharePending{false};
    bool m_screenPickerOpen{false};
    QVariantList m_screenSources;
    QList<CallMemberView*> m_memberViews;
    QList<CallVideoSourceView*> m_groupVideoViews;
    QList<CallScreenSourceView*> m_screenViews;
    QList<CallDeviceView*> m_audioInputViews;
    QList<CallDeviceView*> m_audioOutputViews;
    QList<CallDeviceView*> m_cameraViews;
    GroupCallTileModel* m_groupTileModel{nullptr};
    bool m_cameraOffAnnounced{false};
    int m_deviceRevision{0};
    QString m_cameraError;
    CameraSender* m_cameraSender{nullptr};
    QPointer<QVideoSink> m_localSink;
    CameraSender* cameraSender();
    void applyCamera(bool on);
    void applyScreenShare(bool on);
    void applyScreenShareTarget(const QString& targetId);
    void retireEngine(QProcess* p);
    void runQueuedStart();
    bool deferUntilEngineRetired(std::function<void()> start);
    void flushMicVolume();
    void requestDevicesIfNeeded();
    QList<CallDeviceView*> deviceViews(const QString& kind);
    void syncStateViews();
    void syncGroupVideoViews();
    void syncGroupTiles();
    QVector<GroupCallTileItem> buildGroupTiles() const;
    void syncScreenSourceViews();
    void syncDeviceViews();
    QJsonValue paramValue(const char* group, const char* key) const { return m_ui.value(group).toObject().value(key); }
    QString nameAt(const char* group, int index) const {
        const QJsonArray names = paramValue(group, "names").toArray();
        return index >= 0 && index < names.size() ? names.at(index).toString() : QString();
    }
    QString joinedNames(const char* group, int count, bool english) const {
        QStringList parts;
        for (int i = 0; i < count; ++i) {
            const QString name = nameAt(group, i);
            parts.append(name.isEmpty() ? (english ? QStringLiteral("Participant") : QStringLiteral("Thành viên")) : name);
        }
        return parts.join(QStringLiteral(", "));
    }
    QThread* m_videoThread{nullptr};
    PeerVideoDecoder* m_videoDecoder{nullptr};
    QPointer<QVideoSink> m_peerSink;
    QTimer* m_peerVideoIdle{nullptr};
    QTimer* m_idleShutdownTimer{nullptr};
    QTimer* m_hangupWatchdog{nullptr};
    QTimer* m_micVolumeTimer{nullptr};
    int m_micVolumeRequested{-1};
    QList<QProcess*> m_retiringEngines;
    std::function<void()> m_queuedStart;
    bool m_peerVideoActive{false};
    qint64 m_lastKeyRequestMs{0};
    FrameChunks m_chunks;
    bool m_engineReady{false};
    QList<QJsonObject> m_pending;
    quint64 m_engineGen{0};
    std::atomic<int> m_pendingVideoFrames{0};

    QJsonObject m_ui;
    QString m_activePeer;
    QJsonValue m_activeCallId;
    int m_activeCallType{0};
    bool m_activeOutgoing{false};
    bool m_activeConnected{false};
    bool m_endSignalSent{false};
    qint64 m_connectedAtMs{0};
    QJsonObject m_groupEndParams;
    bool m_bubbleEmitted{false};
    int m_micVolume{100};
    bool m_micAutoGain{true};
    int m_micLevel{60};
    QString m_selectedMicId;
    QString m_selectedSpeakerId;
    QString m_selectedCameraId;
    mutable QVariantList m_cachedAudioInputs;
    mutable QVariantList m_cachedAudioOutputs;
    mutable QVariantList m_cachedCameras;
    mutable std::atomic<bool> m_devicesScanning{false};
    mutable bool m_devicesCached{false};
    QMediaDevices* m_mediaDevices{nullptr};
};

}
