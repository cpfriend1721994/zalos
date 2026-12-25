#pragma once

#include <QObject>

namespace Zalos::Core::Platform {

class InputActivity : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool touchActive READ touchActive NOTIFY touchActiveChanged FINAL)

public:
    explicit InputActivity(QObject* parent = nullptr);
    ~InputActivity() override;
    static inline InputActivity* s_instance = nullptr;

    bool touchActive() const;

signals:
    void activity();
    void used();
    void touchActiveChanged();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void setTouchActive(bool active);

    bool m_touchActive{false};
};

}
