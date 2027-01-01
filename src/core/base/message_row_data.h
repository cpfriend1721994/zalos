#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>

namespace Zalos::Core::Models {

class MessageKinds {
    Q_GADGET
public:
    enum RowKind { RowBubble = 0, RowSystem = 1, RowEcard = 2, RowPoll = 3 };
    Q_ENUM(RowKind)
    enum CardKind { CardNone = 0, CardFile = 1, CardLink = 2, CardVoice = 3, CardCall = 4, CardContact = 5,
                    CardLocation = 6, CardBank = 7 };
    Q_ENUM(CardKind)
    enum LayoutFlag {
        FlagPhoto = 1,
        FlagSticker = 2,
        FlagBubbleless = 4,
        FlagJumbo = 8,
        FlagHasCard = 16,
        FlagUrgency = 32,
        FlagSharedHeader = 64,
        FlagAnimatedMedia = 128,
        FlagRecallDelete = 256,
        FlagRecallUndo = 512,
        FlagBankNote = 1024
    };
    Q_ENUM(LayoutFlag)
};

struct MessageRowData {
    Q_GADGET

public:
    QString id;
    QString senderId;
    QString senderName;
    QString senderAvatar;
    QString text;
    QString richText;
    QString displayText;
    QString linkifiedText;
    QString linkifiedDesc;
    QString messageType;
    QString status;
    QString time;
    QString href;
    QString mediaUrl;
    QString reaction;
    QString quoteMsgId;
    QString quoteSenderId;
    QString quoteSender;
    QString quoteText;
    QString quoteDisplayText;
    QVariant extra;
    QVariant pollData;
    QVariant mediaRun;
    QStringList seenUids;
    QStringList seenAvatars;
    double ts{0.0};
    double fileSize{0.0};
    int rowKind{0};
    int cardKind{0};
    int layoutFlags{0};
    int jumboEmojiSize{0};
    bool isMine{false};
    bool isRecalled{false};
    bool hasRichMarkup{false};
    bool dateSeparator{false};
    bool firstInGroup{false};
    bool lastInGroup{false};
    bool inMediaRun{false};
    bool runHead{false};
    bool showStatus{false};
    bool unreadMarker{false};
    bool hasUnreadReaction{false};
    bool pollCard{false};
    bool canReact{false};
    bool canReply{false};
    bool canForward{false};
    bool hasMenu{false};
    bool isLocal{false};
    bool mediaTooLarge{false};

    bool has(int flag) const { return (layoutFlags & flag) != 0; }

    friend bool operator==(const MessageRowData&, const MessageRowData&) = default;
};

}
