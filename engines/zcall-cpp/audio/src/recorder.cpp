// SPDX-License-Identifier: BSD-3-Clause
#include "recorder.h"

#include "log.h"

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>

namespace zcall::audio {

namespace {

constexpr uint32_t kRate = 16000;
constexpr size_t kMaxPlayedFrames = 10;
constexpr int kHeaderEveryFrames = 50;

void putLe16(std::FILE* f, uint16_t v) {
    const uint8_t b[2] = {static_cast<uint8_t>(v & 0xff), static_cast<uint8_t>(v >> 8)};
    std::fwrite(b, 1, 2, f);
}

void putLe32(std::FILE* f, uint32_t v) {
    const uint8_t b[4] = {static_cast<uint8_t>(v & 0xff), static_cast<uint8_t>((v >> 8) & 0xff),
                          static_cast<uint8_t>((v >> 16) & 0xff), static_cast<uint8_t>(v >> 24)};
    std::fwrite(b, 1, 4, f);
}

}

Recorder& Recorder::instance() {
    static Recorder r;
    return r;
}

bool Recorder::enabled() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_file != nullptr;
}

void Recorder::setEnabled(bool on) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (on && !m_file) openFile();
    if (!on && m_file) closeFile();
}

void Recorder::openFile() {
    const char* dir = std::getenv("ZCALL_RECORD_DIR");
    if (!dir || !*dir) {
        logLine("record: no folder set");
        return;
    }
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    char stamp[64];
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
    ::localtime_r(&t, &tm);
    std::strftime(stamp, sizeof stamp, "zalos-call-%Y%m%d-%H%M%S", &tm);
    m_path = std::string(dir) + "/" + stamp + ".wav";
    m_file = std::fopen(m_path.c_str(), "w+b");
    if (!m_file) {
        logLine(std::string("record: cannot open file: ") + std::strerror(errno));
        return;
    }
    m_dataBytes = 0;
    m_framesSinceHeader = 0;
    m_playedSinceMic = 0;
    m_played.clear();
    writeHeader();
    logLine("record: started " + m_path);
}

void Recorder::closeFile() {
    writeHeader();
    std::fclose(m_file);
    m_file = nullptr;
    m_played.clear();
    logLine("record: saved " + m_path + " (" + std::to_string(m_dataBytes / (2 * kRate)) + " s)");
}

void Recorder::writeHeader() {
    std::fseek(m_file, 0, SEEK_SET);
    std::fwrite("RIFF", 1, 4, m_file);
    putLe32(m_file, 36 + m_dataBytes);
    std::fwrite("WAVEfmt ", 1, 8, m_file);
    putLe32(m_file, 16);
    putLe16(m_file, 1);
    putLe16(m_file, 1);
    putLe32(m_file, kRate);
    putLe32(m_file, kRate * 2);
    putLe16(m_file, 2);
    putLe16(m_file, 16);
    std::fwrite("data", 1, 4, m_file);
    putLe32(m_file, m_dataBytes);
    std::fseek(m_file, 0, SEEK_END);
    std::fflush(m_file);
}

void Recorder::played(const int16_t* pcm, int samples) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_file || samples <= 0) return;
    m_played.emplace_back(pcm, pcm + samples);
    const bool micSilent = m_playedSinceMic >= kMaxPlayedFrames;
    if (!micSilent) ++m_playedSinceMic;
    while (m_played.size() > kMaxPlayedFrames) {
        if (micSilent) writeFrame(m_played.front());
        m_played.pop_front();
    }
}

void Recorder::mic(const int16_t* pcm, int samples) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_file || samples <= 0) return;
    m_playedSinceMic = 0;
    std::vector<int16_t> out(static_cast<size_t>(samples));
    std::vector<int16_t> far;
    if (!m_played.empty()) {
        far = std::move(m_played.front());
        m_played.pop_front();
    }
    for (int i = 0; i < samples; ++i) {
        int32_t sum = pcm[i];
        if (static_cast<size_t>(i) < far.size()) sum += far[static_cast<size_t>(i)];
        out[static_cast<size_t>(i)] = static_cast<int16_t>(std::clamp<int32_t>(sum, -32768, 32767));
    }
    writeFrame(out);
}

void Recorder::writeFrame(const std::vector<int16_t>& pcm) {
    std::fwrite(pcm.data(), 2, pcm.size(), m_file);
    m_dataBytes += static_cast<uint32_t>(pcm.size()) * 2;
    if (++m_framesSinceHeader >= kHeaderEveryFrames) {
        m_framesSinceHeader = 0;
        writeHeader();
    }
}

}
