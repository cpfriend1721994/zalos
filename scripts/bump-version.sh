#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
cd "${ROOT_DIR}"

read_cmake_version() {
    sed -n 's/^[[:space:]]*project(zalos VERSION \([0-9][0-9.]*\).*/\1/p' CMakeLists.txt | head -n1
}

check_file() {
    local file="$1"
    local pattern="$2"
    if ! grep -Eq "${pattern}" "${file}"; then
        echo "❌ Version mismatch in ${file} (expected pattern: ${pattern})" >&2
        return 1
    fi
}

if [ "${1:-}" = "--check" ]; then
    EXPECTED="${2:-}"
    EXPECTED="${EXPECTED#v}"
    VER="$(read_cmake_version)"
    if [ -z "${VER}" ]; then
        echo "❌ Could not read version from CMakeLists.txt" >&2
        exit 1
    fi
    if [ -n "${EXPECTED}" ] && [ "${VER}" != "${EXPECTED}" ]; then
        echo "❌ Tag v${EXPECTED} does not match CMakeLists.txt version ${VER}" >&2
        exit 1
    fi
    FAIL=0
    check_file default.nix "version = \"${VER}\";" || FAIL=1
    check_file packaging/deb/build-deb.sh "ZALOS_VERSION=\"${VER}\"" || FAIL=1
    check_file packaging/nix/build-nix.sh "VERSION=\"${VER}\"" || FAIL=1
    check_file packaging/rpm/zalos.spec "^Version:[[:space:]]+${VER}$" || FAIL=1
    check_file packaging/pages/package.json "\"version\": \"${VER}\"," || FAIL=1
    check_file src/core/offline/data_transfer.h "m_appVersion\\{QStringLiteral\\(\"${VER}\"\\)\\};" || FAIL=1
    check_file docs/index.html "version-pill\">v${VER}<" || FAIL=1
    check_file docs/index.html "Download release v${VER}" || FAIL=1
    check_file .github/ISSUE_TEMPLATE/bug_report.md "\\[e\\.g\\. ${VER}\\]" || FAIL=1
    check_file README.md "git tag v${VER} && git push origin v${VER}" || FAIL=1
    check_file README.vi.md "git tag v${VER} && git push origin v${VER}" || FAIL=1
    check_file assets/metainfo/io.github.cpfriend1721994.zalos.metainfo.xml "<release version=\"${VER}\"" || FAIL=1
    check_file CHANGELOG.md "^## \\[${VER}\\]" || FAIL=1
    if [ "${FAIL}" != "0" ]; then
        exit 1
    fi
    echo "✅ All release files match version ${VER}"
    exit 0
fi

NEW_VER="${1:-}"
NEW_VER="${NEW_VER#v}"
if ! [[ "${NEW_VER}" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "Usage: $0 <X.Y.Z> | --check [vX.Y.Z]" >&2
    exit 2
fi

OLD_VER="$(read_cmake_version)"
if [ -z "${OLD_VER}" ]; then
    echo "❌ Could not read current version from CMakeLists.txt" >&2
    exit 1
fi

python3 - "${OLD_VER}" "${NEW_VER}" <<'PY'
import pathlib, re, sys

old_v, new_v = sys.argv[1], sys.argv[2]

def sub_file(rel, pattern, repl):
    p = pathlib.Path(rel)
    text = p.read_text()
    new_text, n = re.subn(pattern, repl, text, flags=re.MULTILINE)
    if n == 0:
        raise RuntimeError(f"Pattern not found in {rel}")
    p.write_text(new_text)

sub_file("CMakeLists.txt", r"^(project\(zalos VERSION )\S+", rf"\g<1>{new_v}")
sub_file("default.nix", r'(version = ")[^"]+(")', rf'\g<1>{new_v}\2')
sub_file("packaging/deb/build-deb.sh", r'^(ZALOS_VERSION=")[^"]+(")', rf'\g<1>{new_v}\2')
sub_file("packaging/nix/build-nix.sh", r'(VERSION=")[^"]+(")', rf'\g<1>{new_v}\2')
sub_file("packaging/rpm/zalos.spec", r'^(Version:\s+)\S+', rf'\g<1>{new_v}')
sub_file("packaging/pages/package.json", r'("version": ")[^"]+(")', rf'\g<1>{new_v}\2')
sub_file("src/core/offline/data_transfer.h", r'(m_appVersion\{QStringLiteral\(")[^"]+("\)\};)', rf'\g<1>{new_v}\2')
sub_file("docs/index.html", r'(version-pill">v)[^<]+(<)', rf'\g<1>{new_v}\2')
sub_file("docs/index.html", r'(Download release v)[^"<]+(["<])', rf'\g<1>{new_v}\2')
sub_file("docs/index.html", r'(Tải bản phát hành v)[^<]+(<)', rf'\g<1>{new_v}\2')
sub_file(".github/ISSUE_TEMPLATE/bug_report.md", r'(\[e\.g\. )[^\]]+(\])', rf'\g<1>{new_v}\2')
sub_file("README.md", r'git tag v\S+ && git push origin v\S+', f'git tag v{new_v} && git push origin v{new_v}')
sub_file("README.vi.md", r'git tag v\S+ && git push origin v\S+', f'git tag v{new_v} && git push origin v{new_v}')
PY

echo "✅ Bumped version ${OLD_VER} -> ${NEW_VER} (also update CHANGELOG.md, metainfo XML, and zalos.spec %changelog)"
