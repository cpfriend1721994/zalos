#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Platform {

struct PersonFact {
    QString value;
    QString label;

    friend bool operator==(const PersonFact&, const PersonFact&) = default;
};

struct PersonFacts {
    Q_GADGET
    QML_ANONYMOUS

public:
    QList<PersonFact> list;

    friend bool operator==(const PersonFacts&, const PersonFacts&) = default;
};

}
