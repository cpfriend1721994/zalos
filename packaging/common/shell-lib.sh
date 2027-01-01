zalos_banner() {
    echo "=========================================================="
}

zalos_version() {
    grep -m1 'project(zalos VERSION' "${WORKSPACE_DIR}/CMakeLists.txt" | sed -E 's/.*VERSION ([0-9.]+).*/\1/'
}

zalos_mem_mib() {
    local mem_kib mem_mib=0 cg_raw="" cg_mib
    mem_kib="$(awk '/^MemTotal:/ {print $2; exit}' /proc/meminfo 2>/dev/null || true)"
    if [[ "${mem_kib}" =~ ^[0-9]+$ ]] && [ "${mem_kib}" -gt 0 ]; then
        mem_mib=$(( mem_kib / 1024 ))
    fi
    if [ -r /sys/fs/cgroup/memory.max ]; then
        cg_raw="$(cat /sys/fs/cgroup/memory.max 2>/dev/null || true)"
    elif [ -r /sys/fs/cgroup/memory/memory.limit_in_bytes ]; then
        cg_raw="$(cat /sys/fs/cgroup/memory/memory.limit_in_bytes 2>/dev/null || true)"
    fi
    if [[ "${cg_raw}" =~ ^[0-9]+$ ]] && [ "${cg_raw}" -gt 0 ] && [ "${cg_raw}" -lt 1125899906842624 ]; then
        cg_mib=$(( cg_raw / 1048576 ))
        if [ "${cg_mib}" -gt 0 ] && { [ "${mem_mib}" -eq 0 ] || [ "${cg_mib}" -lt "${mem_mib}" ]; }; then
            mem_mib="${cg_mib}"
        fi
    fi
    echo "${mem_mib}"
}

zalos_avail_mem_mib() {
    local mem_kib avail_mib=0 cg_max="" cg_cur="" cg_avail
    mem_kib="$(awk '/^MemAvailable:/ {print $2; exit}' /proc/meminfo 2>/dev/null || true)"
    if [[ ! "${mem_kib}" =~ ^[0-9]+$ ]] || [ "${mem_kib}" -le 0 ]; then
        mem_kib="$(awk '/^(MemFree|Buffers|Cached):/ {sum += $2} END {print sum}' /proc/meminfo 2>/dev/null || true)"
    fi
    if [[ "${mem_kib}" =~ ^[0-9]+$ ]] && [ "${mem_kib}" -gt 0 ]; then
        avail_mib=$(( mem_kib / 1024 ))
    else
        avail_mib="$(zalos_mem_mib)"
    fi
    if [ -r /sys/fs/cgroup/memory.max ] && [ -r /sys/fs/cgroup/memory.current ]; then
        cg_max="$(cat /sys/fs/cgroup/memory.max 2>/dev/null || true)"
        cg_cur="$(cat /sys/fs/cgroup/memory.current 2>/dev/null || true)"
    elif [ -r /sys/fs/cgroup/memory/memory.limit_in_bytes ] && [ -r /sys/fs/cgroup/memory/memory.usage_in_bytes ]; then
        cg_max="$(cat /sys/fs/cgroup/memory/memory.limit_in_bytes 2>/dev/null || true)"
        cg_cur="$(cat /sys/fs/cgroup/memory/memory.usage_in_bytes 2>/dev/null || true)"
    fi
    if [[ "${cg_max}" =~ ^[0-9]+$ ]] && [[ "${cg_cur}" =~ ^[0-9]+$ ]] && [ "${cg_max}" -gt 0 ] && [ "${cg_max}" -lt 1125899906842624 ]; then
        if [ "${cg_max}" -gt "${cg_cur}" ]; then
            cg_avail=$(( (cg_max - cg_cur) / 1048576 ))
        else
            cg_avail=0
        fi
        if [ "${avail_mib}" -eq 0 ] || [ "${cg_avail}" -lt "${avail_mib}" ]; then
            avail_mib="${cg_avail}"
        fi
    fi
    echo "${avail_mib}"
}

zalos_usable_mem_mib() {
    local total avail reserve max_reserve usable
    total="$(zalos_mem_mib)"
    avail="$(zalos_avail_mem_mib)"
    if [ "${avail}" -le 0 ]; then
        echo 0
        return
    fi
    reserve=$(( total * 15 / 100 ))
    if [ "${reserve}" -lt 2048 ]; then
        reserve=2048
    fi
    max_reserve=$(( total / 3 ))
    if [ "${max_reserve}" -gt 0 ] && [ "${reserve}" -gt "${max_reserve}" ]; then
        reserve="${max_reserve}"
    fi
    if [ "${avail}" -lt 1024 ]; then
        usable=$(( avail / 2 ))
    else
        usable=$(( avail - reserve ))
        if [ "${usable}" -lt 512 ]; then
            usable=512
        fi
    fi
    echo "${usable}"
}

zalos_low_mem() {
    local mem_mib
    mem_mib="$(zalos_mem_mib)"
    [ "${mem_mib}" -gt 0 ] && [ "${mem_mib}" -lt 16384 ]
}

zalos_unity_batch_size() {
    if [ -n "${ZALOS_UNITY_BATCH_SIZE:-}" ]; then
        UNITY_BATCH_SIZE="${ZALOS_UNITY_BATCH_SIZE}"
    elif zalos_low_mem; then
        UNITY_BATCH_SIZE=4
    else
        UNITY_BATCH_SIZE=8
    fi
}

zalos_build_jobs() {
    local usable mem_jobs per_job_mib="${1:-}"
    if [ -n "${ZALOS_BUILD_JOBS:-}" ]; then
        BUILD_JOBS="${ZALOS_BUILD_JOBS}"
        return
    fi
    BUILD_JOBS="$(nproc)"
    if [ "${ZALOS_EMULATED:-0}" = "1" ] && [ "${BUILD_JOBS}" -gt 5 ]; then
        BUILD_JOBS=5
    fi
    if [ -z "${per_job_mib}" ]; then
        if zalos_low_mem; then
            per_job_mib=1536
        else
            per_job_mib=2560
        fi
    fi
    usable="$(zalos_usable_mem_mib)"
    if [ "${usable}" -gt 0 ]; then
        mem_jobs=$(( usable / per_job_mib ))
        if [ "${mem_jobs}" -lt 1 ]; then
            mem_jobs=1
        fi
        if [ "${BUILD_JOBS}" -gt "${mem_jobs}" ]; then
            BUILD_JOBS="${mem_jobs}"
        fi
    fi
}

zalos_ctest_jobs() {
    local usable mem_jobs per_job_mib=240
    if [ -n "${DOD_CTEST_JOBS:-}" ]; then
        CTEST_JOBS="${DOD_CTEST_JOBS}"
        return
    fi
    if [ -n "${ZALOS_CTEST_JOBS:-}" ]; then
        CTEST_JOBS="${ZALOS_CTEST_JOBS}"
        return
    fi
    CTEST_JOBS="$(nproc)"
    usable="$(zalos_usable_mem_mib)"
    if [ "${usable}" -gt 0 ]; then
        mem_jobs=$(( usable / per_job_mib ))
        if [ "${usable}" -ge 512 ] && [ "${mem_jobs}" -lt 2 ]; then
            mem_jobs=2
        elif [ "${mem_jobs}" -lt 1 ]; then
            mem_jobs=1
        fi
        if [ "${CTEST_JOBS}" -gt "${mem_jobs}" ]; then
            CTEST_JOBS="${mem_jobs}"
        fi
    fi
}

zalos_pack_threads() {
    local usable max_t zstd_lvl per_thread_mib
    PACK_THREADS="$(nproc)"
    zstd_lvl="${ZALOS_APPIMAGE_ZSTD_LEVEL:-22}"
    usable="$(zalos_usable_mem_mib)"
    if [ "${usable}" -gt 0 ]; then
        if [ "${zstd_lvl}" -le 9 ]; then
            per_thread_mib=256
            max_t=$(( usable / per_thread_mib ))
        else
            per_thread_mib=1024
            max_t=$(( usable / per_thread_mib ))
            if zalos_low_mem && [ "${max_t}" -gt 2 ]; then
                max_t=2
            fi
        fi
        if [ "${max_t}" -lt 1 ]; then
            max_t=1
        fi
        if [ "${PACK_THREADS}" -gt "${max_t}" ]; then
            PACK_THREADS="${max_t}"
        fi
    fi
}
