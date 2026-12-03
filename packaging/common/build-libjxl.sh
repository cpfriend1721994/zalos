#!/bin/bash
set -euo pipefail

DEST_LIB="${1:?usage: build-libjxl.sh <qt-lib-dir> [toolchain-file]}"
TOOLCHAIN="${2:-}"

BROTLI_VERSION="1.2.1"
BROTLI_SHA256="98d35d11a78dc453aebb7d10c3748f3f73ff78c8267c0dc697b8631f67bf7e8f"
HWY_VERSION="1.4.0"
HWY_SHA256="e72241ac9524bb653ae52ced768b508045d4438726a303f10181a38f764a453c"
JXL_VERSION="0.13.0"
JXL_SHA256="24d18c9af2d1f5a17730b3f8d3f70a5c16e5ac303f5d9d5fe9dc00cf7ca82af2"

WORK="$(mktemp -d)"
DEPS="/opt/jxl-deps"
PREFIX="/opt/jxl"
trap 'rm -rf "${WORK}"' EXIT

COMMON=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_LIBDIR=lib -DBUILD_TESTING=OFF
    -DCMAKE_PROJECT_INCLUDE="${WORK}/slim.cmake")
cat > "${WORK}/slim.cmake" <<'CMAKE'
add_compile_options(-ffunction-sections -fdata-sections)
add_link_options(LINKER:--gc-sections LINKER:--as-needed)
CMAKE
if [ -n "${TOOLCHAIN}" ]; then
    COMMON+=(-DCMAKE_TOOLCHAIN_FILE="${TOOLCHAIN}")
fi

fetch() {
    curl -fsSL --retry 5 "$1" -o "${WORK}/$2"
    echo "$3  ${WORK}/$2" | sha256sum -c -
    tar -xzf "${WORK}/$2" -C "${WORK}"
}

fetch "https://github.com/google/brotli/archive/refs/tags/v${BROTLI_VERSION}.tar.gz" brotli.tar.gz "${BROTLI_SHA256}"
fetch "https://github.com/google/highway/archive/refs/tags/${HWY_VERSION}.tar.gz" highway.tar.gz "${HWY_SHA256}"
fetch "https://github.com/libjxl/libjxl/archive/refs/tags/v${JXL_VERSION}.tar.gz" libjxl.tar.gz "${JXL_SHA256}"

cmake "${COMMON[@]}" -S "${WORK}/brotli-${BROTLI_VERSION}" -B "${WORK}/brotli-build" \
    -DCMAKE_INSTALL_PREFIX="${DEPS}" -DBUILD_SHARED_LIBS=OFF -DBROTLI_DISABLE_TESTS=ON -DBROTLI_BUILD_TOOLS=OFF
cmake --build "${WORK}/brotli-build" --parallel "$(nproc)"
cmake --install "${WORK}/brotli-build"

cmake "${COMMON[@]}" -S "${WORK}/highway-${HWY_VERSION}" -B "${WORK}/hwy-build" \
    -DCMAKE_INSTALL_PREFIX="${DEPS}" -DBUILD_SHARED_LIBS=OFF -DHWY_ENABLE_TESTS=OFF -DHWY_ENABLE_EXAMPLES=OFF \
    -DHWY_ENABLE_CONTRIB=OFF -DHWY_ENABLE_INSTALL=ON
cmake --build "${WORK}/hwy-build" --parallel "$(nproc)"
cmake --install "${WORK}/hwy-build"

PKG_CONFIG_PATH="${DEPS}/lib/pkgconfig${PKG_CONFIG_PATH:+:${PKG_CONFIG_PATH}}" \
cmake "${COMMON[@]}" -S "${WORK}/libjxl-${JXL_VERSION}" -B "${WORK}/jxl-build" \
    -DCMAKE_INSTALL_PREFIX="${PREFIX}" -DCMAKE_PREFIX_PATH="${DEPS}" -DBUILD_SHARED_LIBS=ON \
    -DJPEGXL_FORCE_SYSTEM_BROTLI=ON -DJPEGXL_FORCE_SYSTEM_HWY=ON -DJPEGXL_FORCE_SYSTEM_LCMS2=ON \
    -DJPEGXL_ENABLE_SKCMS=OFF -DJPEGXL_ENABLE_TOOLS=OFF -DJPEGXL_ENABLE_DEVTOOLS=OFF \
    -DJPEGXL_ENABLE_FUZZERS=OFF -DJPEGXL_ENABLE_BENCHMARK=OFF -DJPEGXL_ENABLE_EXAMPLES=OFF \
    -DJPEGXL_ENABLE_MANPAGES=OFF -DJPEGXL_ENABLE_DOXYGEN=OFF -DJPEGXL_ENABLE_JNI=OFF \
    -DJPEGXL_ENABLE_SJPEG=OFF -DJPEGXL_ENABLE_OPENEXR=OFF -DJPEGXL_ENABLE_VIEWERS=OFF \
    -DJPEGXL_ENABLE_PLUGINS=OFF -DJPEGXL_ENABLE_TCMALLOC=OFF -DJPEGXL_BUNDLE_LIBPNG=OFF \
    -DJPEGXL_ENABLE_HWY_AVX3_DL=OFF
cmake --build "${WORK}/jxl-build" --parallel "$(nproc)"
cmake --install "${WORK}/jxl-build" --strip

READELF="readelf"
if [ -n "${TOOLCHAIN}" ] && command -v aarch64-linux-gnu-readelf >/dev/null 2>&1; then
    READELF="aarch64-linux-gnu-readelf"
fi
for lib in "${PREFIX}"/lib/libjxl*.so.*.*.*; do
    if "${READELF}" -d "${lib}" | grep -E 'NEEDED.*lib(brotli|hwy)'; then
        echo "${lib} must link brotli and highway statically" >&2
        exit 1
    fi
done
cp -a "${PREFIX}"/lib/libjxl*.so* "${DEST_LIB}/"
echo "libjxl ${JXL_VERSION} (brotli ${BROTLI_VERSION}, highway ${HWY_VERSION}) installed into ${DEST_LIB}"
