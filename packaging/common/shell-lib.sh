zalos_banner() {
    echo "=========================================================="
}

zalos_version() {
    grep -m1 'project(zalos VERSION' "${WORKSPACE_DIR}/CMakeLists.txt" | sed -E 's/.*VERSION ([0-9.]+).*/\1/'
}

zalos_build_jobs() {
    BUILD_JOBS="$(nproc)"
    if [ "${ZALOS_EMULATED:-0}" = "1" ] && [ "${BUILD_JOBS}" -gt 5 ]; then
        BUILD_JOBS=5
    fi
}
