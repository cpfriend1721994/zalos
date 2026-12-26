#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QVariant>
#include <QVariantList>

Q_MOC_INCLUDE("network/zalo_client.h")

namespace Zalos::Core::Network { class ZaloClient; }

namespace Zalos::Core::Views {

class ConversationInfoView : public QObject {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Network::ZaloClient* client READ client WRITE setClient NOTIFY clientChanged FINAL)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)
    Q_PROPERTY(QString detailSection READ detailSection WRITE setDetailSection NOTIFY detailSectionChanged FINAL)
    Q_PROPERTY(bool hasConversation READ hasConversation NOTIFY flagsChanged FINAL)
    Q_PROPERTY(bool hiddenNow READ hiddenNow NOTIFY flagsChanged FINAL)
    Q_PROPERTY(bool showHide READ showHide NOTIFY flagsChanged FINAL)
    Q_PROPERTY(bool showManage READ showManage NOTIFY flagsChanged FINAL)
    Q_PROPERTY(bool showAdd READ showAdd NOTIFY flagsChanged FINAL)
    Q_PROPERTY(bool showDisband READ showDisband NOTIFY flagsChanged FINAL)
    Q_PROPERTY(bool showLeave READ showLeave NOTIFY flagsChanged FINAL)
    Q_PROPERTY(bool showDeleteHistory READ showDeleteHistory NOTIFY flagsChanged FINAL)
    Q_PROPERTY(bool showBlockReport READ showBlockReport NOTIFY flagsChanged FINAL)
    Q_PROPERTY(bool canRename READ canRename NOTIFY flagsChanged FINAL)
    Q_PROPERTY(bool isCommunity READ isCommunity NOTIFY flagsChanged FINAL)
    Q_PROPERTY(int actionCount READ actionCount NOTIFY flagsChanged FINAL)
    Q_PROPERTY(int actionColumns READ actionColumns NOTIFY flagsChanged FINAL)
    Q_PROPERTY(QString groupDesc READ groupDesc NOTIFY groupDescChanged FINAL)
    Q_PROPERTY(int ttlIndex READ ttlIndex NOTIFY ttlChanged FINAL)
    Q_PROPERTY(QString myRole READ myRole NOTIFY membersChanged FINAL)
    Q_PROPERTY(QVariantList members READ members NOTIFY membersChanged FINAL)
    Q_PROPERTY(int membersCount READ membersCount NOTIFY membersChanged FINAL)
    Q_PROPERTY(QVariantList memberPreview READ memberPreview NOTIFY membersChanged FINAL)
    Q_PROPERTY(QVariantList sharedMedia READ sharedMedia NOTIFY sharedChanged FINAL)
    Q_PROPERTY(QVariantList sharedFiles READ sharedFiles NOTIFY sharedChanged FINAL)
    Q_PROPERTY(QVariantList sharedLinks READ sharedLinks NOTIFY sharedChanged FINAL)

public:
    static constexpr int kMemberPreviewLimit = 4;
    static constexpr int kSharedRefreshDelayMs = 400;

    explicit ConversationInfoView(QObject* parent = nullptr);

    Network::ZaloClient* client() const;
    void setClient(Network::ZaloClient* client);
    bool active() const { return m_active; }
    void setActive(bool active);
    QString detailSection() const { return m_detailSection; }
    void setDetailSection(const QString& section);

    bool hasConversation() const { return m_flags.hasConversation; }
    bool hiddenNow() const { return m_flags.hiddenNow; }
    bool showHide() const { return m_flags.showHide; }
    bool showManage() const { return m_flags.showManage; }
    bool showAdd() const { return m_flags.showAdd; }
    bool showDisband() const { return m_flags.showDisband; }
    bool showLeave() const { return m_flags.showLeave; }
    bool showDeleteHistory() const { return m_flags.showDeleteHistory; }
    bool showBlockReport() const { return m_flags.showBlockReport; }
    bool canRename() const { return m_flags.canRename; }
    bool isCommunity() const { return m_flags.isCommunity; }
    int actionCount() const { return m_flags.actionCount; }
    int actionColumns() const { return m_flags.actionColumns; }
    QString groupDesc() const { return m_groupDesc; }
    int ttlIndex() const;
    QString myRole() const { return m_myRole; }
    QVariantList members() const { return m_members; }
    int membersCount() const { return int(m_members.size()); }
    QVariantList memberPreview() const { return m_memberPreview; }
    QVariantList sharedMedia() const { return m_sharedMedia; }
    QVariantList sharedFiles() const { return m_sharedFiles; }
    QVariantList sharedLinks() const { return m_sharedLinks; }

    Q_INVOKABLE void setTtlIndex(int index);
    Q_INVOKABLE void openViewer(const QString& msgId);
    Q_INVOKABLE void openAvatar();
    Q_INVOKABLE void saveReminder(const QString& reminderId, const QString& title, const QString& dateText,
                                  const QString& timeText, const QString& emoji, int repeat);

signals:
    void clientChanged();
    void activeChanged();
    void detailSectionChanged();
    void flagsChanged();
    void groupDescChanged();
    void ttlChanged();
    void membersChanged();
    void sharedChanged();
    void viewerRequested(const QVariant& items, int index);
    void viewerUpgraded(const QString& shownUrl, const QVariant& items);

private:
    struct Flags {
        bool hasConversation{false};
        bool hiddenNow{false};
        bool showHide{false};
        bool showManage{false};
        bool showAdd{false};
        bool showDisband{false};
        bool showLeave{false};
        bool showDeleteHistory{false};
        bool showBlockReport{false};
        bool canRename{false};
        bool isCommunity{false};
        int actionCount{2};
        int actionColumns{2};
        bool operator==(const Flags&) const = default;
    };

    void onCurrentConversationChanged();
    void refreshMembers();
    void refreshShared();
    void requestServerShared();
    void refreshTtl();
    void refreshHide();
    void refreshGroupDesc();
    void prefetchAvatar();
    void upgradeShownAvatar(const QString& threadId);
    QVariantList avatarItems(const QString& url) const;
    void consumeSectionRequest();
    void updateFlags();
    Flags computeFlags() const;

    QPointer<Network::ZaloClient> m_client;
    bool m_active{false};
    QString m_detailSection;
    QString m_trackedConvId;
    QString m_shownThumb;
    Flags m_flags;
    bool m_hidden{false};
    bool m_canHide{false};
    QString m_groupDesc;
    qint64 m_ttl{0};
    QString m_myRole;
    QVariantList m_members;
    QVariantList m_memberPreview;
    QVariantList m_sharedMedia;
    QVariantList m_sharedFiles;
    QVariantList m_sharedLinks;
    QTimer m_sharedTimer;
};

}
