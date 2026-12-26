#!/usr/bin/env bash
set -eo pipefail

WORKSPACE_DIR="${WORKSPACE_DIR:-/workspace}"

bash "${WORKSPACE_DIR}/packaging/nix/build-nix.sh"
ZALOS_NIX_SYSTEM=aarch64-linux ZALOS_NIX_HYBRID_CROSS=1 bash "${WORKSPACE_DIR}/packaging/nix/build-nix.sh"
