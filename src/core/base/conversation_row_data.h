#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

namespace Zalos::Core::Models {

struct ConversationRowData {
    Q_GADGET

public:
    QString id;
    QString name;
    QString avatarUrl;
    QString previewText;
    QString previewPrefix;
    QString typingName;
    QString timestamp;
    QString tag;
    QString tagColor;
    QVariantList memberAvatars;
    double lastTs{0.0};
    int memberCount{0};
    int unreadCount{0};
    int labelId{0};
    bool isOnline{false};
    bool isGroup{false};
    bool isOfficial{false};
    bool isMuted{false};
    bool isPinned{false};
    bool isTyping{false};
    bool isHidden{false};
    bool isArchived{false};
    bool hasUnreadMention{false};
    bool hasDraft{false};
    bool hasLastMessage{false};

    friend bool operator==(const ConversationRowData&, const ConversationRowData&) = default;
};

}
