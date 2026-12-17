#!/usr/bin/env bash
set -eo pipefail

WORKSPACE_DIR="${WORKSPACE_DIR:-/workspace}"

ZALOS_DEB_STAGE_ONLY=1 bash "${WORKSPACE_DIR}/packaging/deb/build-deb.sh"

PIDS=()
ZALOS_DEB_PACK_ONLY=1 bash "${WORKSPACE_DIR}/packaging/deb/build-deb.sh" &
PIDS+=($!)
bash "${WORKSPACE_DIR}/packaging/appimage/build-appimage.sh" &
PIDS+=($!)
bash "${WORKSPACE_DIR}/packaging/rpm/build-rpm-prebuilt.sh" &
PIDS+=($!)
bash "${WORKSPACE_DIR}/packaging/arch/build-arch.sh" &
PIDS+=($!)

RC=0
for pid in "${PIDS[@]}"; do
    if ! wait "${pid}"; then
        RC=1
    fi
done
exit "${RC}"
