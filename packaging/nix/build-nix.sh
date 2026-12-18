#!/usr/bin/env bash
set -eo pipefail

echo "=========================================================="
echo "❄️ Building Zalos for NixOS / Nix"
echo "=========================================================="

WORKSPACE_DIR="${WORKSPACE_DIR:-/workspace}"
OUTPUT_DIR="${WORKSPACE_DIR}/dist"
VERSION=""
if [ -f "${WORKSPACE_DIR}/CMakeLists.txt" ]; then
    while IFS= read -r line; do
        if [[ "$line" =~ project\(zalos\ VERSION\ ([0-9.]+) ]]; then
            VERSION="1.6.3"
            break
        fi
    done < "${WORKSPACE_DIR}/CMakeLists.txt"
fi
if [ -z "${VERSION}" ]; then
    VERSION="1.6.3"
fi
mkdir -p "${OUTPUT_DIR}"

cd "${WORKSPACE_DIR}"

git config --global --add safe.directory "*" || true

mkdir -p ~/.config/nix
HOST_SYSTEM="$(uname -m)-linux"
NIX_SYSTEM="${ZALOS_NIX_SYSTEM:-${HOST_SYSTEM}}"
case "${NIX_SYSTEM}" in
    arm64-linux) NIX_SYSTEM="aarch64-linux" ;;
    amd64-linux) NIX_SYSTEM="x86_64-linux" ;;
esac

NIX_SANDBOX=true
NIX_CORES="${ZALOS_NIX_CORES:-0}"
NIX_MAX_JOBS="${ZALOS_NIX_MAX_JOBS:-auto}"
EXTRA_PLATFORMS=""
CROSS_CONFIG=""
PKGS_ARGS="system = \"${NIX_SYSTEM}\";"
if [ "${NIX_SYSTEM}" != "${HOST_SYSTEM}" ]; then
    case "${NIX_SYSTEM}" in
        aarch64-linux) CROSS_CONFIG="aarch64-unknown-linux-gnu" ;;
        *) echo "❌ No cross configuration for ${NIX_SYSTEM}"; exit 1 ;;
    esac
    if [ "${ZALOS_NIX_CROSS:-0}" = "1" ]; then
        PKGS_ARGS="localSystem = \"${HOST_SYSTEM}\"; crossSystem = { config = \"${CROSS_CONFIG}\"; };"
        echo "==> Cross-compiling ${NIX_SYSTEM} from ${HOST_SYSTEM} (build tools run natively, sandbox on, max-jobs=${NIX_MAX_JOBS}, cores=${NIX_CORES})"
    else
        EXTRA_PLATFORMS="extra-platforms = ${NIX_SYSTEM}"
        ZALOS_EMULATED=1
    fi
fi
if [ "${ZALOS_EMULATED:-0}" = "1" ]; then
    NIX_SANDBOX=false
    NIX_MAX_JOBS="${ZALOS_NIX_MAX_JOBS:-1}"
    echo "==> Emulated architecture detected (${NIX_SYSTEM}): disabling the Nix sandbox, cores=${NIX_CORES}, max-jobs=${NIX_MAX_JOBS}"
fi
cat << EOF > ~/.config/nix/nix.conf
experimental-features = nix-command flakes
substituters = https://cache.nixos.org
trusted-public-keys = cache.nixos.org-1:6NCHdD59X431o0gWypbMrAURkbJ16ZPMQFGspcDShjY=
${EXTRA_PLATFORMS}
sandbox = ${NIX_SANDBOX}
filter-syscalls = ${NIX_SANDBOX}
cores = ${NIX_CORES}
max-jobs = ${NIX_MAX_JOBS}
download-attempts = 10
connect-timeout = 15
stalled-download-timeout = 300
EOF

echo "==> Building Zalos package via default.nix (${NIX_SYSTEM})..."
if [ -n "${ZALOS_CCACHE_DIR:-}" ]; then
    mkdir -p "${ZALOS_CCACHE_DIR}"
    export CCACHE_DIR="${ZALOS_CCACHE_DIR}"
    export CCACHE_BASEDIR="${WORKSPACE_DIR}"
    export CCACHE_SLOPPINESS="time_macros,include_file_mtime"
fi
if command -v nix &>/dev/null; then
    NIXPKGS_REV=$(nix eval --raw --impure --expr '(builtins.fromJSON (builtins.readFile ./flake.lock)).nodes.nixpkgs.locked.rev')
    NIXPKGS_HASH=$(nix eval --raw --impure --expr '(builtins.fromJSON (builtins.readFile ./flake.lock)).nodes.nixpkgs.locked.narHash')
    echo "==> nixpkgs ${NIXPKGS_REV}"
    if [ "${ZALOS_NIX_HYBRID_CROSS:-0}" = "1" ] && [ "${NIX_SYSTEM}" = "aarch64-linux" ] && [ "${HOST_SYSTEM}" = "x86_64-linux" ]; then
        echo "==> Hybrid cross-compiling aarch64-linux on x86_64-linux (zero QEMU)..."
        NIXPKGS_TARBALL="https://github.com/NixOS/nixpkgs/archive/${NIXPKGS_REV}.tar.gz"
        read -r HOST_TOOLS_JSON < <(nix eval --json --impure --expr "
            let pkgs = import (builtins.fetchTarball { url = \"${NIXPKGS_TARBALL}\"; sha256 = \"${NIXPKGS_HASH}\"; }) { system = \"x86_64-linux\"; };
            in {
                cmake = \"\${pkgs.cmake}\";
                ninja = \"\${pkgs.ninja}\";
                mold = \"\${pkgs.mold}\";
                ccache = \"\${pkgs.ccache}\";
                pkgConfig = \"\${pkgs.pkg-config}\";
                qtHost = \"\${pkgs.qt6.qtbase}\";
                qtDeclHost = \"\${pkgs.qt6.qtdeclarative}\";
                crossGcc = \"\${pkgs.pkgsCross.aarch64-multiplatform.buildPackages.gcc}\";
                bash = \"\${pkgs.bash}\";
                makeWrapper = \"\${pkgs.makeWrapper}\";
            }
        ")
        nix-build --no-out-link -E "let pkgs = import (builtins.fetchTarball { url = \"${NIXPKGS_TARBALL}\"; sha256 = \"${NIXPKGS_HASH}\"; }) { system = \"x86_64-linux\"; }; in with pkgs; [ cmake ninja mold ccache pkg-config qt6.qtbase qt6.qtdeclarative pkgsCross.aarch64-multiplatform.buildPackages.gcc makeWrapper ]" >/dev/null
        TARGET_PATHS=$(nix-build --no-out-link -E "let pkgs = import (builtins.fetchTarball { url = \"${NIXPKGS_TARBALL}\"; sha256 = \"${NIXPKGS_HASH}\"; }) { system = \"aarch64-linux\"; }; drv = import ./default.nix { inherit pkgs; }; roots = drv.buildInputs ++ [ pkgs.pulseaudio pkgs.libpulseaudio ]; closure = builtins.genericClosure { startSet = map (p: { key = p.name; val = p; }) roots; operator = item: map (q: { key = q.name; val = q; }) (item.val.propagatedBuildInputs or []); }; in builtins.concatMap (item: [ item.val item.val.out ] ++ pkgs.lib.optional (item.val ? dev) item.val.dev) closure")
        TARGET_PATHS_ARR=()
        while IFS= read -r p; do [ -n "${p}" ] && TARGET_PATHS_ARR+=("${p}"); done <<< "${TARGET_PATHS}"
        HOST_TOOLS_FLAT="${HOST_TOOLS_JSON//\{/}"
        HOST_TOOLS_FLAT="${HOST_TOOLS_FLAT//\}/}"
        IFS=',' read -ra HOST_TOOL_PAIRS <<< "${HOST_TOOLS_FLAT}"
        for pair in "${HOST_TOOL_PAIRS[@]}"; do
            key="${pair%%:*}"
            key="${key//\"/}"
            value="${pair#*:}"
            value="${value//\"/}"
            printf -v "HOST_${key^^}" '%s' "${value}"
        done
        HOST_QT_PREFIX=$(nix-build --no-out-link -E "let pkgs = import (builtins.fetchTarball { url = \"${NIXPKGS_TARBALL}\"; sha256 = \"${NIXPKGS_HASH}\"; }) { system = \"x86_64-linux\"; }; in pkgs.symlinkJoin { name = \"zalos-qt-host\"; paths = [ pkgs.qt6.qtbase pkgs.qt6.qtdeclarative ]; }")
        export PATH="${HOST_CCACHE}/bin:${HOST_CMAKE}/bin:${HOST_NINJA}/bin:${HOST_MOLD}/bin:${HOST_PKGCONFIG}/bin:${HOST_CROSSGCC}/bin:${HOST_QTDECLHOST}/libexec:${HOST_QTHOST}/libexec:${PATH}"
        ROOT_PATHS=""
        PKG_DIRS=""
        OPENH264_LIB=""
        PULSE_BIN=""
        PULSE_LIB=""
        QT_PLUGINS=""
        QML_IMPORTS=""
        INCLUDE_FLAGS=""
        LINK_FLAGS=""
        for p in "${TARGET_PATHS_ARR[@]}"; do
            ROOT_PATHS="${ROOT_PATHS} ${p}"
            [ -d "${p}/include" ] && INCLUDE_FLAGS="${INCLUDE_FLAGS} -isystem ${p}/include"
            [ -d "${p}/lib" ] && LINK_FLAGS="${LINK_FLAGS} -L${p}/lib -Wl,-rpath-link,${p}/lib"
            [ -d "${p}/lib/pkgconfig" ] && PKG_DIRS="${PKG_DIRS:+${PKG_DIRS}:}${p}/lib/pkgconfig"
            [ -d "${p}/share/pkgconfig" ] && PKG_DIRS="${PKG_DIRS:+${PKG_DIRS}:}${p}/share/pkgconfig"
            [ -f "${p}/lib/libopenh264.so" ] && OPENH264_LIB="${p}/lib/libopenh264.so"
            [ -d "${p}/lib/qt-6/plugins" ] && QT_PLUGINS="${QT_PLUGINS:+${QT_PLUGINS}:}${p}/lib/qt-6/plugins"
            [ -d "${p}/lib/qt-6/qml" ] && QML_IMPORTS="${QML_IMPORTS:+${QML_IMPORTS}:}${p}/lib/qt-6/qml"
            [ -x "${p}/bin/pactl" ] && PULSE_BIN="${PULSE_BIN:+${PULSE_BIN}:}${p}/bin"
            [ -d "${p}/lib" ] && [[ "${p}" == *pulseaudio* ]] && PULSE_LIB="${PULSE_LIB:+${PULSE_LIB}:}${p}/lib"
        done
        export PKG_CONFIG_LIBDIR="${PKG_DIRS}"
        TOOLCHAIN_FILE="/tmp/nix-aarch64-toolchain.cmake"
        cat << TCEOF > "${TOOLCHAIN_FILE}"
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_C_COMPILER aarch64-unknown-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-unknown-linux-gnu-g++)
set(CMAKE_AR aarch64-unknown-linux-gnu-ar CACHE FILEPATH "" FORCE)
set(CMAKE_RANLIB aarch64-unknown-linux-gnu-ranlib CACHE FILEPATH "" FORCE)
set(CMAKE_STRIP aarch64-unknown-linux-gnu-strip CACHE FILEPATH "" FORCE)
set(QT_HOST_PATH "${HOST_QT_PREFIX}" CACHE PATH "")
set(QT_HOST_PATH_CMAKE_DIR "${HOST_QT_PREFIX}/lib/cmake" CACHE PATH "")
set(CMAKE_PREFIX_PATH "${ROOT_PATHS// /;}" CACHE PATH "")
set(CMAKE_FIND_ROOT_PATH ${ROOT_PATHS})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(CMAKE_C_FLAGS_INIT "${INCLUDE_FLAGS}")
set(CMAKE_CXX_FLAGS_INIT "${INCLUDE_FLAGS}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "${LINK_FLAGS}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${LINK_FLAGS}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${LINK_FLAGS}")
TCEOF
        CCACHE_FLAGS=()
        if [ -n "${ZALOS_CCACHE_DIR:-}" ]; then
            CCACHE_FLAGS=(-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache)
        fi
        rm -rf /tmp/nix-cross-build /tmp/nix-result
        cmake -S "${WORKSPACE_DIR}" -B /tmp/nix-cross-build -G Ninja \
            -DCMAKE_TOOLCHAIN_FILE="${TOOLCHAIN_FILE}" \
            -DCMAKE_BUILD_TYPE=Release \
            -DCMAKE_INSTALL_PREFIX=/tmp/nix-result \
            -DBUILD_TESTING=OFF \
            -DZALOS_QML_AOT=ON \
            -DZALOS_SYSTEM_OPUS=ON \
            -DZALOS_SYSTEM_YYJSON=ON \
            "${CCACHE_FLAGS[@]}"
        cmake --build /tmp/nix-cross-build -j "$(nproc)"
        cmake --install /tmp/nix-cross-build
        if [ -x /tmp/nix-result/bin/zalos ]; then
            mv /tmp/nix-result/bin/zalos /tmp/nix-result/bin/.zalos-wrapped
            cat << WEOF > /tmp/nix-result/bin/zalos
#!/bin/sh
export ZALOS_OPENH264="\${ZALOS_OPENH264:-${OPENH264_LIB}}"
export QT_PLUGIN_PATH="${QT_PLUGINS}\${QT_PLUGIN_PATH:+:\$QT_PLUGIN_PATH}"
export QML2_IMPORT_PATH="${QML_IMPORTS}\${QML2_IMPORT_PATH:+:\$QML2_IMPORT_PATH}"
export QML_IMPORT_PATH="${QML_IMPORTS}\${QML_IMPORT_PATH:+:\$QML_IMPORT_PATH}"
${PULSE_BIN:+export PATH="${PULSE_BIN}\${PATH:+:\$PATH}"}
${PULSE_LIB:+export LD_LIBRARY_PATH="${PULSE_LIB}\${LD_LIBRARY_PATH:+:\$LD_LIBRARY_PATH}"}
exec "\$(dirname "\$0")/.zalos-wrapped" "\$@"
WEOF
            chmod +x /tmp/nix-result/bin/zalos
        fi
    else
        nix-build -o /tmp/nix-result -E "import ./default.nix { pkgs = import (builtins.fetchTarball {
            url = \"https://github.com/NixOS/nixpkgs/archive/${NIXPKGS_REV}.tar.gz\"; sha256 = \"${NIXPKGS_HASH}\"; }) { ${PKGS_ARGS} }; }"
    fi
    OUT_ARCH="${NIX_SYSTEM%-linux}"
    tar -czf "${OUTPUT_DIR}/zalos-${VERSION}-${OUT_ARCH}-nixos.tar.gz" -C /tmp/nix-result .
    echo "✅ Nix package archive saved: dist/zalos-${VERSION}-${OUT_ARCH}-nixos.tar.gz"
else
    echo "❌ Neither nix-build nor nix command found."
    exit 1
fi

echo "✅ NixOS build step completed successfully."
