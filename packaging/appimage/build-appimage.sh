#!/usr/bin/env bash
set -eo pipefail

WORKSPACE_DIR="${WORKSPACE_DIR:-/workspace}"
. "${WORKSPACE_DIR}/packaging/common/shell-lib.sh"

zalos_banner
echo "📦 Building Zalos AppImage"
zalos_banner

HOST_ARCH="$(uname -m)"
case "${ZALOS_TARGET_ARCH:-${HOST_ARCH}}" in
    aarch64|arm64) ARCH="aarch64"; MULTIARCH="aarch64-linux-gnu" ;;
    x86_64|amd64) ARCH="x86_64"; MULTIARCH="x86_64-linux-gnu" ;;
    *) ARCH="${HOST_ARCH}"; MULTIARCH="$(dpkg-architecture -qDEB_HOST_MULTIARCH 2>/dev/null || echo "${ARCH}-linux-gnu")" ;;
esac
CROSS_PREFIX="${CROSS_PREFIX:-}"
CC_BIN="${CC:-${CROSS_PREFIX}gcc}"
HOST_CC_BIN="${HOST_CC:-gcc}"
OBJDUMP_BIN="${OBJDUMP:-${CROSS_PREFIX}objdump}"
STRIP_BIN="${STRIP:-${CROSS_PREFIX}strip}"
MULTIARCH="${TARGET_MULTIARCH:-${MULTIARCH}}"
BUILD_DIR="${WORKSPACE_DIR}/build-appimage"
APP_DIR="${BUILD_DIR}/AppDir"
OUTPUT_DIR="${WORKSPACE_DIR}/dist"
VERSION=$(zalos_version)

mkdir -p "${BUILD_DIR}" "${APP_DIR}" "${OUTPUT_DIR}"

DISTRO_STAMP="$(. /etc/os-release && echo "${ID}-${VERSION_ID}-${ARCH}")"
zalos_build_jobs
zalos_unity_batch_size
zalos_pack_threads
CMAKE_BUILD_DIR="${BUILD_DIR}"
if [ -x "${WORKSPACE_DIR}/build-deb/zalos" ] && [ -f "${WORKSPACE_DIR}/build-deb/CMakeCache.txt" ] \
   && [ ! "${WORKSPACE_DIR}/CMakeLists.txt" -nt "${WORKSPACE_DIR}/build-deb/CMakeCache.txt" ]; then
    echo "==> Reusing Release build from build-deb..."
    CMAKE_BUILD_DIR="${WORKSPACE_DIR}/build-deb"
    cmake --build "${CMAKE_BUILD_DIR}" --config Release -j"${BUILD_JOBS}"
else
    echo "==> Configuring and compiling Zalos..."
    if [ -f "${CMAKE_BUILD_DIR}/CMakeCache.txt" ] && [ "$(cat "${CMAKE_BUILD_DIR}/.distro" 2>/dev/null)" != "${DISTRO_STAMP}" ]; then
        echo "==> Build tree from another distro: reconfiguring from scratch"
        rm -rf "${CMAKE_BUILD_DIR:?}"
    fi
    mkdir -p "${CMAKE_BUILD_DIR}"
    echo "${DISTRO_STAMP}" > "${CMAKE_BUILD_DIR}/.distro"
    CMAKE_ARGS=(
        -B "${CMAKE_BUILD_DIR}" -S "${WORKSPACE_DIR}" -G Ninja
        -DCMAKE_BUILD_TYPE=Release
        -DCMAKE_INSTALL_PREFIX=/usr
        -DBUILD_TESTING=OFF
        -DZALOS_QML_AOT=ON
        -DZALOS_UNITY_BATCH_SIZE="${UNITY_BATCH_SIZE}"
    )
    AOT_VALIDATION=ON
    if [ "${ZALOS_CLEAN_BUILD:-0}" = "1" ]; then
        AOT_VALIDATION=OFF
    fi
    CMAKE_ARGS+=(-DZALOS_AOT_VALIDATION="${AOT_VALIDATION}")
    if [ -n "${CMAKE_TOOLCHAIN_FILE:-}" ]; then
        CMAKE_ARGS+=(-DCMAKE_TOOLCHAIN_FILE="${CMAKE_TOOLCHAIN_FILE}")
    fi
    if [ -n "${ZALOS_OPUS_PREBUILT_LIB:-}" ] && [ -f "${ZALOS_OPUS_PREBUILT_LIB}" ]; then
        CMAKE_ARGS+=(-DZALOS_OPUS_PREBUILT_LIB="${ZALOS_OPUS_PREBUILT_LIB}")
    fi
    if [ "${ZALOS_ENABLE_PGO:-0}" = "1" ]; then
        PGO_DIR="${CMAKE_BUILD_DIR}/pgo-data"
        rm -rf "${PGO_DIR}"
        mkdir -p "${PGO_DIR}"
        cmake "${CMAKE_ARGS[@]}" -DZALOS_PGO_MODE=GENERATE -DZALOS_PGO_DIR="${PGO_DIR}"
        cmake --build "${CMAKE_BUILD_DIR}" --config Release -j"${BUILD_JOBS}"
        QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}" "${CMAKE_BUILD_DIR}/zalos" --test-gui >/dev/null 2>&1 || true
        if ! find "${PGO_DIR}" -name '*.gcda' -print -quit | grep -q .; then
            echo "❌ PGO profile generation produced no .gcda files in ${PGO_DIR}" >&2
            exit 1
        fi
        cmake "${CMAKE_ARGS[@]}" -DZALOS_PGO_MODE=USE -DZALOS_PGO_DIR="${PGO_DIR}"
        cmake --build "${CMAKE_BUILD_DIR}" --config Release -j"${BUILD_JOBS}"
    else
        CMAKE_ARGS_STAMP="$(printf '%s\n' "${CMAKE_ARGS[@]}" | sha256sum | awk '{print $1}')"
        if [ ! -f "${CMAKE_BUILD_DIR}/CMakeCache.txt" ] || [ ! -f "${CMAKE_BUILD_DIR}/build.ninja" ] \
           || [ "$(cat "${CMAKE_BUILD_DIR}/.cmake-args" 2>/dev/null)" != "${CMAKE_ARGS_STAMP}" ]; then
            cmake "${CMAKE_ARGS[@]}"
            echo "${CMAKE_ARGS_STAMP}" > "${CMAKE_BUILD_DIR}/.cmake-args"
        fi
        cmake --build "${CMAKE_BUILD_DIR}" --config Release -j"${BUILD_JOBS}"
    fi
fi
rm -rf "${APP_DIR}"
DESTDIR="${APP_DIR}" cmake --install "${CMAKE_BUILD_DIR}" --strip

bundle_matched_libs() {
    local dest="$1"
    shift
    local lib src cand
    mkdir -p "${dest}"
    for lib in "$@"; do
        src=""
        for cand in "/usr/lib/${MULTIARCH}/${lib}" "/lib/${MULTIARCH}/${lib}" "/usr/lib64/${lib}" "/usr/lib/${lib}"; do
            if [ -e "${cand}" ]; then
                src="${cand}"
                break
            fi
        done
        if [ -z "${src}" ]; then
            echo "❌ ${lib} not found in the build image" >&2
            exit 1
        fi
        cp -L "${src}" "${dest}/${lib}"
    done
}

echo "==> Bundling matched libxkbcommon + libxkbcommon-x11 + libxcb-xkb (only used when the host lacks libxkbcommon-x11)..."
bundle_matched_libs "${APP_DIR}/usr/lib/xkb-fallback" libxkbcommon.so.0 libxkbcommon-x11.so.0 libxcb-xkb.so.1

echo "==> Bundling OpenSSL 3 libcrypto + libssl (only used when the host lacks them; zalos links libcrypto.so.3 and Qt loads libssl.so.3 at runtime)..."
bundle_matched_libs "${APP_DIR}/usr/lib/openssl3-fallback" libcrypto.so.3 libssl.so.3

echo "==> Bundling Qt 6.12.1 runtime..."
QT_FALLBACK="${APP_DIR}/usr/lib/qt6-fallback"
QT_ROOT_DIR="${QT_ROOT:-/opt/qt6}"
QT_CACHE_DIR="${BUILD_DIR}/qt6-patched-cache"
QT_CACHE_KEY="$(
    {
        echo "${DISTRO_STAMP}"
        echo "${QT_ROOT_DIR}"
        sha256sum "${WORKSPACE_DIR}/packaging/common/bundle-qt6.sh" "${WORKSPACE_DIR}/packaging/appimage/build-appimage.sh" "${QT_ROOT_DIR}/lib/libQt6Core.so.6" 2>/dev/null || true
        "${OBJDUMP_BIN}" -p "${APP_DIR}/usr/bin/zalos" "${APP_DIR}/usr/libexec/zalos/"* 2>/dev/null | grep 'NEEDED' || true
    } | sha256sum | awk '{print $1}'
)"
QT_CACHE_HIT=0
if [ -d "${QT_CACHE_DIR}" ] && [ -f "${QT_CACHE_DIR}/lib/libQt6Core.so.6" ] \
   && [ "$(cat "${QT_CACHE_DIR}.key" 2>/dev/null)" = "${QT_CACHE_KEY}" ]; then
    echo "==> Reusing cached patched Qt 6.12.1 runtime..."
    mkdir -p "$(dirname "${QT_FALLBACK}")"
    cp -a "${QT_CACHE_DIR}" "${QT_FALLBACK}"
    QT_CACHE_HIT=1
else
    DEB_QT_STAGE="${WORKSPACE_DIR}/build-deb/pkg/usr/lib/zalos/qt6"
    if [ -d "${DEB_QT_STAGE}" ] && [ -f "${DEB_QT_STAGE}/lib/libQt6Core.so.6" ] \
       && [ ! "${CMAKE_BUILD_DIR}/zalos" -nt "${DEB_QT_STAGE}/lib/libQt6Core.so.6" ]; then
        echo "==> Reusing staged Qt 6.12.1 tree from build-deb..."
        mkdir -p "$(dirname "${QT_FALLBACK}")"
        cp -a "${DEB_QT_STAGE}" "${QT_FALLBACK}"
    else
        bash "${WORKSPACE_DIR}/packaging/common/bundle-qt6.sh" \
            "${QT_ROOT_DIR}" "${QT_FALLBACK}" "${APP_DIR}/usr/bin" "${APP_DIR}/usr/libexec/zalos" --build-icu-shim
    fi
fi

SHIM_TMP="$(mktemp -d)"
trap 'rm -rf "${SHIM_TMP}"' EXIT

mkdir -p "${APP_DIR}/usr/lib"
cp "${WORKSPACE_DIR}/packaging/appimage/glibc_compat.c" "${SHIM_TMP}/glibc_compat.c"
"${CC_BIN}" -O2 -shared -fPIC -Wall -Wextra "${SHIM_TMP}/glibc_compat.c" \
    -Wl,-soname,libzalos-glibc-compat.so -ldl -o "${APP_DIR}/usr/lib/libzalos-glibc-compat.so"

cp "${WORKSPACE_DIR}/packaging/appimage/elf_compat_patch.c" "${SHIM_TMP}/elf_compat_patch.c"
"${HOST_CC_BIN}" -O2 -Wall -Wextra "${SHIM_TMP}/elf_compat_patch.c" -o "${SHIM_TMP}/elf-compat-patch"

echo "==> Patching RPATHs & scrubbing glibc > 2.35 / GLIBCXX > 3.4.30 references..."
python3 - "${APP_DIR}" "${QT_FALLBACK}" "${SHIM_TMP}/elf-compat-patch" "${OBJDUMP_BIN}" "${STRIP_BIN}" "${QT_CACHE_HIT}" <<'PY'
import concurrent.futures, os, re, subprocess, sys

app_dir, qt_fallback, patcher, objdump_bin, strip_bin, qt_cache_hit = sys.argv[1:7]
qt_lib = os.path.join(qt_fallback, "lib")
usr_lib = os.path.join(app_dir, "usr", "lib")

compat_sym_re = re.compile(r"\*UND\*.*\b(__isoc23_[A-Za-z0-9_]+|arc4random[A-Za-z0-9_]*|_ZSt21ios_base_library_initv)\b")
bad_sym_re = re.compile(r"\*UND\*.*(GLIBC_2\.(3[6-9]|[4-9][0-9])|GLIBCXX_3\.4\.(3[1-9]|[4-9][0-9])|CXXABI_1\.3\.(1[4-9]|[2-9][0-9]))")

def is_elf(path):
    if os.path.islink(path) or not os.path.isfile(path):
        return False
    try:
        with open(path, "rb") as fp:
            return fp.read(4) == b"\x7fELF"
    except OSError:
        return False

elfs = []
for root_dir, _, files in os.walk(app_dir):
    if qt_cache_hit == "1" and (root_dir == qt_fallback or root_dir.startswith(qt_fallback + "/")):
        continue
    for fn in sorted(files):
        p = os.path.join(root_dir, fn)
        if is_elf(p):
            elfs.append((root_dir, fn, p))

def process_elf(item):
    root_dir, bn, p = item
    if bn in ("libzalos-glibc-compat.so", "libproxy.so.1") or bn.startswith("libicu"):
        subprocess.run([strip_bin, "--strip-unneeded", "--remove-section=.comment", p], check=False)
        und = subprocess.check_output([objdump_bin, "-T", p], text=True, stderr=subprocess.DEVNULL)
        return [f"{p}: {l}" for l in und.splitlines() if bad_sym_re.search(l)]

    rel_from_dir = os.path.relpath(usr_lib, root_dir)
    rpath_usr = "$ORIGIN" if rel_from_dir == "." else "$ORIGIN/" + rel_from_dir

    if p.startswith(qt_fallback + "/") or p == os.path.join(app_dir, "usr", "bin", "zalos") or p.startswith(os.path.join(app_dir, "usr", "libexec", "zalos") + "/"):
        rel_qt = os.path.relpath(qt_lib, root_dir)
        rpath_qt = "$ORIGIN" if rel_qt == "." else "$ORIGIN/" + rel_qt
        rpath = f"{rpath_qt}:{rpath_usr}"
    else:
        rpath = rpath_usr

    subprocess.check_call(["patchelf", "--set-rpath", rpath, p])

    need_compat = (
        p == os.path.join(app_dir, "usr", "bin", "zalos")
        or p.startswith(os.path.join(app_dir, "usr", "libexec", "zalos") + "/")
    )
    if not need_compat:
        und = subprocess.check_output([objdump_bin, "-T", p], text=True, stderr=subprocess.DEVNULL)
        need_compat = bool(compat_sym_re.search(und))
    if need_compat:
        needed = subprocess.check_output(["patchelf", "--print-needed", p], text=True).splitlines()
        if "libzalos-glibc-compat.so" not in needed:
            subprocess.check_call(["patchelf", "--add-needed", "libzalos-glibc-compat.so", p])

    subprocess.check_call([patcher, p])

    if ".so" in bn:
        subprocess.run([strip_bin, "--strip-unneeded", "--remove-section=.comment", p], check=False)

    und_after = subprocess.check_output([objdump_bin, "-T", p], text=True, stderr=subprocess.DEVNULL)
    return [f"{p}: {l}" for l in und_after.splitlines() if bad_sym_re.search(l)]

bad_lines = []
with concurrent.futures.ThreadPoolExecutor(max_workers=min(8, os.cpu_count() or 4)) as ex:
    for res in ex.map(process_elf, elfs):
        bad_lines.extend(res)

if bad_lines:
    print("❌ Remaining newer glibc/GLIBCXX symbols in AppDir:", file=sys.stderr)
    for line in bad_lines:
        print(line, file=sys.stderr)
    sys.exit(1)
PY
echo "✅ Zero GLIBC > 2.35 or GLIBCXX > 3.4.30 references in AppDir."
if [ "${QT_CACHE_HIT}" != "1" ] && [ -d "${QT_FALLBACK}" ]; then
    rm -rf "${QT_CACHE_DIR}" "${QT_CACHE_DIR}.key"
    cp -a "${QT_FALLBACK}" "${QT_CACHE_DIR}"
    echo "${QT_CACHE_KEY}" > "${QT_CACHE_DIR}.key"
fi

echo "==> Preparing AppDir metadata..."
cp "${WORKSPACE_DIR}/packaging/appimage/AppRun" "${APP_DIR}/AppRun"
chmod +x "${APP_DIR}/AppRun"

cp "${WORKSPACE_DIR}/assets/zalos.desktop" "${APP_DIR}/zalos.desktop"
cp "${WORKSPACE_DIR}/assets/icons/zalos.svg" "${APP_DIR}/zalos.svg"
mkdir -p "${APP_DIR}/usr/share/metainfo"
rm -f "${APP_DIR}/usr/share/metainfo/"*.xml
cp "${WORKSPACE_DIR}/assets/metainfo/io.github.cpfriend1721994.zalos.metainfo.xml" \
    "${APP_DIR}/usr/share/metainfo/io.github.cpfriend1721994.zalos.appdata.xml"

if command -v rsvg-convert &>/dev/null; then
    rsvg-convert -w 256 -h 256 "${WORKSPACE_DIR}/assets/icons/zalos.svg" -o "${APP_DIR}/zalos.png"
    cp "${APP_DIR}/zalos.png" "${APP_DIR}/.DirIcon"
fi

rm -f "${OUTPUT_DIR}/Zalos-${VERSION}-${ARCH}.AppImage" "${OUTPUT_DIR}/Zalos-${VERSION}-${ARCH}.AppImage.zsync" "${OUTPUT_DIR}/Zalos-${VERSION}-${ARCH}-AppDir.tar.gz"
if [ "${ARCH}" = "${HOST_ARCH}" ] && [ "${ZALOS_EMULATED:-0}" != "1" ] && ldconfig -p | grep -q 'libcurl\.so\.4'; then
    DEPS_REPORT="$(HOME=/tmp "${APP_DIR}/AppRun" --check-deps 2>/dev/null || true)"
    grep -Eq "^libcurl +libcurl/" <<<"${DEPS_REPORT}" \
        || { echo "❌ libcurl does not load beside the bundled libraries:"; grep '^libcurl' <<<"${DEPS_REPORT}" || true; exit 1; }
fi

BUILT=0
LOG="/tmp/tools/appimagetool-${ARCH}.log"
mkdir -p /tmp/tools
: > "${LOG}"
if [ "${ZALOS_EMULATED:-0}" = "1" ]; then
    echo "==> Emulated arch detected: skipping appimagetool in QEMU; CI host will wrap AppDir..."
else
    ZSTD_LEVEL="${ZALOS_APPIMAGE_ZSTD_LEVEL:-22}"
    BLOCK_SIZE="${ZALOS_APPIMAGE_BLOCK_SIZE:-64K}"
    UPDATE_INFO="gh-releases-zsync|cpfriend1721994|zalos|latest|Zalos-*-${ARCH}.AppImage.zsync"
    RUNTIME_ARGS=(-n -u "${UPDATE_INFO}" --comp zstd --mksquashfs-opt -processors --mksquashfs-opt "${PACK_THREADS}" --mksquashfs-opt -Xcompression-level --mksquashfs-opt "${ZSTD_LEVEL}" --mksquashfs-opt -b --mksquashfs-opt "${BLOCK_SIZE}")

    PREINSTALLED_APPRUN="/opt/appimagetool/squashfs-root/AppRun"
    PREINSTALLED_RUNTIME="/opt/appimagetool/runtime-${ARCH}"
    if [ -x "${PREINSTALLED_APPRUN}" ] && [ -s "${PREINSTALLED_RUNTIME}" ]; then
        echo "==> Generating AppImage via pre-extracted appimagetool (zstd -${ZSTD_LEVEL} + ${BLOCK_SIZE} blocks)..."
        if ARCH="${ARCH}" "${PREINSTALLED_APPRUN}" "${RUNTIME_ARGS[@]}" --runtime-file "${PREINSTALLED_RUNTIME}" "${APP_DIR}" "${OUTPUT_DIR}/Zalos-${VERSION}-${ARCH}.AppImage" >>"${LOG}" 2>&1; then
            BUILT=1
        fi
    fi

    if [ "${BUILT}" != "1" ]; then
        TOOL="/tmp/tools/appimagetool-${HOST_ARCH}"
        if [ ! -f "${TOOL}" ]; then
            echo "==> Downloading appimagetool (${HOST_ARCH})..."
            case "${HOST_ARCH}" in
                x86_64) APPIMAGETOOL_SHA256=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0 ;;
                aarch64) APPIMAGETOOL_SHA256=f0837e7448a0c1e4e650a93bb3e85802546e60654ef287576f46c71c126a9158 ;;
                *) APPIMAGETOOL_SHA256="" ;;
            esac
            if ! curl -sSfL --retry 5 --retry-delay 3 --retry-all-errors -o "${TOOL}" "https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-${HOST_ARCH}.AppImage"; then
                echo "==> appimagetool download failed (no network access to github.com from this environment)"
                rm -f "${TOOL}"
            fi
            if [ -f "${TOOL}" ] && ! printf '%s  %s\n' "${APPIMAGETOOL_SHA256}" "${TOOL}" | sha256sum -c --status -; then
                echo "==> appimagetool checksum mismatch; discarding download"
                rm -f "${TOOL}"
            fi
            [ -f "${TOOL}" ] && chmod +x "${TOOL}" || true
        fi

        if [ -f "${TOOL}" ] && [ -x "${TOOL}" ]; then
            RUNTIME_FILE="/tmp/tools/runtime-${ARCH}"
            if [ "${ARCH}" = "${HOST_ARCH}" ] && [ ! -f "${RUNTIME_FILE}" ]; then
                OFFSET=$("${TOOL}" --appimage-offset 2>/dev/null || true)
                if [ -n "${OFFSET}" ] && [ "${OFFSET}" -gt 0 ] 2>/dev/null; then
                    head -c "${OFFSET}" "${TOOL}" > "${RUNTIME_FILE}" || rm -f "${RUNTIME_FILE}"
                fi
            elif [ -s "${PREINSTALLED_RUNTIME}" ]; then
                RUNTIME_FILE="${PREINSTALLED_RUNTIME}"
            fi
            [ -s "${RUNTIME_FILE}" ] && RUNTIME_ARGS+=(--runtime-file "${RUNTIME_FILE}")

            echo "==> Generating AppImage via appimagetool (zstd -${ZSTD_LEVEL} + ${BLOCK_SIZE} blocks)..."
            if ARCH="${ARCH}" "${TOOL}" --appimage-extract-and-run "${RUNTIME_ARGS[@]}" "${APP_DIR}" "${OUTPUT_DIR}/Zalos-${VERSION}-${ARCH}.AppImage" >>"${LOG}" 2>&1; then
                BUILT=1
            else
                (
                    cd /tmp/tools
                    rm -rf "squashfs-root-${HOST_ARCH}"
                    "${TOOL}" --appimage-extract >/dev/null 2>&1 || true
                    [ -d squashfs-root ] && mv squashfs-root "squashfs-root-${HOST_ARCH}"
                ) >>"${LOG}" 2>&1 || true
                if [ -x "/tmp/tools/squashfs-root-${HOST_ARCH}/AppRun" ]; then
                    ARCH="${ARCH}" "/tmp/tools/squashfs-root-${HOST_ARCH}/AppRun" "${RUNTIME_ARGS[@]}" "${APP_DIR}" "${OUTPUT_DIR}/Zalos-${VERSION}-${ARCH}.AppImage" >>"${LOG}" 2>&1 && BUILT=1 || echo "==> appimagetool execution failed in this environment."
                fi
            fi
        fi
    fi
fi

if [ "${BUILT}" = "1" ] && [ -f "${OUTPUT_DIR}/Zalos-${VERSION}-${ARCH}.AppImage" ]; then
    ZSYNC_NAME="Zalos-${VERSION}-${ARCH}.AppImage.zsync"
    [ -f "${ZSYNC_NAME}" ] && mv -f "${ZSYNC_NAME}" "${OUTPUT_DIR}/"
    ls -lh "${OUTPUT_DIR}/Zalos-${VERSION}-${ARCH}.AppImage"*
    echo "✅ Generated ${OUTPUT_DIR}/Zalos-${VERSION}-${ARCH}.AppImage"
else
    if [ "${ZALOS_EMULATED:-0}" != "1" ]; then
        echo "==> appimagetool could not produce an AppImage; last lines of ${LOG}:"
        tail -n 15 "${LOG}" 2>/dev/null || true
    fi
    echo "==> Packaging portable AppDir bundle (the CI host wraps it into .AppImage)..."
    tar --use-compress-program="gzip -1" -cf "${OUTPUT_DIR}/Zalos-${VERSION}-${ARCH}-AppDir.tar.gz" -C "${APP_DIR}" .
fi

echo "✅ AppImage build step completed. Artifacts saved in dist/"
