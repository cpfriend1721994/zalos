#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include <functional>

namespace Zalos::Core::Platform {

class IdleTrim : public QObject {
    Q_OBJECT

public:
    struct Hooks {
        std::function<bool()> busy;
        std::function<void()> light;
        std::function<void()> deep;
    };

    static constexpr int kLightMs = 60 * 1000;
    static constexpr int kDeepMs = 5 * 60 * 1000;

    explicit IdleTrim(Hooks hooks, QObject* parent = nullptr, int lightMs = kLightMs, int deepMs = kDeepMs);

    void noteInput();
    bool finished() const { return m_stage == Stage::Done; }

private:
    enum class Stage { Light, Deep, Done };

    void step();

    Hooks m_hooks;
    QTimer m_timer;
    QElapsedTimer m_sinceInput;
    int m_lightMs;
    int m_deepMs;
    Stage m_stage{Stage::Light};
};

}
