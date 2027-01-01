#pragma once

#include <QJsonObject>
#include <QPair>
#include <QSet>
#include <QVariantList>

#include <functional>

#include "session_service.h"

Q_MOC_INCLUDE("views/bank_views.h")

class QImage;
class QNetworkAccessManager;

namespace Zalos::Core::Views { class QrCodeView; }

namespace Zalos::Core::Network {

class UserProfile : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS

    Q_PROPERTY(QString userId READ userId NOTIFY changed FINAL)
    Q_PROPERTY(bool isSelf READ isSelf NOTIFY changed FINAL)
    Q_PROPERTY(bool isOnline READ isOnline NOTIFY presenceChanged FINAL)
    Q_PROPERTY(QString displayName READ displayName NOTIFY changed FINAL)
    Q_PROPERTY(QString zaloName READ zaloName NOTIFY changed FINAL)
    Q_PROPERTY(QString avatar READ avatar NOTIFY changed FINAL)
    Q_PROPERTY(QString fullAvatar READ fullAvatar NOTIFY changed FINAL)
    Q_PROPERTY(bool feedBlocked READ feedBlocked NOTIFY changed FINAL)
    Q_PROPERTY(QString cover READ cover NOTIFY changed FINAL)
    Q_PROPERTY(int gender READ gender NOTIFY changed FINAL)
    Q_PROPERTY(QString dob READ dob NOTIFY changed FINAL)
    Q_PROPERTY(QString bio READ bio NOTIFY changed FINAL)
    Q_PROPERTY(QString phone READ phone NOTIFY changed FINAL)
    Q_PROPERTY(bool isFriend READ isFriend NOTIFY changed FINAL)
    Q_PROPERTY(int friendRequestState READ friendRequestState NOTIFY changed FINAL)
    Q_PROPERTY(bool isOfficial READ isOfficial NOTIFY changed FINAL)
    Q_PROPERTY(bool isBlocked READ isBlocked NOTIFY changed FINAL)
    Q_PROPERTY(bool isInactive READ isInactive NOTIFY changed FINAL)
    Q_PROPERTY(bool loading READ loading NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList relatedGroups READ relatedGroups NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList myAvatarHistory READ myAvatarHistory NOTIFY myAvatarHistoryChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::QrCodeView* myQr READ myQr CONSTANT FINAL)

public:
    struct Account {
        QString uid;
        QString cloudId;
        QString name;
        QString avatar;
        QString phone;
    };
    struct Group {
        QString name;
        QString avatar;
        int memberCount{0};
    };
    struct Hooks : ServiceHooks {
        std::function<Account()> account;
        std::function<QPair<QString, QString>(const QString& uid)> person;
        std::function<Group(const QString& groupId)> group;
        std::function<bool(const QString& uid)> isFriend;
        std::function<bool(const QString& uid)> isBlocked;
        std::function<bool(const QString& uid)> isOnline;
        std::function<bool(const QString& uid)> isInactive;
        std::function<bool(const QString& uid, const QString& name)> isOfficial;
        std::function<int(const QString& uid)> pendingRequest;
        std::function<bool()> windowOpen;
        std::function<void(const QString& uid, const QString& name, const QString& avatar, const QJsonObject& profile)> remember;
        std::function<QString(const QString& uid)> knownFullAvatar;
        std::function<void(const QString& uid, const QString& url, const QString& thumb)> rememberFullAvatar;
        std::function<QString()> downloadDir;
        std::function<void(const QString& path)> openQrForward;
    };

    explicit UserProfile(Hooks hooks, QObject* parent = nullptr);

    static QString backgroundOf(const QJsonObject& profile);
    static QString fullAvatarIn(const QJsonValue& reply);
    static int friendRequestStateOf(const QJsonObject& status);

    QString userId() const { return m_shown.userId; }
    bool isSelf() const;
    bool isOnline() const;
    QString displayName() const { return m_shown.displayName; }
    QString zaloName() const { return m_shown.zaloName; }
    QString avatar() const { return m_shown.avatar; }
    QString fullAvatar() const { return m_fullAvatar; }
    bool feedBlocked() const { return m_feedBlockedIds.contains(m_shown.userId); }
    QString cover() const { return m_shown.cover; }
    int gender() const { return m_shown.gender; }
    QString dob() const;
    QString bio() const { return m_shown.status; }
    QString phone() const { return m_shown.phoneNumber; }
    bool isFriend() const { return m_shown.isFriend; }
    int friendRequestState() const { return m_shown.friendRequestState; }
    bool isOfficial() const;
    bool isBlocked() const { return m_shown.isBlocked; }
    bool isInactive() const;
    bool loading() const { return m_loading; }
    QVariantList relatedGroups() const { return m_relatedGroups; }
    QVariantList myAvatarHistory() const { return m_myAvatarHistory; }
    Zalos::Core::Views::QrCodeView* myQr();
    QImage myQrImage();

    void show(const QString& userId);
    void setMine(const QJsonObject& profile);
    void syncMine();
    void setFriend(const QString& uid, bool on);
    void setBlocked(const QString& uid, bool on);
    void setFriendRequestState(const QString& uid, int state);
    void reset();

    Q_INVOKABLE void setFeedBlocked(bool blocked);
    Q_INVOKABLE bool hasEdits(const QString& name, int gender, const QString& dob, const QString& bio) const;
    Q_INVOKABLE void saveEdits(const QString& name, int gender, const QString& dob, const QString& bio);
    Q_INVOKABLE void updateMyProfile(const QString& name, int gender, const QString& dob, const QString& bio);
    Q_INVOKABLE void changeMyAvatar(const QString& fileUrlOrPath);
    Q_INVOKABLE void loadMyAvatarHistory();
    Q_INVOKABLE void reuseMyAvatar(const QString& photoId);
    Q_INVOKABLE void deleteMyAvatar(const QString& photoId);
    Q_INVOKABLE void loadMyQr();
    Q_INVOKABLE bool saveMyQrPng();
    Q_INVOKABLE bool shareMyQr();
    Q_INVOKABLE bool copyMyQrImage();

    void setRelatedGroupsForTesting(const QVariantList& groups) { m_relatedGroups = groups; emit changed(); }
    void useQrNetworkForTesting(QNetworkAccessManager* network) { m_qrNet = network; }

signals:
    void changed();
    void presenceChanged();
    void opened();
    void updateFinished(bool ok);
    void myAvatarHistoryChanged();
    void myNameChanged(const QString& name);
    void myAvatarChanged(const QString& avatar);
    void myProfileChanged();
    void myProfileSaved();

private:
    struct Data {
        QString userId;
        QString displayName;
        QString zaloName;
        QString avatar;
        QString cover;
        int gender{0};
        qint64 dob{0};
        QString sdob;
        QString status;
        QString phoneNumber;
        bool isFriend{false};
        bool isBlocked{false};
        int friendRequestState{0};
    };

    bool isShowing(const QString& uid) const;
    void loadFullAvatar(const QString& userId);
    void loadFriendRequestState(const QString& userId);
    void loadRelatedGroups(const QString& userId);
    void loadDetails(const QString& userId);
    void applyDetails(const QString& userId, const QJsonObject& p);
    void refreshMyAvatar(const QString& doneVi, const QString& doneEn);
    void syncMyQrAvatar();
    void fetchQrPicture(const QString& url, const std::function<void(const QImage&)>& done);

    Hooks m_hooks;
    Data m_shown;
    Data m_mine;
    QString m_fullAvatar;
    bool m_fullAvatarKnown{false};
    bool m_loading{false};
    QVariantList m_relatedGroups;
    QSet<QString> m_feedBlockedIds;
    QVariantList m_myAvatarHistory;
    Zalos::Core::Views::QrCodeView* m_myQr{nullptr};
    QNetworkAccessManager* m_qrNet{nullptr};
    QString m_myQrAvatarUrl;
};

}
