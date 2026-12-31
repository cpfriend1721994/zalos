#include "curl_runtime.h"
#include "core/base/dynlib.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace Zalos::Core::Network::Curl {

namespace {

constexpr int kOptWriteData = 10001;
constexpr int kOptUrl = 10002;
constexpr int kOptProxy = 10004;
constexpr int kOptErrorBuffer = 10010;
constexpr int kOptLowSpeedLimit = 19;
constexpr int kOptLowSpeedTime = 20;
constexpr int kOptHttpHeader = 10023;
constexpr int kOptHeaderData = 10029;
constexpr int kOptWriteFunction = 20011;
constexpr int kOptNoProgress = 43;
constexpr int kOptNoBody = 44;
constexpr int kOptFollowLocation = 52;
constexpr int kOptXferInfoData = 10057;
constexpr int kOptHeaderFunction = 20079;
constexpr int kOptHttpGet = 80;
constexpr int kOptNoSignal = 99;
constexpr int kOptAcceptEncoding = 10102;
constexpr int kOptConnectTimeoutMs = 156;
constexpr int kOptProtocols = 181;
constexpr int kOptXferInfoFunction = 20219;
constexpr int kOptSuppressConnectHeaders = 265;
constexpr int kOptProtocolsStr = 10318;
constexpr int kMultiOptPipelining = 3;
constexpr int kMultiOptMaxConnects = 6;
constexpr int kMultiOptMaxHostConnections = 7;
constexpr long kPipeMultiplex = 2;
constexpr long kMaxHostConnections = 6;
constexpr long kMaxConnects = 24;
constexpr int kIdlePollMs = 5000;
constexpr int kIdleReleaseMs = 60000;
constexpr int kMsgDone = 1;
constexpr int kInfoResponseCode = 0x200002;
constexpr long kGlobalDefault = 3;
constexpr long kProtoHttp = 1;
constexpr long kProtoHttps = 2;
constexpr int kErrorSize = 256;

using WriteFn = size_t (*)(char*, size_t, size_t, void*);
using XferInfoFn = int (*)(void*, qint64, qint64, qint64, qint64);

struct CurlMsg {
    int msg;
    void* easy;
    union {
        void* whatever;
        int result;
    } data;
};

struct Api {
    Base::DynLib lib;
    int (*globalInit)(long){nullptr};
    void* (*easyInit)(){nullptr};
    int (*easySetopt)(void*, int, ...){nullptr};
    int (*easyPerform)(void*){nullptr};
    int (*easyGetinfo)(void*, int, ...){nullptr};
    void (*easyCleanup)(void*){nullptr};
    const char* (*easyStrerror)(int){nullptr};
    void* (*slistAppend)(void*, const char*){nullptr};
    void (*slistFreeAll)(void*){nullptr};
    char* (*versionText)(){nullptr};
    void* (*multiInit)(){nullptr};
    int (*multiCleanup)(void*){nullptr};
    int (*multiAddHandle)(void*, void*){nullptr};
    int (*multiRemoveHandle)(void*, void*){nullptr};
    int (*multiPerform)(void*, int*){nullptr};
    int (*multiPoll)(void*, void*, unsigned, int, int*){nullptr};
    CurlMsg* (*multiInfoRead)(void*, int*){nullptr};
    int (*multiSetopt)(void*, int, ...){nullptr};
    int (*multiWakeup)(void*){nullptr};
    QString reason;
    bool ok{false};
    bool multiOk{false};
};

std::atomic<bool> g_disabled{false};
std::atomic<bool> g_stopping{false};
std::atomic<int> g_activeSubmitters{0};
std::atomic<int> g_idleReleaseMs{kIdleReleaseMs};
std::atomic<int> g_idleReleases{0};

Api& loaded() {
    static Api api;
    static std::once_flag once;
    std::call_once(once, []() {
#if defined(Q_OS_MACOS)
        api.lib.openAny({"libcurl.4.dylib", "libcurl.dylib"});
#elif defined(Q_OS_WIN)
        api.lib.openAny({"libcurl.dll", "libcurl-x64.dll"});
#else
        api.lib.openAny({"libcurl.so.4", "libcurl-gnutls.so.4"});
#endif
        if (!api.lib.isOpen()) {
            api.reason = QStringLiteral("libcurl.so.4 not found");
            return;
        }
        const bool symbols = api.lib.bind("curl_global_init", api.globalInit)
                             && api.lib.bind("curl_easy_init", api.easyInit)
                             && api.lib.bind("curl_easy_setopt", api.easySetopt)
                             && api.lib.bind("curl_easy_perform", api.easyPerform)
                             && api.lib.bind("curl_easy_getinfo", api.easyGetinfo)
                             && api.lib.bind("curl_easy_cleanup", api.easyCleanup)
                             && api.lib.bind("curl_easy_strerror", api.easyStrerror)
                             && api.lib.bind("curl_slist_append", api.slistAppend)
                             && api.lib.bind("curl_slist_free_all", api.slistFreeAll)
                             && api.lib.bind("curl_version", api.versionText);
        if (!symbols) {
            api.reason = QStringLiteral("libcurl symbols missing");
            return;
        }
        if (api.globalInit(kGlobalDefault) != Ok) {
            api.reason = QStringLiteral("curl_global_init failed");
            return;
        }
        api.multiOk = api.lib.bind("curl_multi_init", api.multiInit)
                      && api.lib.bind("curl_multi_cleanup", api.multiCleanup)
                      && api.lib.bind("curl_multi_add_handle", api.multiAddHandle)
                      && api.lib.bind("curl_multi_remove_handle", api.multiRemoveHandle)
                      && api.lib.bind("curl_multi_perform", api.multiPerform)
                      && api.lib.bind("curl_multi_poll", api.multiPoll)
                      && api.lib.bind("curl_multi_info_read", api.multiInfoRead)
                      && api.lib.bind("curl_multi_setopt", api.multiSetopt)
                      && api.lib.bind("curl_multi_wakeup", api.multiWakeup);
        api.ok = true;
    });
    return api;
}

struct Context {
    const Callbacks* callbacks{nullptr};
    bool cancelled{false};

    bool stop() {
        if (!cancelled && callbacks && callbacks->cancelled && callbacks->cancelled()) cancelled = true;
        return cancelled;
    }
};

size_t onWrite(char* ptr, size_t size, size_t count, void* user) {
    auto* ctx = static_cast<Context*>(user);
    const size_t total = size * count;
    if (ctx->stop()) return total == 0 ? 1 : 0;
    if (ctx->callbacks && ctx->callbacks->data && !ctx->callbacks->data(ptr, qsizetype(total))) {
        ctx->cancelled = true;
        return total == 0 ? 1 : 0;
    }
    return total;
}

size_t onHeader(char* ptr, size_t size, size_t count, void* user) {
    auto* ctx = static_cast<Context*>(user);
    const size_t total = size * count;
    if (ctx->stop()) return total == 0 ? 1 : 0;
    if (ctx->callbacks && ctx->callbacks->headerLine) ctx->callbacks->headerLine(QByteArray(ptr, qsizetype(total)));
    return total;
}

int onProgress(void* user, qint64, qint64, qint64, qint64) {
    return static_cast<Context*>(user)->stop() ? 1 : 0;
}

struct Job {
    void* easy{nullptr};
    void* headerList{nullptr};
    char errorBuffer[kErrorSize] = {};
    Context ctx;
    std::mutex mutex;
    std::condition_variable cv;
    bool done{false};
    int code{0};
    long status{0};
};

void configure(Api& api, Job& job, const Transfer& transfer, const Callbacks& callbacks) {
    void* easy = job.easy;
    for (const QByteArray& line : transfer.headers) {
        void* next = api.slistAppend(job.headerList, line.constData());
        if (!next) break;
        job.headerList = next;
    }
    job.ctx.callbacks = &callbacks;
    const WriteFn writeFn = &onWrite;
    const WriteFn headerFn = &onHeader;
    const XferInfoFn progressFn = &onProgress;

    api.easySetopt(easy, kOptUrl, transfer.url.constData());
    if (!transfer.proxy.isEmpty()) api.easySetopt(easy, kOptProxy, transfer.proxy.constData());
    api.easySetopt(easy, kOptNoSignal, 1L);
    api.easySetopt(easy, kOptSuppressConnectHeaders, 1L);
    api.easySetopt(easy, kOptFollowLocation, 0L);
    if (api.easySetopt(easy, kOptProtocolsStr, "http,https") != Ok)
        api.easySetopt(easy, kOptProtocols, kProtoHttp | kProtoHttps);
    if (transfer.headOnly)
        api.easySetopt(easy, kOptNoBody, 1L);
    else
        api.easySetopt(easy, kOptHttpGet, 1L);
    if (transfer.decodeContent) api.easySetopt(easy, kOptAcceptEncoding, "");
    api.easySetopt(easy, kOptConnectTimeoutMs, long(qMax(1, transfer.connectTimeoutMs)));
    if (transfer.stallTimeoutMs > 0) {
        api.easySetopt(easy, kOptLowSpeedLimit, 1L);
        api.easySetopt(easy, kOptLowSpeedTime, long(qMax(1, (transfer.stallTimeoutMs + 999) / 1000)));
    }
    if (job.headerList) api.easySetopt(easy, kOptHttpHeader, job.headerList);
    api.easySetopt(easy, kOptErrorBuffer, job.errorBuffer);
    api.easySetopt(easy, kOptWriteFunction, writeFn);
    api.easySetopt(easy, kOptWriteData, &job.ctx);
    api.easySetopt(easy, kOptHeaderFunction, headerFn);
    api.easySetopt(easy, kOptHeaderData, &job.ctx);
    api.easySetopt(easy, kOptNoProgress, 0L);
    api.easySetopt(easy, kOptXferInfoFunction, progressFn);
    api.easySetopt(easy, kOptXferInfoData, &job.ctx);
}

void collect(Api& api, Job& job, int code) {
    job.code = code;
    api.easyGetinfo(job.easy, kInfoResponseCode, &job.status);
    if (job.ctx.cancelled && job.code != Ok) job.code = AbortedByCallback;
}

Result finishResult(Api& api, const Job& job) {
    Result result;
    result.code = job.code;
    result.httpStatus = int(job.status);
    if (result.code != Ok) {
        result.message = job.errorBuffer[0] ? QString::fromUtf8(job.errorBuffer)
                                            : QString::fromUtf8(api.easyStrerror(result.code));
    }
    return result;
}

void release(Api& api, Job& job) {
    if (job.easy) api.easyCleanup(job.easy);
    job.easy = nullptr;
    if (job.headerList) api.slistFreeAll(job.headerList);
    job.headerList = nullptr;
}

class MultiWorker {
public:
    enum class SubmitStatus { Queued, Fallback, Stopping };

    MultiWorker(const MultiWorker&) = delete;
    MultiWorker& operator=(const MultiWorker&) = delete;

    static MultiWorker& instance() {
        static MultiWorker worker;
        return worker;
    }

    static SubmitStatus trySubmit(Job* job) {
        struct Guard {
            ~Guard() { g_activeSubmitters.fetch_sub(1); }
        };
        g_activeSubmitters.fetch_add(1);
        Guard guard;
        if (g_stopping.load()) return SubmitStatus::Stopping;
        return instance().submit(job);
    }

    SubmitStatus submit(Job* job) {
        Api& api = loaded();
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_stopping) return SubmitStatus::Stopping;
        if (!api.multiOk || m_failed) return SubmitStatus::Fallback;
        if (!m_started && !start(api)) {
            m_failed = true;
            return SubmitStatus::Fallback;
        }
        m_pending.push_back(job);
        api.multiWakeup(m_multi);
        return SubmitStatus::Queued;
    }

    ~MultiWorker() {
        g_stopping.store(true);
        while (g_activeSubmitters.load() != 0) std::this_thread::yield();
        Api& api = loaded();
        bool started = false;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_stopping = true;
            started = m_started;
            if (started && m_multi) api.multiWakeup(m_multi);
        }
        if (started) m_thread.join();
        if (m_multi) {
            api.multiCleanup(m_multi);
            m_multi = nullptr;
        }
    }

private:
    MultiWorker() = default;

    static void* createMulti(Api& api) {
        void* multi = api.multiInit();
        if (!multi) return nullptr;
        api.multiSetopt(multi, kMultiOptPipelining, kPipeMultiplex);
        api.multiSetopt(multi, kMultiOptMaxHostConnections, kMaxHostConnections);
        api.multiSetopt(multi, kMultiOptMaxConnects, kMaxConnects);
        return multi;
    }

    void releaseIdleConnections(Api& api) {
        void* idle = nullptr;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_stopping || !m_pending.empty()) return;
            void* fresh = createMulti(api);
            if (!fresh) return;
            idle = std::exchange(m_multi, fresh);
        }
        api.multiCleanup(idle);
        g_idleReleases.fetch_add(1);
    }

    bool start(Api& api) {
        m_multi = createMulti(api);
        if (!m_multi) return false;
        m_thread = std::thread([this]() { run(); });
        m_started = true;
        return true;
    }

    void complete(Api& api, Job* job, int code) {
        collect(api, *job, code);
        release(api, *job);
        std::lock_guard<std::mutex> lock(job->mutex);
        job->done = true;
        job->cv.notify_all();
    }

    void drop(Api& api, Job* job, int code) {
        api.multiRemoveHandle(m_multi, job->easy);
        for (auto it = m_active.begin(); it != m_active.end(); ++it) {
            if (*it == job) {
                m_active.erase(it);
                break;
            }
        }
        complete(api, job, code);
    }

    void run() {
        Api& api = loaded();
        auto lastUse = std::chrono::steady_clock::now();
        bool warm = false;
        for (;;) {
            std::vector<Job*> fresh;
            bool stopping = false;
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                fresh.swap(m_pending);
                stopping = m_stopping;
            }
            if (stopping) {
                for (Job* job : fresh) complete(api, job, AbortedByCallback);
                break;
            }
            for (Job* job : fresh) {
                if (job->ctx.stop()) {
                    complete(api, job, AbortedByCallback);
                    continue;
                }
                if (api.multiAddHandle(m_multi, job->easy) != Ok) {
                    complete(api, job, UnsupportedProtocol);
                    continue;
                }
                m_active.push_back(job);
            }
            int running = 0;
            api.multiPerform(m_multi, &running);
            int left = 0;
            while (CurlMsg* msg = api.multiInfoRead(m_multi, &left)) {
                if (msg->msg != kMsgDone) continue;
                Job* done = nullptr;
                for (Job* job : m_active) {
                    if (job->easy == msg->easy) {
                        done = job;
                        break;
                    }
                }
                if (done) drop(api, done, msg->data.result);
            }
            const std::vector<Job*> snapshot = m_active;
            for (Job* job : snapshot) {
                if (job->ctx.stop()) drop(api, job, AbortedByCallback);
            }
            const int releaseMs = g_idleReleaseMs.load();
            if (!m_active.empty() || !fresh.empty()) {
                lastUse = std::chrono::steady_clock::now();
                warm = true;
            } else if (warm && std::chrono::steady_clock::now() - lastUse >= std::chrono::milliseconds(releaseMs)) {
                releaseIdleConnections(api);
                warm = false;
            }
            api.multiPoll(m_multi, nullptr, 0, m_active.empty() ? std::min(kIdlePollMs, releaseMs) : 100, nullptr);
        }
        const std::vector<Job*> rest = m_active;
        for (Job* job : rest) drop(api, job, AbortedByCallback);
        std::vector<Job*> leftover;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            leftover.swap(m_pending);
        }
        for (Job* job : leftover) complete(api, job, AbortedByCallback);
    }

    std::mutex m_mutex;
    std::thread m_thread;
    std::vector<Job*> m_pending;
    std::vector<Job*> m_active;
    void* m_multi{nullptr};
    bool m_started{false};
    bool m_failed{false};
    bool m_stopping{false};
};

}

bool available() {
    return !g_disabled.load() && loaded().ok;
}

QString version() {
    const Api& api = loaded();
    return api.ok && api.versionText ? QString::fromLatin1(api.versionText()) : QString();
}

QString unavailableReason() {
    if (g_disabled.load()) return QStringLiteral("disabled");
    return loaded().reason;
}

void setIdleReleaseMsForTesting(int ms) {
    g_idleReleaseMs.store(ms > 0 ? ms : kIdleReleaseMs);
}

int idleReleasesForTesting() {
    return g_idleReleases.load();
}

void setDisabledForTesting(bool disabled) {
    g_disabled.store(disabled);
}

Result perform(const Transfer& transfer, const Callbacks& callbacks) {
    Result result;
    Api& api = loaded();
    if (!available()) {
        result.code = UnsupportedProtocol;
        result.message = unavailableReason();
        return result;
    }
    if (callbacks.cancelled && callbacks.cancelled()) {
        result.code = AbortedByCallback;
        result.message = QString::fromUtf8(api.easyStrerror(AbortedByCallback));
        return result;
    }
    Job job;
    job.easy = api.easyInit();
    if (!job.easy) {
        result.code = UnsupportedProtocol;
        result.message = QStringLiteral("curl_easy_init failed");
        return result;
    }

    const bool multi = api.multiOk;
    configure(api, job, transfer, callbacks);

    if (multi) {
        const MultiWorker::SubmitStatus status = MultiWorker::trySubmit(&job);
        if (status == MultiWorker::SubmitStatus::Queued) {
            std::unique_lock<std::mutex> lock(job.mutex);
            job.cv.wait(lock, [&job]() { return job.done; });
            lock.unlock();
            return finishResult(api, job);
        }
        if (status == MultiWorker::SubmitStatus::Stopping) {
            collect(api, job, AbortedByCallback);
            result = finishResult(api, job);
            release(api, job);
            return result;
        }
    }

    collect(api, job, api.easyPerform(job.easy));
    result = finishResult(api, job);
    release(api, job);
    return result;
}

}
