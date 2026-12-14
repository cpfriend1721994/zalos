#include "curl_runtime.h"

#include <atomic>
#include <mutex>

#include <dlfcn.h>

namespace Zalos::Core::Network::Curl {

namespace {

constexpr int kOptWriteData = 10001;
constexpr int kOptUrl = 10002;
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
constexpr int kInfoResponseCode = 0x200002;
constexpr long kGlobalDefault = 3;
constexpr long kProtoHttp = 1;
constexpr long kProtoHttps = 2;
constexpr int kErrorSize = 256;

using WriteFn = size_t (*)(char*, size_t, size_t, void*);
using XferInfoFn = int (*)(void*, qint64, qint64, qint64, qint64);

struct Api {
    void* handle{nullptr};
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
    QString reason;
    bool ok{false};
};

std::atomic<bool> g_disabled{false};

template <typename Fn>
bool resolve(void* handle, const char* name, Fn* out) {
    *out = reinterpret_cast<Fn>(dlsym(handle, name));
    return *out != nullptr;
}

Api& loaded() {
    static Api api;
    static std::once_flag once;
    std::call_once(once, []() {
        for (const char* name : {"libcurl.so.4", "libcurl-gnutls.so.4"}) {
            api.handle = dlopen(name, RTLD_NOW | RTLD_LOCAL);
            if (api.handle) break;
        }
        if (!api.handle) {
            api.reason = QStringLiteral("libcurl.so.4 not found");
            return;
        }
        const bool symbols = resolve(api.handle, "curl_global_init", &api.globalInit)
                             && resolve(api.handle, "curl_easy_init", &api.easyInit)
                             && resolve(api.handle, "curl_easy_setopt", &api.easySetopt)
                             && resolve(api.handle, "curl_easy_perform", &api.easyPerform)
                             && resolve(api.handle, "curl_easy_getinfo", &api.easyGetinfo)
                             && resolve(api.handle, "curl_easy_cleanup", &api.easyCleanup)
                             && resolve(api.handle, "curl_easy_strerror", &api.easyStrerror)
                             && resolve(api.handle, "curl_slist_append", &api.slistAppend)
                             && resolve(api.handle, "curl_slist_free_all", &api.slistFreeAll)
                             && resolve(api.handle, "curl_version", &api.versionText);
        if (!symbols) {
            api.reason = QStringLiteral("libcurl symbols missing");
            return;
        }
        if (api.globalInit(kGlobalDefault) != Ok) {
            api.reason = QStringLiteral("curl_global_init failed");
            return;
        }
        api.ok = true;
    });
    return api;
}

struct Context {
    const Callbacks* callbacks{nullptr};
    bool cancelled{false};

    bool stop() {
        if (!cancelled && callbacks->cancelled && callbacks->cancelled()) cancelled = true;
        return cancelled;
    }
};

size_t onWrite(char* ptr, size_t size, size_t count, void* user) {
    auto* ctx = static_cast<Context*>(user);
    const size_t total = size * count;
    if (ctx->stop()) return 0;
    if (ctx->callbacks->data && !ctx->callbacks->data(ptr, qsizetype(total))) {
        ctx->cancelled = true;
        return 0;
    }
    return total;
}

size_t onHeader(char* ptr, size_t size, size_t count, void* user) {
    auto* ctx = static_cast<Context*>(user);
    const size_t total = size * count;
    if (ctx->stop()) return 0;
    if (ctx->callbacks->headerLine) ctx->callbacks->headerLine(QByteArray(ptr, qsizetype(total)));
    return total;
}

int onProgress(void* user, qint64, qint64, qint64, qint64) {
    return static_cast<Context*>(user)->stop() ? 1 : 0;
}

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
    void* easy = api.easyInit();
    if (!easy) {
        result.code = UnsupportedProtocol;
        result.message = QStringLiteral("curl_easy_init failed");
        return result;
    }

    void* headerList = nullptr;
    for (const QByteArray& line : transfer.headers) {
        void* next = api.slistAppend(headerList, line.constData());
        if (!next) break;
        headerList = next;
    }

    char errorBuffer[kErrorSize] = {};
    Context ctx;
    ctx.callbacks = &callbacks;
    const WriteFn writeFn = &onWrite;
    const WriteFn headerFn = &onHeader;
    const XferInfoFn progressFn = &onProgress;

    api.easySetopt(easy, kOptUrl, transfer.url.constData());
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
    if (headerList) api.easySetopt(easy, kOptHttpHeader, headerList);
    api.easySetopt(easy, kOptErrorBuffer, errorBuffer);
    api.easySetopt(easy, kOptWriteFunction, writeFn);
    api.easySetopt(easy, kOptWriteData, &ctx);
    api.easySetopt(easy, kOptHeaderFunction, headerFn);
    api.easySetopt(easy, kOptHeaderData, &ctx);
    api.easySetopt(easy, kOptNoProgress, 0L);
    api.easySetopt(easy, kOptXferInfoFunction, progressFn);
    api.easySetopt(easy, kOptXferInfoData, &ctx);

    result.code = api.easyPerform(easy);
    long status = 0;
    api.easyGetinfo(easy, kInfoResponseCode, &status);
    result.httpStatus = int(status);
    if (ctx.cancelled && result.code != Ok) result.code = AbortedByCallback;
    if (result.code != Ok) {
        result.message = errorBuffer[0] ? QString::fromUtf8(errorBuffer) : QString::fromUtf8(api.easyStrerror(result.code));
    }

    api.easyCleanup(easy);
    if (headerList) api.slistFreeAll(headerList);
    return result;
}

}
