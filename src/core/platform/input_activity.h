#pragma once

#include <QObject>

namespace Zalos::Core::Platform {

class InputActivity : public QObject {
    Q_OBJECT
public:
    explicit InputActivity(QObject* parent = nullptr);

signals:
    void activity();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
};

}
