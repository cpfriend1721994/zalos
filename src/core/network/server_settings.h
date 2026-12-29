#pragma once

#include <QHash>
#include <QJsonValue>
#include <QString>

#include "session_service.h"

namespace Zalos::Core::Models { class ConversationModel; }

namespace Zalos::Core::Network {

class ServerSettings : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool showOnlineStatus READ showOnlineStatus NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(bool displaySeenStatus READ displaySeenStatus NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(bool displayOnRecommendFriend READ displayOnRecommendFriend NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(bool addFriendViaPhone READ addFriendViaPhone NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(bool addFriendViaQr READ addFriendViaQr NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(bool addFriendViaGroup READ addFriendViaGroup NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(bool receiveStrangerMessage READ receiveStrangerMessage NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(bool acceptStrangerCall READ acceptStrangerCall NOTIFY serverSettingsChanged FINAL)
    Q_PROPERTY(bool splitPriorityInbox READ splitPriorityInbox WRITE setSplitPriorityInbox NOTIFY serverSettingsChanged FINAL)

public:
    ServerSettings(const ServiceHooks& hooks, Models::ConversationModel* conversations, QObject* parent = nullptr);

    bool showOnlineStatus() const { return isOn("show_online_status"); }
    bool sharesOnlineStatus() const { return valueOf("show_online_status", 0) != 0; }
    bool displaySeenStatus() const { return isOn("display_seen_status"); }
    bool displayOnRecommendFriend() const { return isOn("display_on_recommend_friend"); }
    bool addFriendViaPhone() const { return isOn("add_friend_via_phone"); }
    bool addFriendViaQr() const { return isOn("add_friend_via_qr"); }
    bool addFriendViaGroup() const { return isOn("add_friend_via_group"); }
    bool receiveStrangerMessage() const { return valueOf("receive_message", 1) == 1; }
    bool acceptStrangerCall() const {
        const int v = valueOf("accept_stranger_call", 3);
        return v != 0 && v != 2;
    }
    int viewBirthday() const { return valueOf("view_birthday", 1); }
    bool splitPriorityInbox() const { return isOn("archivedChatStatus"); }
    void setSplitPriorityInbox(bool enabled);

    void reset() override;
    void loadServerSettings();
    void applyServerSettings(const QJsonValue& data);
    Q_INVOKABLE void setServerSetting(const QString& type, int value);

signals:
    void serverSettingsChanged();

private:
    int valueOf(const char* type, int fallback) const { return m_values.value(QLatin1String(type), fallback); }
    bool isOn(const char* type) const { return valueOf(type, 1) != 0; }
    void changed();

    Models::ConversationModel* m_conversations;
    QHash<QString, int> m_values;
};

}
