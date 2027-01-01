// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace zcall::audio {

class Recorder {
public:
    static Recorder& instance();
    void setEnabled(bool on);
    bool enabled() const;
    void mic(const int16_t* pcm, int samples);
    void played(const int16_t* pcm, int samples);

private:
    void openFile();
    void closeFile();
    void writeHeader();
    void writeFrame(const std::vector<int16_t>& pcm);

    mutable std::mutex m_mutex;
    std::FILE* m_file{nullptr};
    std::string m_path;
    uint32_t m_dataBytes{0};
    int m_framesSinceHeader{0};
    std::size_t m_playedSinceMic{0};
    std::deque<std::vector<int16_t>> m_played;
};

}
