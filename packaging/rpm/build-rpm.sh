#!/usr/bin/env bash
set -eo pipefail

WORKSPACE_DIR="${WORKSPACE_DIR:-/workspace}"
. "${WORKSPACE_DIR}/packaging/common/shell-lib.sh"

zalos_banner
echo "📦 Building Zalos RPM Package"
zalos_banner

RPMBUILD_DIR="$(mktemp -d /tmp/zalos-rpmbuild.XXXXXX)"
OUTPUT_DIR="${WORKSPACE_DIR}/dist"
SRC_LIST="$(mktemp /tmp/zalos-src-files.XXXXXX)"
trap 'rm -f "${SRC_LIST}"' EXIT

mkdir -p "${RPMBUILD_DIR}/"{BUILD,RPMS,SOURCES,SPECS,SRPMS} "${OUTPUT_DIR}"

VERSION=$(zalos_version)
TARBALL_NAME="zalos-${VERSION}.tar.gz"
echo "==> Creating source tarball ${TARBALL_NAME}..."
( cd "${WORKSPACE_DIR}" &&
  find . -mindepth 1 \
      \( -path './.git' -o -path './.agents' -o -path './build' -o -path './build-*' -o -path './dist' \
         -o -path './dist-*' \
         -o -path './.cache' -o -path './.config' -o -path './.local' -o -path './.flatpak-builder' \
         -o -name '__pycache__' \) -prune -o \
      -type f \
      ! -name 'AGENTS.md' ! -name 'CLAUDE.md' ! -name 'GEMINI.md' \
      ! -name 'zsess.json' ! -name '*.session.json' ! -name 'zalos_*.png' \
      ! -name '*.AppImage' ! -name '*.rpm' ! -name '*.deb' ! -name '*.flatpak' ! -name '*.tar.gz' \
      ! -name 'CMakeLists.txt.user' ! -name '*.autosave' ! -name '*.pyc' \
      -printf '%P\0' ) > "${SRC_LIST}"
if [ ! -s "${SRC_LIST}" ] || ! tr '\0' '\n' < "${SRC_LIST}" | grep -qx 'CMakeLists.txt'; then
    echo "❌ Source list is empty or has no CMakeLists.txt: refusing to tar ${WORKSPACE_DIR}" >&2
    exit 1
fi
tar -C "${WORKSPACE_DIR}" --transform "s,^,zalos-${VERSION}/," \
    -czf "${RPMBUILD_DIR}/SOURCES/${TARBALL_NAME}" --null -T "${SRC_LIST}"

cp "${WORKSPACE_DIR}/packaging/rpm/zalos.spec" "${RPMBUILD_DIR}/SPECS/"

echo "==> Running rpmbuild..."
rpmbuild --define "_topdir ${RPMBUILD_DIR}" -bb "${RPMBUILD_DIR}/SPECS/zalos.spec"

cp -v "${RPMBUILD_DIR}/RPMS/"*/*.rpm "${OUTPUT_DIR}/" || true
cp -v "${RPMBUILD_DIR}/SRPMS/"*.src.rpm "${OUTPUT_DIR}/" || true
rm -rf "${RPMBUILD_DIR}"

echo "✅ RPM build step completed. RPMs saved in dist/"

