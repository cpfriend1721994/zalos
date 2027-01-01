#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QVariant>
#include <QVariantList>

#include "models/conversation_shared_model.h"
#include "models/row_list_model.h"
#include "models/shared_item.h"

Q_MOC_INCLUDE("network/zalo_client.h")

namespace Zalos::Core::Network { class ZaloClient; }

namespace Zalos::Core::Views {

class SharedPreviewModel : public Models::RowListModel {
    Q_OBJECT

public:
    explicit SharedPreviewModel(QObject* parent = nullptr) : RowListModel(parent) {}

    void setRows(QList<Models::SharedItem> rows) { applyRows(m_rows, std::move(rows)); }

private:
    int rowTotal() const override { return int(m_rows.size()); }
    const void* rowAt(int row) const override { return &m_rows.at(row); }
    std::span<const Models::RowColumn> columns() const override;

    QList<Models::SharedItem> m_rows;
};

struct SharedViewerItems {
    QVariantList items;
    int index{0};
};

SharedViewerItems sharedViewerItems(const QVector<Models::SharedItem>& shared, const QString& msgId);

class ConversationInfoView : public QObject {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Network::ZaloClient* client READ client WRITE setClient NOTIFY clientChanged FINAL)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)
    Q_PROPERTY(QString detailSection READ detailSection WRITE setDetailSection NOTIFY detailSectionChanged FINAL)
    Q_PROPERTY(QString sectionTitle READ sectionTitle NOTIFY sectionTextChanged FINAL)
    Q_PROPERTY(QString searchHint READ searchHint NOTIFY sectionTextChanged FINAL)
    Q_PROPERTY(QString emptyIcon READ emptyIcon NOTIFY sectionTextChanged FINAL)
    Q_PROPERTY(QString emptyTitle READ emptyTitle NOTIFY sectionTextChanged FINAL)
    Q_PROPERTY(QString emptySubtitle READ emptySubtitle NOTIFY sectionTextChanged FINAL)
    Q_PROPERTY(Zalos::Core::Models::ConversationSharedModel* detailModel READ detailModel CONSTANT FINAL)
    Q_PROPERTY(bool hasConversation READ hasConversation NOTIFY flagsChanged FINAL)
    Q_PROPERTY(bool canRename READ canRename NOTIFY flagsChanged FINAL)
    Q_PROPERTY(bool isCommunity READ isCommunity NOTIFY flagsChanged FINAL)
    Q_PROPERTY(QString groupDesc READ groupDesc NOTIFY groupDescChanged FINAL)
    Q_PROPERTY(int ttlIndex READ ttlIndex NOTIFY ttlChanged FINAL)
    Q_PROPERTY(QString myRole READ myRole NOTIFY membersChanged FINAL)
    Q_PROPERTY(QVariantList members READ members NOTIFY membersChanged FINAL)
    Q_PROPERTY(int membersCount READ membersCount NOTIFY membersChanged FINAL)
    Q_PROPERTY(QVariantList memberPreview READ memberPreview NOTIFY membersChanged FINAL)
    Q_PROPERTY(int sharedMediaCount READ sharedMediaCount NOTIFY sharedChanged FINAL)
    Q_PROPERTY(int sharedFilesCount READ sharedFilesCount NOTIFY sharedChanged FINAL)
    Q_PROPERTY(int sharedLinksCount READ sharedLinksCount NOTIFY sharedChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::SharedPreviewModel* mediaPreview READ mediaPreview CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Views::SharedPreviewModel* filePreview READ filePreview CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Views::SharedPreviewModel* linkPreview READ linkPreview CONSTANT FINAL)

public:
    static constexpr int kMemberPreviewLimit = 4;
    static constexpr int kMediaPreviewLimit = 8;
    static constexpr int kFilePreviewLimit = 3;
    static constexpr int kSharedRefreshDelayMs = 400;

    explicit ConversationInfoView(QObject* parent = nullptr);

    Network::ZaloClient* client() const;
    void setClient(Network::ZaloClient* client);
    bool active() const { return m_active; }
    void setActive(bool active);
    QString detailSection() const { return m_detailSection; }
    void setDetailSection(const QString& section);
    QString sectionTitle() const;
    QString searchHint() const;
    QString emptyIcon() const;
    QString emptyTitle() const;
    QString emptySubtitle() const;
    Models::ConversationSharedModel* detailModel() { return &m_detailModel; }

    bool hasConversation() const { return m_flags.hasConversation; }
    bool canRename() const { return m_flags.canRename; }
    bool isCommunity() const { return m_flags.isCommunity; }
    QString groupDesc() const { return m_groupDesc; }
    int ttlIndex() const;
    QString myRole() const { return m_myRole; }
    QVariantList members() const { return m_members; }
    int membersCount() const { return int(m_members.size()); }
    QVariantList memberPreview() const { return m_memberPreview; }
    int sharedMediaCount() const { return int(m_sharedMedia.size()); }
    int sharedFilesCount() const { return int(m_sharedFiles.size()); }
    int sharedLinksCount() const { return int(m_sharedLinks.size()); }
    SharedPreviewModel* mediaPreview() { return &m_mediaPreview; }
    SharedPreviewModel* filePreview() { return &m_filePreview; }
    SharedPreviewModel* linkPreview() { return &m_linkPreview; }

    Q_INVOKABLE void setTtlIndex(int index);
    Q_INVOKABLE void openViewer(const QString& msgId);
    Q_INVOKABLE void openAvatar();
    Q_INVOKABLE void saveReminder(const QString& reminderId, const QString& title, const QString& dateText,
                                  const QString& timeText, const QString& emoji, int repeat);

signals:
    void clientChanged();
    void activeChanged();
    void detailSectionChanged();
    void sectionTextChanged();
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
        bool canRename{false};
        bool isCommunity{false};
        bool operator==(const Flags&) const = default;
    };

    void onCurrentConversationChanged();
    void refreshMembers();
    void refreshShared();
    void requestServerShared();
    void publishShared();
    void syncDetail(const QString& section, const QVariantList& rows);
    void syncSharedDetail();
    void refreshTtl();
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
    Models::ConversationSharedModel m_detailModel;
    QString m_trackedConvId;
    QString m_shownThumb;
    Flags m_flags;
    QString m_groupDesc;
    qint64 m_ttl{0};
    QString m_myRole;
    QVariantList m_members;
    QVariantList m_memberPreview;
    QVector<Models::SharedItem> m_sharedMedia;
    QVector<Models::SharedItem> m_sharedFiles;
    QVector<Models::SharedItem> m_sharedLinks;
    SharedPreviewModel m_mediaPreview;
    SharedPreviewModel m_filePreview;
    SharedPreviewModel m_linkPreview;
    QTimer m_sharedTimer;
};

}
