#!/usr/bin/env bash
# Prints the version the system packages are built as.
#
#   ci/package-version.sh            -> 0.5.0             (the CMake project version)
#   ci/package-version.sh snapshot   -> git20261209.777101f, or nothing on a
#                                       commit tagged v<version>
#   ci/package-version.sh check      -> fails unless the Debian changelog, the
#                                       RPM spec, the PKGBUILD, the AppStream
#                                       metadata and CHANGELOG.md's newest
#                                       release all name the CMake version
set -euo pipefail
cd "$(dirname "$0")/.."

version=$(sed -n 's/^project(lhwmon VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
[ -n "$version" ] || { echo "no version in CMakeLists.txt" >&2; exit 1; }

case "${1:-}" in
  "")
    echo "$version" ;;
  snapshot)
    if git describe --exact-match --tags --match "v$version" >/dev/null 2>&1; then
      exit 0
    fi
    echo "git$(git log -1 --format=%cd --date=format:%Y%m%d).$(git rev-parse --short=7 HEAD)" ;;
  check)
    deb=$(sed -n '1s/^lhwmon (\([^-]*\)-.*/\1/p' packaging/debian/changelog)
    rpm=$(sed -n 's/^Version:[[:space:]]*//p' packaging/rpm/lhwmon.spec)
    rpmlog=$(grep -m1 -A0 '^\* ' packaging/rpm/lhwmon.spec | sed 's/.* - \([^-]*\)-.*/\1/')
    aur=$(sed -n 's/^pkgver=//p' packaging/aur/PKGBUILD)
    meta=$(sed -n 's/.*<release version="\([^"]*\)".*/\1/p' packaging/linux/io.github.anto294.lhwmon.metainfo.xml | head -n1)
    changelog=$(sed -n 's/^## \[v\{0,1\}\([0-9][^]]*\)\].*/\1/p' CHANGELOG.md | head -n1)
    status=0
    for pair in "packaging/debian/changelog:$deb" "packaging/rpm/lhwmon.spec Version:$rpm" \
                "packaging/rpm/lhwmon.spec %changelog:$rpmlog" "packaging/aur/PKGBUILD:$aur" \
                "packaging/linux/io.github.anto294.lhwmon.metainfo.xml newest release:$meta" \
                "CHANGELOG.md newest release:$changelog"; do
      if [ "${pair##*:}" != "$version" ]; then
        echo "${pair%:*} says ${pair##*:}, CMakeLists.txt says $version" >&2
        status=1
      fi
    done
    exit $status ;;
  *)
    echo "usage: $0 [snapshot|check]" >&2; exit 2 ;;
esac
