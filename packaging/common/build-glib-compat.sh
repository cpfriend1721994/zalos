#!/usr/bin/env bash
set -euo pipefail

GLIB_VERSION="2.90.3"
GLIB_SHA256="03210c169b2e5f122fd7e12070c7423f4fbf9139cecdeb9c6a11ef4d46773574"
WORKSPACE_DIR="${WORKSPACE_DIR:-/workspace}"
OUT_DIR="${WORKSPACE_DIR}/build-glib/lib"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT

export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq build-essential ninja-build pkg-config python3 python3-pip \
    libffi-dev libpcre2-dev zlib1g-dev libmount-dev libblkid-dev curl xz-utils ca-certificates binutils
pip3 install -q meson ninja

curl -fsSL -o "${WORK}/glib.tar.xz" "https://download.gnome.org/sources/glib/2.90/glib-${GLIB_VERSION}.tar.xz"
echo "${GLIB_SHA256}  ${WORK}/glib.tar.xz" | sha256sum -c -
tar -xJf "${WORK}/glib.tar.xz" -C "${WORK}"

cd "${WORK}/glib-${GLIB_VERSION}"
meson setup build --prefix=/opt/zalos-glib --libdir=lib \
    -Dtests=false -Dintrospection=disabled -Ddocumentation=false -Dman-pages=disabled \
    -Dsysprof=disabled -Dselinux=disabled -Dlibmount=disabled -Dnls=disabled -Dgtk_doc=false
ninja -C build -j"$(nproc)"
DESTDIR="${WORK}/stage" ninja -C build install

rm -rf "${OUT_DIR}"
mkdir -p "${OUT_DIR}"
for lib in libglib-2.0 libgobject-2.0 libgio-2.0 libgmodule-2.0 libgthread-2.0; do
    cp -a "${WORK}/stage/opt/zalos-glib/lib/${lib}.so"* "${OUT_DIR}/"
done

for f in "${OUT_DIR}"/*.so.*; do
    [ -L "$f" ] && continue
    max="$(objdump -T "$f" | grep -o 'GLIBC_2\.[0-9]*' | sort -uV | tail -n1 || true)"
    max="${max:-GLIBC_2.2}"
    highest="$(printf '%s\n%s\n' "${max}" "GLIBC_2.35" | sort -V | tail -n1)"
    if [ "${highest}" != "GLIBC_2.35" ]; then
        echo "error: $(basename "$f") needs ${max} (> GLIBC_2.35)" >&2
        exit 1
    fi
    echo "$(basename "$f") max=${max}"
done
echo "glib ${GLIB_VERSION} compat libs in ${OUT_DIR}"
