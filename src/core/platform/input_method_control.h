#pragma once

#include <QObject>

namespace Zalos::Core::Platform {

class InputMethodControl : public QObject {
    Q_OBJECT

public:
    explicit InputMethodControl(QObject* parent = nullptr);
    static inline InputMethodControl* s_instance = nullptr;

    Q_INVOKABLE void commit();
    Q_INVOKABLE void reset();
};

}
