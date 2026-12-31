#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Views {

class UiActions : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(UiActions)
    QML_SINGLETON

public:
    explicit UiActions(QObject* parent = nullptr) : QObject(parent) {}

    Q_INVOKABLE double sliderValue(double x, double width, double from, double to, double step, double current) const;
    Q_INVOKABLE QString welcomeButtonText(int slide, int slot, bool antiPeeking, bool english) const;
    Q_INVOKABLE QString welcomeButtonIcon(int slide, int slot) const;
    Q_INVOKABLE void runWelcomeButton(int slide, int slot) const;
};

}
