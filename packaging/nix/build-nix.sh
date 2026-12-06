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
            VERSION="1.4.4"
            break
        fi
    done < "${WORKSPACE_DIR}/CMakeLists.txt"
fi
if [ -z "${VERSION}" ]; then
    VERSION="1.4.4"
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
if command -v nix &>/dev/null; then
    NIXPKGS_REV=$(nix eval --raw --impure --expr '(builtins.fromJSON (builtins.readFile ./flake.lock)).nodes.nixpkgs.locked.rev')
    NIXPKGS_HASH=$(nix eval --raw --impure --expr '(builtins.fromJSON (builtins.readFile ./flake.lock)).nodes.nixpkgs.locked.narHash')
    echo "==> nixpkgs ${NIXPKGS_REV}"
    nix-build -o /tmp/nix-result -E "import ./default.nix { pkgs = import (builtins.fetchTarball {
        url = \"https://github.com/NixOS/nixpkgs/archive/${NIXPKGS_REV}.tar.gz\"; sha256 = \"${NIXPKGS_HASH}\"; }) { ${PKGS_ARGS} }; }"
    OUT_ARCH="${NIX_SYSTEM%-linux}"
    tar -czf "${OUTPUT_DIR}/zalos-${VERSION}-${OUT_ARCH}-nixos.tar.gz" -C /tmp/nix-result .
    echo "✅ Nix package archive saved: dist/zalos-${VERSION}-${OUT_ARCH}-nixos.tar.gz"
else
    echo "❌ Neither nix-build nor nix command found."
    exit 1
fi

echo "✅ NixOS build step completed successfully."
