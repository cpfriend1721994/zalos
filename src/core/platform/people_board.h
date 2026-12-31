#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Platform {

struct BoardPerson {
    QString uid;
    QString name;
    QString avatarUrl;
    QString detail;
    QString tip;
    QString icon;
    QVariantList memberAvatars;
    int memberCount{0};
    bool isGroup{false};
    bool online{false};
    bool accent{false};

    friend bool operator==(const BoardPerson&, const BoardPerson&) = default;
};

struct BoardSection {
    QString key;
    QString title;
    QString hint;
    QString dismissTip;
    int maxRows{1};
    QList<BoardPerson> people;

    friend bool operator==(const BoardSection&, const BoardSection&) = default;
};

struct PeopleBoard {
    Q_GADGET
    QML_ANONYMOUS

public:
    QList<BoardSection> sections;

    friend bool operator==(const PeopleBoard&, const PeopleBoard&) = default;
};

}
