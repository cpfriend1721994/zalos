#pragma once

#include <QtQml/qqmlregistration.h>

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <initializer_list>

class QTimer;

namespace Zalos::Core::Network {

class AppPreferences : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool notifyNewMessage READ notifyNewMessage WRITE setNotifyNewMessage NOTIFY notifyNewMessageChanged FINAL)
    Q_PROPERTY(bool notifyReactions READ notifyReactions WRITE setNotifyReactions NOTIFY notifyReactionsChanged FINAL)
    Q_PROPERTY(bool notifyFriendRequests READ notifyFriendRequests WRITE setNotifyFriendRequests NOTIFY notifyFriendRequestsChanged FINAL)
    Q_PROPERTY(bool notifySound READ notifySound WRITE setNotifySound NOTIFY notifySoundChanged FINAL)
    Q_PROPERTY(bool notifyWhileOpen READ notifyWhileOpen WRITE setNotifyWhileOpen NOTIFY notifyWhileOpenChanged FINAL)
    Q_PROPERTY(bool antiPeeking READ antiPeeking WRITE setAntiPeeking NOTIFY antiPeekingChanged FINAL)
    Q_PROPERTY(bool hideStrangers READ hideStrangers WRITE setHideStrangers NOTIFY hideStrangersChanged FINAL)
    Q_PROPERTY(bool openLastChat READ openLastChat WRITE setOpenLastChat NOTIFY openLastChatChanged FINAL)
    Q_PROPERTY(bool rememberScrollPosition READ rememberScrollPosition WRITE setRememberScrollPosition NOTIFY rememberScrollPositionChanged FINAL)
    Q_PROPERTY(QString ownMessageSide READ ownMessageSide WRITE setOwnMessageSide NOTIFY ownMessageSideChanged FINAL)
    Q_PROPERTY(QString chatBackgroundMode READ chatBackgroundMode WRITE setChatBackgroundMode NOTIFY chatBackgroundModeChanged FINAL)
    Q_PROPERTY(qreal chatBackgroundOpacity READ chatBackgroundOpacity WRITE setChatBackgroundOpacity NOTIFY chatBackgroundOpacityChanged FINAL)
    Q_PROPERTY(QString chatBackgroundImage READ chatBackgroundImage WRITE setChatBackgroundImage NOTIFY chatBackgroundImageChanged FINAL)
    Q_PROPERTY(bool showLabelFolders READ showLabelFolders WRITE setShowLabelFolders NOTIFY showLabelFoldersChanged FINAL)
    Q_PROPERTY(QString labelFolderStyle READ labelFolderStyle WRITE setLabelFolderStyle NOTIFY labelFolderStyleChanged FINAL)
    Q_PROPERTY(QString labelFolderBadge READ labelFolderBadge WRITE setLabelFolderBadge NOTIFY labelFolderBadgeChanged FINAL)
    Q_PROPERTY(bool labelFolderShowCount READ labelFolderShowCount WRITE setLabelFolderShowCount NOTIFY labelFolderShowCountChanged FINAL)
    Q_PROPERTY(QString conversationLabelStyle READ conversationLabelStyle WRITE setConversationLabelStyle NOTIFY conversationLabelStyleChanged FINAL)
    Q_PROPERTY(bool composerToolsOnTop READ composerToolsOnTop WRITE setComposerToolsOnTop NOTIFY composerToolsOnTopChanged FINAL)
    Q_PROPERTY(bool composerPickerSplit READ composerPickerSplit WRITE setComposerPickerSplit NOTIFY composerPickerSplitChanged FINAL)
    Q_PROPERTY(bool voiceAsText READ voiceAsText WRITE setVoiceAsText NOTIFY voiceAsTextChanged FINAL)
    Q_PROPERTY(QString sendKey READ sendKey WRITE setSendKey NOTIFY sendKeyChanged FINAL)
    Q_PROPERTY(QString mapProvider READ mapProvider WRITE setMapProvider NOTIFY mapProviderChanged FINAL)
    Q_PROPERTY(bool showBusinessButton READ showBusinessButton WRITE setShowBusinessButton NOTIFY showBusinessButtonChanged FINAL)
    Q_PROPERTY(bool showKikiButton READ showKikiButton WRITE setShowKikiButton NOTIFY showKikiButtonChanged FINAL)
    Q_PROPERTY(QString defaultReaction READ defaultReaction WRITE setDefaultReaction NOTIFY defaultReactionChanged FINAL)
    Q_PROPERTY(int interfaceScale READ interfaceScale WRITE setInterfaceScale NOTIFY interfaceScaleChanged FINAL)
    Q_PROPERTY(int sidebarWidth READ sidebarWidth WRITE setSidebarWidth NOTIFY sidebarWidthChanged FINAL)
    Q_PROPERTY(bool customWindowFrame READ customWindowFrame WRITE setCustomWindowFrame NOTIFY customWindowFrameChanged FINAL)
    Q_PROPERTY(bool startHiddenInTray READ startHiddenInTray WRITE setStartHiddenInTray NOTIFY startHiddenInTrayChanged FINAL)
    Q_PROPERTY(bool closeToTray READ closeToTray WRITE setCloseToTray NOTIFY closeToTrayChanged FINAL)
    Q_PROPERTY(bool trayMonochrome READ trayMonochrome WRITE setTrayMonochrome NOTIFY trayMonochromeChanged FINAL)
    Q_PROPERTY(bool blockTyping READ blockTyping WRITE setBlockTyping NOTIFY blockTypingChanged FINAL)
    Q_PROPERTY(bool blockDelivered READ blockDelivered WRITE setBlockDelivered NOTIFY blockDeliveredChanged FINAL)
    Q_PROPERTY(bool blockSeen READ blockSeen WRITE setBlockSeen NOTIFY blockSeenChanged FINAL)
    Q_PROPERTY(QString selectedRingtone READ selectedRingtone WRITE setSelectedRingtone NOTIFY soundsChanged FINAL)
    Q_PROPERTY(QString selectedRingback READ selectedRingback WRITE setSelectedRingback NOTIFY soundsChanged FINAL)
    Q_PROPERTY(QString selectedNotiSound READ selectedNotiSound WRITE setSelectedNotiSound NOTIFY soundsChanged FINAL)
    Q_PROPERTY(QString defaultReactionEmoji READ defaultReactionEmoji NOTIFY defaultReactionChanged FINAL)
    Q_PROPERTY(bool defaultReactionIsCustom READ defaultReactionIsCustom NOTIFY defaultReactionChanged FINAL)
    Q_PROPERTY(QVariantList defaultReactionPickerRows READ defaultReactionPickerRows CONSTANT FINAL)
    Q_PROPERTY(bool customWindowFrameActive READ customWindowFrameActive CONSTANT FINAL)
    Q_PROPERTY(bool windowFrameRestartRequired READ windowFrameRestartRequired NOTIFY customWindowFrameChanged FINAL)

public:
    explicit AppPreferences(QObject* parent = nullptr);

    bool notifyNewMessage() const { return m_notifyNewMessage; }
    void setNotifyNewMessage(bool value);
    bool notifyReactions() const { return m_notifyReactions; }
    void setNotifyReactions(bool value);
    bool notifyFriendRequests() const { return m_notifyFriendRequests; }
    void setNotifyFriendRequests(bool value);
    bool notifySound() const { return m_notifySound; }
    void setNotifySound(bool value);
    bool notifyWhileOpen() const { return m_notifyWhileOpen; }
    void setNotifyWhileOpen(bool value);
    bool antiPeeking() const { return m_antiPeeking; }
    void setAntiPeeking(bool value);
    bool hideStrangers() const { return m_hideStrangers; }
    void setHideStrangers(bool value);
    bool openLastChat() const { return m_openLastChat; }
    void setOpenLastChat(bool value);
    bool rememberScrollPosition() const { return m_rememberScrollPosition; }
    void setRememberScrollPosition(bool value);
    QString ownMessageSide() const { return m_ownMessageSide; }
    void setOwnMessageSide(const QString& value);
    QString chatBackgroundMode() const { return m_chatBackgroundMode; }
    void setChatBackgroundMode(const QString& value);
    qreal chatBackgroundOpacity() const { return m_chatBackgroundOpacity; }
    void setChatBackgroundOpacity(qreal value);
    QString chatBackgroundImage() const { return m_chatBackgroundImage; }
    void setChatBackgroundImage(const QString& value);
    bool showLabelFolders() const { return m_showLabelFolders; }
    void setShowLabelFolders(bool value);
    QString labelFolderStyle() const { return m_labelFolderStyle; }
    void setLabelFolderStyle(const QString& value);
    QString labelFolderBadge() const { return m_labelFolderBadge; }
    void setLabelFolderBadge(const QString& value);
    bool labelFolderShowCount() const { return m_labelFolderShowCount; }
    void setLabelFolderShowCount(bool value);
    QString conversationLabelStyle() const { return m_conversationLabelStyle; }
    void setConversationLabelStyle(const QString& value);
    bool composerToolsOnTop() const { return m_composerToolsOnTop; }
    void setComposerToolsOnTop(bool value);
    bool composerPickerSplit() const { return m_composerPickerSplit; }
    void setComposerPickerSplit(bool value);
    bool voiceAsText() const { return m_voiceAsText; }
    void setVoiceAsText(bool value);
    QString sendKey() const { return m_sendKey; }
    void setSendKey(const QString& value);
    QString mapProvider() const { return m_mapProvider; }
    void setMapProvider(const QString& value);
    bool showBusinessButton() const { return m_showBusinessButton; }
    void setShowBusinessButton(bool value);
    bool showKikiButton() const { return m_showKikiButton; }
    void setShowKikiButton(bool value);
    QString defaultReaction() const { return m_defaultReaction; }
    void setDefaultReaction(const QString& value);
    int interfaceScale() const { return m_interfaceScale; }
    void setInterfaceScale(int value);
    int sidebarWidth() const { return m_sidebarWidth; }
    void setSidebarWidth(int value);
    bool customWindowFrame() const { return m_customWindowFrame; }
    void setCustomWindowFrame(bool value);
    bool startHiddenInTray() const { return m_startHiddenInTray; }
    void setStartHiddenInTray(bool value);
    bool closeToTray() const { return m_closeToTray; }
    void setCloseToTray(bool value);
    bool trayMonochrome() const { return m_trayMonochrome; }
    void setTrayMonochrome(bool value);
    bool blockTyping() const { return m_blockTyping; }
    void setBlockTyping(bool value);
    bool blockDelivered() const { return m_blockDelivered; }
    void setBlockDelivered(bool value);
    bool blockSeen() const { return m_blockSeen; }
    void setBlockSeen(bool value);
    QString selectedRingtone() const { return m_selectedRingtone; }
    void setSelectedRingtone(const QString& value);
    QString selectedRingback() const { return m_selectedRingback; }
    void setSelectedRingback(const QString& value);
    QString selectedNotiSound() const { return m_selectedNotiSound; }
    void setSelectedNotiSound(const QString& value);

    QString defaultReactionEmoji() const;
    bool defaultReactionIsCustom() const;
    QVariantList defaultReactionOptions() const;
    QVariantList defaultReactionPickerRows() const;
    Q_INVOKABLE void clearChatBackgroundImage();
    static int normalizeInterfaceScale(int percent);
    Q_INVOKABLE int stepInterfaceScale(int delta);
    Q_INVOKABLE int resetInterfaceScale();
    bool customWindowFrameActive() const { return m_startupCustomWindowFrame; }
    bool windowFrameRestartRequired() const { return m_customWindowFrame != m_startupCustomWindowFrame; }

signals:
    void notifyNewMessageChanged();
    void notifyReactionsChanged();
    void notifyFriendRequestsChanged();
    void notifySoundChanged();
    void notifyWhileOpenChanged();
    void antiPeekingChanged();
    void hideStrangersChanged();
    void openLastChatChanged();
    void rememberScrollPositionChanged();
    void ownMessageSideChanged();
    void chatBackgroundModeChanged();
    void chatBackgroundOpacityChanged();
    void chatBackgroundImageChanged();
    void showLabelFoldersChanged();
    void labelFolderStyleChanged();
    void labelFolderBadgeChanged();
    void labelFolderShowCountChanged();
    void conversationLabelStyleChanged();
    void composerToolsOnTopChanged();
    void composerPickerSplitChanged();
    void voiceAsTextChanged();
    void sendKeyChanged();
    void mapProviderChanged();
    void showBusinessButtonChanged();
    void showKikiButtonChanged();
    void defaultReactionChanged();
    void interfaceScaleChanged();
    void sidebarWidthChanged();
    void customWindowFrameChanged();
    void startHiddenInTrayChanged();
    void closeToTrayChanged();
    void trayMonochromeChanged();
    void blockTypingChanged();
    void blockDeliveredChanged();
    void blockSeenChanged();
    void soundsChanged();

private:
    using Notify = void (AppPreferences::*)();

    template <typename T>
    void assign(T& field, const T& value, const char* key, Notify notify);
    void load();
    void saveOpacity();

    bool m_notifyNewMessage{true};
    bool m_notifyReactions{true};
    bool m_notifyFriendRequests{true};
    bool m_notifySound{false};
    bool m_notifyWhileOpen{false};
    bool m_antiPeeking{false};
    bool m_hideStrangers{false};
    bool m_openLastChat{false};
    bool m_rememberScrollPosition{true};
    QString m_ownMessageSide{QStringLiteral("right")};
    QString m_chatBackgroundMode{QStringLiteral("none")};
    qreal m_chatBackgroundOpacity{0.90};
    QString m_chatBackgroundImage;
    bool m_showLabelFolders{false};
    QString m_labelFolderStyle{QStringLiteral("classic")};
    QString m_labelFolderBadge{QStringLiteral("tag")};
    bool m_labelFolderShowCount{false};
    QString m_conversationLabelStyle{QStringLiteral("icon")};
    bool m_composerToolsOnTop{false};
    bool m_composerPickerSplit{false};
    bool m_voiceAsText{false};
    QString m_sendKey{QStringLiteral("enter")};
    QString m_mapProvider{QStringLiteral("google")};
    bool m_showBusinessButton{true};
    bool m_showKikiButton{true};
    QString m_defaultReaction{QStringLiteral("like")};
    int m_interfaceScale{100};
    int m_sidebarWidth{0};
    bool m_customWindowFrame{false};
    bool m_startHiddenInTray{false};
    bool m_closeToTray{true};
    bool m_trayMonochrome{false};
    bool m_blockTyping{false};
    bool m_blockDelivered{false};
    bool m_blockSeen{false};
    QString m_selectedRingtone{QStringLiteral("classic")};
    QString m_selectedRingback{QStringLiteral("classic")};
    QString m_selectedNotiSound{QStringLiteral("pop")};
    bool m_startupCustomWindowFrame{false};
    QTimer* m_opacitySaveTimer{nullptr};
};

}
