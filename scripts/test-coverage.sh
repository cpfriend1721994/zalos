#!/usr/bin/env bash
set -eo pipefail

IMAGE="${ZALOS_TEST_IMAGE:-localhost/zalos-ubuntu:24.04}"
ENGINE="${CONTAINER_ENGINE:-podman}"
REPO="$(cd "$(dirname "$0")/.." && pwd)"
MIN_LINE="${ZALOS_COVERAGE_MIN:-0}"

exec "${ENGINE}" run --rm --init \
    -v "${REPO}:/workspace:z" \
    -w /workspace -e HOME=/tmp \
    "${IMAGE}" bash -c "
        set -eo pipefail
        cmake -B build-cov -S /workspace -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DZALOS_COVERAGE=ON >/dev/null
        cmake --build build-cov --parallel \"\$(nproc)\"
        cd build-cov
        xvfb-run -a dbus-run-session -- ctest --output-on-failure -R '^(test_e2e|test_models|test_pc_transfer)\$'
        xvfb-run -a dbus-run-session -- ctest --output-on-failure -j\"\$(nproc)\" -E '^(test_e2e|test_models|test_pc_transfer|ui_visual_diff)\$'
        cd /workspace
        gcovr --root /workspace --object-directory /workspace/build-cov --filter 'src/core/' --exclude 'src/core/network/qrcodegen.*' \
            --print-summary --fail-under-line ${MIN_LINE} --json-summary build-cov/coverage-summary.json
    "
