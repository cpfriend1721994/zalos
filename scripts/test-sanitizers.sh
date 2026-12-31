#!/usr/bin/env bash
set -eo pipefail

MODE="${1:-address}"
IMAGE="${ZALOS_TEST_IMAGE:-localhost/zalos-ubuntu:24.04}"
ENGINE="${CONTAINER_ENGINE:-podman}"
REPO="$(cd "$(dirname "$0")/.." && pwd)"

case "${MODE}" in
    address)
        SANITIZE="address;undefined"
        BUILD_DIR="build-asan"
        SUITES="test_crypto test_models test_protocol test_errors test_sync_v2 test_qr_encoder test_fuzz test_spec test_qr_login test_mpris_bus test_shortcut_bus test_e2e"
        ;;
    thread)
        SANITIZE="thread"
        BUILD_DIR="build-tsan"
        SUITES="test_qr_login test_mpris_bus test_shortcut_bus test_e2e test_fuzz"
        ;;
    *)
        echo "usage: $0 address|thread" >&2
        exit 2
        ;;
esac

REGEX="^($(echo ${SUITES} | tr ' ' '|'))\$"

exec "${ENGINE}" run --rm --init \
    -v "${REPO}:/workspace:z" \
    -w /workspace -e HOME=/tmp \
    -e ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0:abort_on_error=1}" \
    -e UBSAN_OPTIONS="${UBSAN_OPTIONS:-print_stacktrace=1:halt_on_error=1}" \
    -e TSAN_OPTIONS="${TSAN_OPTIONS:-halt_on_error=1:second_deadlock_stack=1}" \
    "${IMAGE}" bash -c "
        set -eo pipefail
        cmake -B ${BUILD_DIR} -S /workspace -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DZALOS_SANITIZE='${SANITIZE}' >/dev/null
        cmake --build ${BUILD_DIR} --parallel \"\$(nproc)\" --target ${SUITES}
        cd ${BUILD_DIR}
        xvfb-run -a dbus-run-session -- ctest --output-on-failure -R '${REGEX}'
    "
