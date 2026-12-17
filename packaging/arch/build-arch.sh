#!/usr/bin/env bash
set -eo pipefail

echo "=========================================================="
echo "📦 Packaging Zalos .pkg.tar.zst from the .deb staging tree (no recompile)"
echo "=========================================================="

WORKSPACE_DIR="${WORKSPACE_DIR:-/workspace}"
PKG_DIR="${WORKSPACE_DIR}/build-deb/pkg"
OUTPUT_DIR="${WORKSPACE_DIR}/dist"
STAGE_ROOT="$(mktemp -d /tmp/zalos-archpkg.XXXXXX)"
STAGE_DIR="${STAGE_ROOT}/root"
trap 'rm -rf "${STAGE_ROOT}"' EXIT

if [ ! -x "${PKG_DIR}/usr/bin/zalos" ] || [ ! -d "${PKG_DIR}/usr/lib/zalos/qt6" ]; then
    echo "❌ ${PKG_DIR} has no staged build: run packaging/deb/build-deb.sh first" >&2
    exit 1
fi
command -v python3 >/dev/null || { echo "❌ python3 not found" >&2; exit 1; }

VERSION=$(grep -m1 'project(zalos VERSION' "${WORKSPACE_DIR}/CMakeLists.txt" | sed -E 's/.*VERSION ([0-9.]+).*/\1/')
case "${ZALOS_TARGET_ARCH:-$(uname -m)}" in
    x86_64|amd64) ARCH_PKG=x86_64; ARCH_TRIPLET=x86_64-linux-gnu ;;
    aarch64|arm64) ARCH_PKG=aarch64; ARCH_TRIPLET=aarch64-linux-gnu ;;
    *) echo "❌ unsupported architecture ${ZALOS_TARGET_ARCH:-$(uname -m)}" >&2; exit 1 ;;
esac

PKG_FILE="zalos-${VERSION}-1-${ARCH_PKG}.pkg.tar.zst"
mkdir -p "${STAGE_DIR}" "${OUTPUT_DIR}"
cp -a "${PKG_DIR}/." "${STAGE_DIR}/"
rm -rf "${STAGE_DIR}/DEBIAN"

for ossl_lib in libcrypto.so.3 libssl.so.3; do
    if [ -f "/lib/${ARCH_TRIPLET}/${ossl_lib}" ]; then
        cp -L "/lib/${ARCH_TRIPLET}/${ossl_lib}" "${STAGE_DIR}/usr/lib/zalos/qt6/lib/${ossl_lib}"
    elif [ -f "/usr/lib/${ARCH_TRIPLET}/${ossl_lib}" ]; then
        cp -L "/usr/lib/${ARCH_TRIPLET}/${ossl_lib}" "${STAGE_DIR}/usr/lib/zalos/qt6/lib/${ossl_lib}"
    fi
done

INSTALLED_SIZE=$(du -sb "${STAGE_DIR}" | awk '{print $1}')
BUILD_DATE=$(date -u +%s)

cat > "${STAGE_DIR}/.PKGINFO" <<EOF
pkgname = zalos
pkgbase = zalos
pkgver = ${VERSION}-1
pkgdesc = Native Qt6 (C++/QML AOT) messaging client for Zalo on Linux
url = https://github.com/cpfriend1721994/zalos
builddate = ${BUILD_DATE}
packager = Zalos Developers <noreply@zalos.invalid>
size = ${INSTALLED_SIZE}
arch = ${ARCH_PKG}
license = MIT
depend = glibc
depend = gcc-libs
depend = mesa
depend = fontconfig
depend = freetype2
depend = dbus
depend = glib2
depend = libx11
depend = libxcb
depend = libxkbcommon
depend = libxkbcommon-x11
depend = wayland
depend = libxext
depend = libxrandr
depend = libpulse
depend = krb5
depend = openssl
depend = curl
depend = xz
depend = zlib
depend = zstd
depend = brotli
depend = libdrm
depend = icu
optdepend = openh264: video calls (camera)
optdepend = cups: printing images from the viewer
EOF

python3 - "${STAGE_DIR}" <<'PY'
import gzip
import hashlib
import os
import stat
import sys

root = sys.argv[1]
lines = ["#mtree"]

def escape_mtree(path):
    out = []
    for ch in path:
        if ch in " \\#\n\r\t":
            out.append(f"\\{ord(ch):03o}")
        else:
            out.append(ch)
    return "".join(out)

entries = [".PKGINFO"]
for dirpath, dirnames, filenames in os.walk(os.path.join(root, "usr")):
    dirnames.sort()
    filenames.sort()
    rel_dir = os.path.relpath(dirpath, root).replace(os.sep, "/")
    entries.append(rel_dir)
    for fn in filenames:
        entries.append(f"{rel_dir}/{fn}")

for rel in entries:
    full = os.path.join(root, rel)
    st = os.lstat(full)
    mode = stat.S_IMODE(st.st_mode)
    t = int(st.st_mtime)
    esc = escape_mtree("./" + rel)
    if stat.S_ISDIR(st.st_mode):
        lines.append(f"{esc} time={t}.0 mode={mode:o} type=dir")
    elif stat.S_ISLNK(st.st_mode):
        target = escape_mtree(os.readlink(full))
        lines.append(f"{esc} time={t}.0 mode={mode:o} type=link link={target}")
    else:
        with open(full, "rb") as f:
            digest = hashlib.sha256(f.read()).hexdigest()
        lines.append(f"{esc} time={t}.0 mode={mode:o} size={st.st_size} sha256digest={digest} type=file")

with gzip.GzipFile(os.path.join(root, ".MTREE"), "wb", mtime=0) as gz:
    gz.write(("\n".join(lines) + "\n").encode("utf-8"))
PY

echo "==> Packing ${PKG_FILE}..."
(
    cd "${STAGE_DIR}"
    if command -v zstd >/dev/null 2>&1; then
        LANG=C tar --numeric-owner --owner=0 --group=0 -cf - .PKGINFO .MTREE usr | zstd -19 -T0 -q -o "${OUTPUT_DIR}/${PKG_FILE}"
    else
        LANG=C tar --numeric-owner --owner=0 --group=0 -cf "${STAGE_ROOT}/pkg.tar" .PKGINFO .MTREE usr
        python3 - "${STAGE_ROOT}/pkg.tar" "${OUTPUT_DIR}/${PKG_FILE}" <<'PY'
import ctypes
import ctypes.util
import sys

lib_path = ctypes.util.find_library("zstd") or "libzstd.so.1"
lib = ctypes.CDLL(lib_path)

class ZstdBuf(ctypes.Structure):
    _fields_ = [("src", ctypes.c_void_p), ("size", ctypes.c_size_t), ("pos", ctypes.c_size_t)]

lib.ZSTD_createCStream.restype = ctypes.c_void_p
lib.ZSTD_freeCStream.argtypes = [ctypes.c_void_p]
lib.ZSTD_initCStream.argtypes = [ctypes.c_void_p, ctypes.c_int]
lib.ZSTD_initCStream.restype = ctypes.c_size_t
lib.ZSTD_CCtx_setParameter.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int]
lib.ZSTD_CCtx_setParameter.restype = ctypes.c_size_t
lib.ZSTD_compressStream2.argtypes = [ctypes.c_void_p, ctypes.POINTER(ZstdBuf), ctypes.POINTER(ZstdBuf), ctypes.c_int]
lib.ZSTD_compressStream2.restype = ctypes.c_size_t
lib.ZSTD_isError.argtypes = [ctypes.c_size_t]
lib.ZSTD_isError.restype = ctypes.c_uint
lib.ZSTD_CStreamInSize.restype = ctypes.c_size_t
lib.ZSTD_CStreamOutSize.restype = ctypes.c_size_t

in_size = lib.ZSTD_CStreamInSize()
out_size = lib.ZSTD_CStreamOutSize()
cctx = lib.ZSTD_createCStream()
if not cctx:
    raise RuntimeError("ZSTD_createCStream failed")
try:
    if lib.ZSTD_isError(lib.ZSTD_initCStream(cctx, 19)):
        raise RuntimeError("ZSTD_initCStream failed")
    lib.ZSTD_CCtx_setParameter(cctx, 400, 4)
    out_arr = (ctypes.c_ubyte * out_size)()
    out_ptr = ctypes.cast(out_arr, ctypes.c_void_p).value
    with open(sys.argv[1], "rb") as fin, open(sys.argv[2], "wb") as fout:
        while True:
            chunk = fin.read(in_size)
            end_op = 0 if chunk else 2
            in_buf_arr = (ctypes.c_ubyte * len(chunk)).from_buffer_copy(chunk) if chunk else None
            in_buf = ZstdBuf(ctypes.cast(in_buf_arr, ctypes.c_void_p).value if chunk else 0, len(chunk), 0)
            while True:
                out_buf = ZstdBuf(out_ptr, out_size, 0)
                rc = lib.ZSTD_compressStream2(cctx, ctypes.byref(out_buf), ctypes.byref(in_buf), end_op)
                if lib.ZSTD_isError(rc):
                    raise RuntimeError(f"ZSTD_compressStream2 failed: {rc}")
                if out_buf.pos > 0:
                    fout.write(bytes(out_arr[:out_buf.pos]))
                if end_op == 0:
                    if in_buf.pos >= in_buf.size:
                        break
                elif rc == 0:
                    break
            if end_op == 2:
                break
finally:
    lib.ZSTD_freeCStream(cctx)
PY
    fi
)
ls -lh "${OUTPUT_DIR}/${PKG_FILE}"
echo "✅ Arch package saved: dist/${PKG_FILE}"
