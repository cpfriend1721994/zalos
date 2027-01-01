#pragma once

#include <atomic>
#include <memory>

namespace Zalos::Core {

using StopFlag = std::shared_ptr<const std::atomic<bool>>;

class StopSource {
public:
    StopSource() = default;
    ~StopSource() { stop(); }
    StopSource(const StopSource&) = delete;
    StopSource& operator=(const StopSource&) = delete;

    StopFlag renew() {
        stop();
        m_flag = std::make_shared<std::atomic<bool>>(false);
        return m_flag;
    }

    void stop() {
        if (m_flag) m_flag->store(true);
        m_flag.reset();
    }

private:
    std::shared_ptr<std::atomic<bool>> m_flag;
};

}
