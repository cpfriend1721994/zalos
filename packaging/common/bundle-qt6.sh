#!/usr/bin/env bash
set -eo pipefail

QT_ROOT="${1:?set qt_root}"
DEST_QT="${2:?set dest_qt_dir}"
BIN_DIR="${3:?set bin_dir}"
LIBEXEC_DIR="${4:?set libexec_dir}"
BUILD_ICU_SHIM="0"
if [ "${5:-}" = "--build-icu-shim" ]; then
    BUILD_ICU_SHIM="1"
fi

CROSS_PREFIX="${CROSS_PREFIX:-}"
CC_BIN="${CC:-${CROSS_PREFIX}gcc}"
READELF_BIN="${READELF:-${CROSS_PREFIX}readelf}"
OBJDUMP_BIN="${OBJDUMP:-${CROSS_PREFIX}objdump}"
NM_BIN="${NM:-${CROSS_PREFIX}nm}"
STRIP_BIN="${STRIP:-${CROSS_PREFIX}strip}"
if [ -z "${TARGET_MULTIARCH:-}" ] && readelf -h "${QT_ROOT}/lib/libQt6Core.so.6" 2>/dev/null | grep -q "AArch64"; then
    TARGET_MULTIARCH="aarch64-linux-gnu"
fi
TARGET_MULTIARCH="${TARGET_MULTIARCH:-$(dpkg-architecture -qDEB_HOST_MULTIARCH 2>/dev/null || echo "$(uname -m)-linux-gnu")}"

QT_PLUG_SRC="${QT_ROOT}/plugins"
QT_QML_SRC="${QT_ROOT}/qml"
QT_LIB_SRC="${QT_ROOT}/lib"

rm -rf "${DEST_QT}"
mkdir -p "${DEST_QT}/lib" "${DEST_QT}/plugins" "${DEST_QT}/qml"

copy_plugin() {
    local sub="$1" file="$2"
    if [ -f "${QT_PLUG_SRC}/${sub}/${file}" ]; then
        mkdir -p "${DEST_QT}/plugins/${sub}"
        cp -L "${QT_PLUG_SRC}/${sub}/${file}" "${DEST_QT}/plugins/${sub}/"
    fi
}

for p in libqxcb.so libqoffscreen.so libqwayland-generic.so libqwayland-egl.so libqwayland.so; do
    copy_plugin platforms "$p"
done
for d in xcbglintegrations wayland-decoration-client platforminputcontexts; do
    if [ -d "${QT_PLUG_SRC}/${d}" ]; then
        mkdir -p "${DEST_QT}/plugins/${d}"
        find "${QT_PLUG_SRC}/${d}" -maxdepth 1 -name '*.so' -exec cp -L {} "${DEST_QT}/plugins/${d}/" \;
    fi
done
copy_plugin wayland-shell-integration libxdg-shell.so
copy_plugin wayland-graphics-integration-client libqt-plugin-wayland-egl.so
copy_plugin sqldrivers libqsqlite.so
copy_plugin tls libqopensslbackend.so
for p in libqjpeg.so libqgif.so libqwebp.so libqsvg.so libqico.so kimg_jxl.so; do
    copy_plugin imageformats "$p"
done
if [ -f "${QT_PLUG_SRC}/imageformats/kimg_avif.so" ]; then
    copy_plugin imageformats kimg_avif.so
fi
copy_plugin iconengines libqsvgicon.so
if [ -f "${QT_PLUG_SRC}/multimedia/libffmpegmediaplugin.so" ]; then
    copy_plugin multimedia libffmpegmediaplugin.so
elif [ -f "${QT_PLUG_SRC}/multimedia/libgstreamermediaplugin.so" ]; then
    copy_plugin multimedia libgstreamermediaplugin.so
fi

for mod in QtQml QtMultimedia; do
    [ -d "${QT_QML_SRC}/${mod}" ] && cp -a "${QT_QML_SRC}/${mod}" "${DEST_QT}/qml/"
done
rm -rf "${DEST_QT}/qml/QtQml/XmlListModel" "${DEST_QT}/qml/QtQml/DesignSupport"
mkdir -p "${DEST_QT}/qml/QtQuick"
for f in qmldir libqtquick2plugin.so; do
    [ -f "${QT_QML_SRC}/QtQuick/${f}" ] && cp -L "${QT_QML_SRC}/QtQuick/${f}" "${DEST_QT}/qml/QtQuick/"
done
for sub in Layouts Window Templates; do
    [ -d "${QT_QML_SRC}/QtQuick/${sub}" ] && cp -a "${QT_QML_SRC}/QtQuick/${sub}" "${DEST_QT}/qml/QtQuick/"
done
find "${DEST_QT}/qml" -type d -name designer -prune -exec rm -rf {} +
find "${DEST_QT}/qml" -type f \( -name '*.qmltypes' -o -name '*.a' -o -name '*.prl' \) -delete

EXCLUDED_PATTERNS='linux-vdso.so*|ld-linux-*.so*|libc.so*|libm.so*|libdl.so*|libpthread.so*|librt.so*|libresolv.so*|libutil.so*|libnsl.so*|libanl.so*|libcrypt.so*|libstdc++.so*|libgcc_s.so*|libGL.so*|libGLX.so*|libGLdispatch.so*|libOpenGL.so*|libEGL.so*|libvulkan.so*|libdrm*.so*|libgbm.so*|libwayland-*.so*|libX11.so*|libX11-xcb.so*|libXau.so*|libXdmcp.so*|libXfixes.so*|libXrender.so*|libXrandr.so*|libXi.so*|libXcursor.so*|libXinerama.so*|libICE.so*|libSM.so*|libxcb.so*|libxcb-dri*.so*|libxcb-present.so*|libxcb-glx.so*|libxcb-xkb.so*|libglib-2.0.so*|libgobject-2.0.so*|libgio-2.0.so*|libgmodule-2.0.so*|libgthread-2.0.so*|libdbus-1.so*|libsystemd.so*|libudev.so*|libcap.so*|libuuid.so*|libselinux.so*|libmount.so*|libblkid.so*|libapparmor.so*|libffi.so*|libpcre2-8.so*|libfontconfig.so*|libfreetype.so*|libexpat.so*|libfribidi.so*|libz.so*|libzstd.so*|liblzma.so*|liblz4.so*|libbz2.so*|libbrotli*.so*|libpng16.so*|libxkbcommon.so*|libxkbcommon-x11.so*|libgssapi_krb5.so*|libkrb5*.so*|libk5crypto.so*|libcom_err.so*|libkeyutils.so*|libssl.so*|libcrypto.so*|libpulse*.so*|libasound.so*|libsndfile.so*|libFLAC.so*|libvorbis*.so*|libogg.so*|libopus.so*|libmp3lame.so*|libmpg123.so*|libasyncns.so*|libpipewire-*.so*|libjack*.so*|libgst*.so*|liborc-*.so*|libproxy.so*|libpxbackend-*.so*|libcurl*.so*|libduktape.so*|libunistring.so*|libidn2.so*|libpsl.so*|libssh.so*|librtmp.so*|libnghttp2.so*|libldap*.so*|liblber*.so*|libsasl2.so*|libgnutls.so*|libnettle.so*|libhogweed.so*|libtasn1.so*|libp11-kit.so*|libgcrypt.so*|libgpg-error.so*|libgmp.so*|libbsd.so*|libmd.so*|libzalos-glibc-compat.so'

python3 - "${BIN_DIR}" "${LIBEXEC_DIR}" "${DEST_QT}" "${QT_LIB_SRC}" "${TARGET_MULTIARCH}" "${READELF_BIN}" "${BUILD_ICU_SHIM}" "${EXCLUDED_PATTERNS}" <<'PY'
import collections, fnmatch, os, re, shutil, subprocess, sys

bin_dir, libexec_dir, dest_qt, qt_lib_src, multiarch, readelf_bin, build_icu_shim, excl_raw = sys.argv[1:9]
excl_pats = excl_raw.split("|")
if build_icu_shim == "1":
    excl_pats.append("libicu*.so*")

def is_excluded(name):
    return any(fnmatch.fnmatchcase(name, p) for p in excl_pats)

search_dirs = [
    qt_lib_src,
    f"/usr/lib/{multiarch}",
    f"/lib/{multiarch}",
    "/usr/lib64",
    "/lib64",
    "/usr/lib",
    "/lib",
]

def resolve_lib(name):
    for d in search_dirs:
        p = os.path.join(d, name)
        if os.path.isfile(p):
            return p
    return None

needed_re = re.compile(r"\(NEEDED\)\s+Shared library:\s+\[([^\]]+)\]")
def get_needed(path):
    out = subprocess.check_output([readelf_bin, "-d", path], text=True, stderr=subprocess.DEVNULL)
    return needed_re.findall(out)

queue = collections.deque()
seen_files = set()

for cand in [os.path.join(bin_dir, "zalos")]:
    if os.path.isfile(cand):
        queue.append(cand)
if os.path.isdir(libexec_dir):
    for fn in sorted(os.listdir(libexec_dir)):
        p = os.path.join(libexec_dir, fn)
        if os.path.isfile(p):
            queue.append(p)
for sub in ("plugins", "qml", "lib"):
    sub_dir = os.path.join(dest_qt, sub)
    if os.path.isdir(sub_dir):
        for r, _, files in os.walk(sub_dir):
            for fn in sorted(files):
                if ".so" in fn:
                    queue.append(os.path.join(r, fn))

dest_lib = os.path.join(dest_qt, "lib")
while queue:
    p = queue.popleft()
    if p in seen_files:
        continue
    seen_files.add(p)
    try:
        deps = get_needed(p)
    except subprocess.CalledProcessError:
        continue
    for name in deps:
        if is_excluded(name):
            continue
        dst = os.path.join(dest_lib, name)
        if os.path.exists(dst):
            continue
        src = resolve_lib(name)
        if src:
            shutil.copy2(os.path.realpath(src), dst)
            queue.append(dst)
PY

SHIM_TMP="$(mktemp -d)"
trap 'rm -rf "${SHIM_TMP}"' EXIT

if [ "${BUILD_ICU_SHIM}" = "1" ]; then
    QT_CORE_BUNDLED="${DEST_QT}/lib/libQt6Core.so.6"
    ICU_SONAMES="$("${READELF_BIN}" -d "${QT_CORE_BUNDLED}" | awk -F'[][]' '/NEEDED.*libicu/ {print $2}')"
    ICU_VER="$(echo "${ICU_SONAMES}" | grep -oE '\.so\.[0-9]+' | grep -oE '[0-9]+' | head -n1)"
    rm -f "${DEST_QT}/lib/libicu"*.so*
    if [ -n "${ICU_VER}" ]; then
        echo "==> Building dynamic host-ICU forwarding shims for ICU ABI .${ICU_VER}..."
        python3 - "${QT_CORE_BUNDLED}" "${QT_LIB_SRC}" "${ICU_VER}" "${SHIM_TMP}" "${OBJDUMP_BIN}" "${NM_BIN}" "${TARGET_MULTIARCH}" <<'PY'
import os, re, subprocess, sys

qt_core, qt_lib, ver, out_dir, objdump_bin, nm_bin, multiarch = sys.argv[1:8]
und_out = subprocess.check_output([objdump_bin, "-T", qt_core], text=True)
syms = sorted({
    m.group(1)
    for line in und_out.splitlines()
    if "*UND*" in line
    for m in [re.search(rf"\b([A-Za-z0-9_]+_{re.escape(ver)})$", line)]
    if m
})

def exported(so_name):
    cands = [
        os.path.join(qt_lib, so_name),
        f"/usr/lib/{multiarch}/{so_name}",
        f"/lib/{multiarch}/{so_name}",
        f"/usr/lib64/{so_name}",
        f"/lib64/{so_name}",
        f"/usr/lib/{so_name}",
        f"/lib/{so_name}",
    ]
    for p in cands:
        if os.path.exists(p):
            out = subprocess.check_output([nm_bin, "-D", "--defined-only", p], text=True)
            return {l.split()[-1] for l in out.splitlines() if l.strip()}
    return set()

uc_exports = exported(f"libicuuc.so.{ver}")
i18n_exports = exported(f"libicui18n.so.{ver}")
uc_syms = [s for s in syms if s in uc_exports]
i18n_syms = [s for s in syms if s in i18n_exports and s not in uc_exports]

header = r"""#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static pthread_once_t g_once = PTHREAD_ONCE_INIT;
static void *g_uc = NULL;
static void *g_i18n = NULL;
static int g_host_ver = 0;

static const char *const kHostDirs[] = {
#if defined(__aarch64__)
    "/lib/aarch64-linux-gnu", "/usr/lib/aarch64-linux-gnu",
#elif defined(__x86_64__)
    "/lib/x86_64-linux-gnu", "/usr/lib/x86_64-linux-gnu",
#endif
    "/usr/lib64", "/lib64", "/usr/lib", "/lib"
};

static void icu_init(void) {
    char p0[256], p1[256], p2[256];
    for (int v = 90; v >= 58; --v) {
        for (size_t i = 0; i < sizeof(kHostDirs) / sizeof(kHostDirs[0]); ++i) {
            snprintf(p0, sizeof(p0), "%s/libicudata.so.%d", kHostDirs[i], v);
            void *data = dlopen(p0, RTLD_NOW | RTLD_GLOBAL);
            snprintf(p1, sizeof(p1), "%s/libicuuc.so.%d", kHostDirs[i], v);
            void *uc = dlopen(p1, RTLD_NOW | RTLD_GLOBAL);
            if (!uc) {
                if (data) dlclose(data);
                continue;
            }
            snprintf(p2, sizeof(p2), "%s/libicui18n.so.%d", kHostDirs[i], v);
            void *i18n = dlopen(p2, RTLD_NOW | RTLD_GLOBAL);
            if (i18n) {
                g_uc = uc;
                g_i18n = i18n;
                g_host_ver = v;
                return;
            }
            dlclose(uc);
            if (data) dlclose(data);
        }
    }
    for (int v = 90; v >= 58; --v) {
        if (v == ICU_SHIM_VER) continue;
        snprintf(p0, sizeof(p0), "libicudata.so.%d", v);
        void *data = dlopen(p0, RTLD_NOW | RTLD_GLOBAL);
        snprintf(p1, sizeof(p1), "libicuuc.so.%d", v);
        void *uc = dlopen(p1, RTLD_NOW | RTLD_GLOBAL);
        if (!uc) {
            if (data) dlclose(data);
            continue;
        }
        snprintf(p2, sizeof(p2), "libicui18n.so.%d", v);
        void *i18n = dlopen(p2, RTLD_NOW | RTLD_GLOBAL);
        if (i18n) {
            g_uc = uc;
            g_i18n = i18n;
            g_host_ver = v;
            return;
        }
        dlclose(uc);
        if (data) dlclose(data);
    }
}

static void *resolve_sym(void **handle, const char *base) {
    pthread_once(&g_once, icu_init);
    if (!*handle || g_host_ver <= 0) return NULL;
    char name[256];
    snprintf(name, sizeof(name), "%s_%d", base, g_host_ver);
    return dlsym(*handle, name);
}
""".replace("ICU_SHIM_VER", ver)

def emit_c(path, sym_list, handle_expr):
    lines = [header]
    suffix = f"_{ver}"
    for s in sym_list:
        base = s[:-len(suffix)]
        if base == "ucal_setMillis":
            lines.append(f"""void {s}(void *cal, double dt, int32_t *st) {{
    typedef void (*fn_t)(void *, double, int32_t *);
    fn_t fn = (fn_t)resolve_sym(&{handle_expr}, "{base}");
    if (fn) {{ fn(cal, dt, st); return; }}
    if (st && *st <= 0) *st = 16;
}}""")
        else:
            lines.append(f"""uintptr_t {s}(uintptr_t a0, uintptr_t a1, uintptr_t a2, uintptr_t a3,
                         uintptr_t a4, uintptr_t a5, uintptr_t a6, uintptr_t a7,
                         uintptr_t a8, uintptr_t a9) {{
    typedef uintptr_t (*fn_t)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t,
                              uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
    fn_t fn = (fn_t)resolve_sym(&{handle_expr}, "{base}");
    if (fn) return fn(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9);
    return 0;
}}""")
    with open(path, "w") as fp:
        fp.write("\n".join(lines) + "\n")

emit_c(os.path.join(out_dir, "icuuc_shim.c"), uc_syms, "g_uc")
emit_c(os.path.join(out_dir, "icui18n_shim.c"), i18n_syms, "g_i18n")
print(f"Generated {len(uc_syms)} libicuuc + {len(i18n_syms)} libicui18n shims")
PY

        if [ -s "${SHIM_TMP}/icuuc_shim.c" ] && grep -qE '_[0-9]+\(' "${SHIM_TMP}/icuuc_shim.c"; then
            "${CC_BIN}" -O2 -shared -fPIC "${SHIM_TMP}/icuuc_shim.c" \
                -Wl,-soname,"libicuuc.so.${ICU_VER}" -ldl -lpthread -o "${DEST_QT}/lib/libicuuc.so.${ICU_VER}"
            "${CC_BIN}" -O2 -shared -fPIC "${SHIM_TMP}/icui18n_shim.c" \
                -Wl,-soname,"libicui18n.so.${ICU_VER}" -ldl -lpthread -o "${DEST_QT}/lib/libicui18n.so.${ICU_VER}"
            "${CC_BIN}" -O2 -shared -fPIC -x c /dev/null \
                -Wl,-soname,"libicudata.so.${ICU_VER}" -o "${DEST_QT}/lib/libicudata.so.${ICU_VER}"
        else
            echo "⚠️ No ICU symbols matched for shim generation; copying Qt ICU libs directly."
            cp -L "${QT_LIB_SRC}/libicu"*.so* "${DEST_QT}/lib/" 2>/dev/null || true
        fi
    fi
fi

if "${READELF_BIN}" -d "${DEST_QT}/lib/libQt6Network.so.6" 2>/dev/null | grep -q "NEEDED.*libproxy\.so\.1"; then
    cat > "${SHIM_TMP}/proxy_shim.c" <<'EOF'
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
EOF
    cat > "${SHIM_TMP}/proxy.map" <<'EOF'
LIBPROXY_0.4.16 {
    global: *;
};
EOF
    "${CC_BIN}" -O2 -shared -fPIC "${SHIM_TMP}/proxy_shim.c" \
        -Wl,-soname,libproxy.so.1 -Wl,--version-script,"${SHIM_TMP}/proxy.map" \
        -ldl -lpthread -o "${DEST_QT}/lib/libproxy.so.1"
fi

python3 - "${DEST_QT}" "${BIN_DIR}" "${LIBEXEC_DIR}" "${STRIP_BIN}" <<'PY'
import concurrent.futures, os, subprocess, sys

dest_qt, bin_dir, libexec_dir, strip_bin = [os.path.abspath(p) if i < 3 else p for i, p in enumerate(sys.argv[1:5])]
qt_lib = os.path.join(dest_qt, "lib")

def is_elf(path):
    if os.path.islink(path) or not os.path.isfile(path):
        return False
    try:
        with open(path, "rb") as fp:
            return fp.read(4) == b"\x7fELF"
    except OSError:
        return False

targets = []
for root_dir in [bin_dir, libexec_dir, dest_qt]:
    if not os.path.isdir(root_dir):
        continue
    for d, _, files in os.walk(root_dir):
        for fn in sorted(files):
            p = os.path.join(d, fn)
            if is_elf(p):
                targets.append(p)

def patch_one(p):
    bn = os.path.basename(p)
    if bn == "libproxy.so.1" or bn.startswith("libicu"):
        return
    d = os.path.dirname(p)
    rel_qt = os.path.relpath(qt_lib, d)
    rpath_qt = "$ORIGIN" if rel_qt == "." else "$ORIGIN/" + rel_qt
    subprocess.check_call(["patchelf", "--set-rpath", rpath_qt, p])
    if ".so" in bn:
        subprocess.run([strip_bin, "--strip-unneeded", "--remove-section=.comment", p], check=False)

with concurrent.futures.ThreadPoolExecutor(max_workers=min(8, os.cpu_count() or 4)) as ex:
    list(ex.map(patch_one, targets))
PY

cp -L "$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)/licenses/LGPL-3.0-only.txt" "${DEST_QT}/LICENSE.Qt-LGPLv3"

echo "==> Bundled Qt 6 into ${DEST_QT} ($(du -sh "${DEST_QT}" | cut -f1))"
