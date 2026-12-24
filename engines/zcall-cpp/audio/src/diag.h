// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "jitter.h"
#include "playout.h"

#include <array>
#include <condition_variable>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace zcall::audio {

class Mic;

struct PwNode {
    int quantum{0};
    int rate{0};
    int err{0};
    bool driver{false};
};

std::vector<std::pair<std::string, PwNode>> parsePwTop(const std::string& out);
int countResyncs(const std::string& journal);

struct DiagSignals {
    int64_t underruns{0};
    int playoutTicks{0};
    double mixMaxSec{0};
    bool hasMic{false};
    int micFrames{0};
    int micStalls{0};
    double micGapSec{0};
};

constexpr int64_t kDiagUnderrunAlarm = 10;
constexpr int kDiagMinTicks = 450;
constexpr double kDiagMixAlarmSec = 0.02;
constexpr int kDiagMicStallAlarm = 3;
constexpr double kDiagMicGapAlarmSec = 0.2;
constexpr double kDiagToolsGapSec = 60;

std::string diagProblem(const DiagSignals& s);
bool diagRunTools(bool forced, bool problem, double now, const std::optional<double>& lastRun);

class Diag {
public:
    static constexpr int kDiagSec = 10;

    Diag(Playout& playout, Mic* mic, std::string tag);
    ~Diag();
    Diag(const Diag&) = delete;
    Diag& operator=(const Diag&) = delete;
    void requestStop();

private:
    struct Sample {
        std::vector<std::pair<std::string, int64_t>> playout;
        Playout::DiagPeriod period;
        DiagSignals signals;
        std::string guard;
    };

    Sample collect();
    std::string line(const Sample& sample, const std::vector<std::pair<std::string, PwNode>>* nodes, int resyncs,
                     const std::string& rt);
    void loop();
    bool stopRequested();

    Playout& m_playout;
    Mic* m_mic;
    std::string m_tag;
    std::array<int64_t, size_t(Stat::Count)> m_prevStats{};
    std::map<std::string, int> m_prevErr;
    std::optional<double> m_lastToolRun;
    double m_since;
    bool m_forced;
    bool m_pw;
    bool m_journal;
    std::mutex m_stopLock;
    std::condition_variable m_stopCv;
    bool m_stop{false};
    std::thread m_thread;
};

}
