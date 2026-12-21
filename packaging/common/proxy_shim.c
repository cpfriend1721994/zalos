#define _GNU_SOURCE
#include <ctype.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static pthread_once_t g_once = PTHREAD_ONCE_INIT;
static void *g_lib = NULL;
static void *(*real_new)(void) = NULL;
static char **(*real_get)(void *, const char *) = NULL;
static void (*real_free)(void *) = NULL;
static void (*real_free_proxies)(char **) = NULL;

static void proxy_init(void) {
    static const char *const paths[] = {
#if defined(__aarch64__)
        "/usr/lib/aarch64-linux-gnu/libproxy.so.1", "/lib/aarch64-linux-gnu/libproxy.so.1",
#elif defined(__x86_64__)
        "/usr/lib/x86_64-linux-gnu/libproxy.so.1", "/lib/x86_64-linux-gnu/libproxy.so.1",
#endif
        "/usr/lib64/libproxy.so.1", "/lib64/libproxy.so.1", "/usr/lib/libproxy.so.1"
    };
    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i) {
        g_lib = dlopen(paths[i], RTLD_LAZY | RTLD_LOCAL);
        if (g_lib) {
            real_new = dlsym(g_lib, "px_proxy_factory_new");
            real_get = dlsym(g_lib, "px_proxy_factory_get_proxies");
            real_free = dlsym(g_lib, "px_proxy_factory_free");
            real_free_proxies = dlsym(g_lib, "px_proxy_factory_free_proxies");
            if (real_new && real_get && real_free) return;
            dlclose(g_lib);
            g_lib = NULL;
        }
    }
}

void *px_proxy_factory_new(void) {
    pthread_once(&g_once, proxy_init);
    if (real_new) return real_new();
    return malloc(1);
}

static int scheme_is(const char *url, const char *scheme) {
    size_t i = 0;
    for (; scheme[i]; ++i)
        if (!url[i] || tolower((unsigned char)url[i]) != scheme[i]) return 0;
    return strncmp(url + i, "://", 3) == 0;
}

static int ieq(const char *a, size_t na, const char *b, size_t nb) {
    if (na != nb) return 0;
    for (size_t i = 0; i < na; ++i)
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return 0;
    return 1;
}

static void url_host(const char *url, const char **host, size_t *len) {
    const char *p = strstr(url, "://");
    p = p ? p + 3 : url;
    const char *end = p;
    while (*end && *end != '/' && *end != '?' && *end != '#') ++end;
    for (const char *q = p; q < end; ++q)
        if (*q == '@') p = q + 1;
    const char *colon = p;
    while (colon < end && *colon != ':') ++colon;
    *host = p;
    *len = (size_t)(colon - p);
}

static int host_bypassed(const char *host, size_t host_len) {
    const char *list = getenv("no_proxy");
    if (!list || !*list) list = getenv("NO_PROXY");
    if (!list) return 0;
    const char *p = list;
    while (*p) {
        while (*p == ',' || *p == ' ' || *p == '\t') ++p;
        const char *start = p;
        while (*p && *p != ',' && *p != ' ' && *p != '\t') ++p;
        size_t len = (size_t)(p - start);
        if (len == 0) continue;
        if (len == 1 && start[0] == '*') return 1;
        if (len >= 2 && start[0] == '*' && start[1] == '.') { start += 1; len -= 1; }
        if (len > 0 && start[0] == '.') { start += 1; len -= 1; }
        if (len == 0) continue;
        if (ieq(host, host_len, start, len)) return 1;
        if (host_len > len && host[host_len - len - 1] == '.' && ieq(host + host_len - len, len, start, len)) return 1;
    }
    return 0;
}

static const char *first_env(const char *const *names, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        const char *v = getenv(names[i]);
        if (v && *v) return v;
    }
    return NULL;
}

static char **proxy_list(const char *value) {
    char **res = (char **)calloc(2, sizeof(char *));
    if (!res) return NULL;
    if (!value) {
        res[0] = strdup("direct://");
    } else if (strstr(value, "://")) {
        res[0] = strdup(value);
    } else {
        res[0] = NULL;
        if (asprintf(&res[0], "http://%s", value) < 0) res[0] = NULL;
    }
    res[1] = NULL;
    return res;
}

char **px_proxy_factory_get_proxies(void *pf, const char *url) {
    pthread_once(&g_once, proxy_init);
    if (real_get) return real_get(pf, url);
    if (!url) return proxy_list(NULL);
    const char *host = NULL;
    size_t host_len = 0;
    url_host(url, &host, &host_len);
    if (host_bypassed(host, host_len)) return proxy_list(NULL);
    static const char *const https_names[] = {"https_proxy", "HTTPS_PROXY", "all_proxy", "ALL_PROXY"};
    static const char *const http_names[] = {"http_proxy", "HTTP_PROXY", "all_proxy", "ALL_PROXY"};
    static const char *const generic_names[] = {"all_proxy", "ALL_PROXY", "https_proxy", "HTTPS_PROXY", "http_proxy", "HTTP_PROXY"};
    const char *const *names = generic_names;
    size_t count = sizeof(generic_names) / sizeof(generic_names[0]);
    if (scheme_is(url, "https") || scheme_is(url, "wss")) {
        names = https_names;
        count = sizeof(https_names) / sizeof(https_names[0]);
    } else if (scheme_is(url, "http") || scheme_is(url, "ws")) {
        names = http_names;
        count = sizeof(http_names) / sizeof(http_names[0]);
    }
    return proxy_list(first_env(names, count));
}

void px_proxy_factory_free_proxies(char **proxies) {
    if (real_free_proxies) { real_free_proxies(proxies); return; }
    if (!proxies) return;
    for (size_t i = 0; proxies[i]; ++i) free(proxies[i]);
    free(proxies);
}

void px_proxy_factory_free(void *pf) {
    if (real_free) { real_free(pf); return; }
    free(pf);
}
