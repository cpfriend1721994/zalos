#pragma once

#include <QObject>
#include <QQmlComponent>
#include <QQuickItem>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Views {

class UiActions : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(UiActions)
    QML_SINGLETON

public:
    explicit UiActions(QObject* parent = nullptr) : QObject(parent) {}

    Q_INVOKABLE void editText(QQuickItem* input, const QString& kind, int selectionStart, int selectionEnd) const;
    Q_INVOKABLE double sliderValue(double x, double width, double from, double to, double step, double current) const;
    Q_INVOKABLE QObject* createSubMenu(QQmlComponent* submenu, QQuickItem* row, QQuickItem* owner) const;
    Q_INVOKABLE QString welcomeButtonText(int slide, int slot, bool antiPeeking, bool english) const;
    Q_INVOKABLE QString welcomeButtonIcon(int slide, int slot) const;
    Q_INVOKABLE void runWelcomeButton(int slide, int slot) const;
};

}
